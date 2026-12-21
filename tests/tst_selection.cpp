#include "controller.h"
#include "defaultsettings.h"
#include "fixtures.h"
#include "imagecompare.h"
#include "linenumbergutter.h"
#include "pdftext.h"
#include "popupwindow.h"
#include "testenvironment.h"
#include "textfile.h"
#include "textlinkoverlay.h"
#include "textsettings.h"

#include <QClipboard>
#include <QFile>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPdfWriter>
#include <QPointer>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <QTextDocument>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace
{
QString status(const Controller &controller)
{
    return controller.state()["status"_L1].toString();
}

void collectTextEdits(QQuickItem *item, QList<QQuickItem *> *edits)
{
    if (!item->isVisible()) {
        return;
    }
    if (item->inherits("QQuickTextEdit")) {
        edits->append(item);
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        collectTextEdits(child, edits);
    }
}

QQuickItem *firstVisibleTextEdit(QQuickWindow *window)
{
    QList<QQuickItem *> edits;
    collectTextEdits(window->contentItem(), &edits);
    QQuickItem *first = nullptr;
    for (QQuickItem *edit : std::as_const(edits)) {
        if (!first || edit->mapToScene(QPointF()).y() < first->mapToScene(QPointF()).y()) {
            first = edit;
        }
    }
    return first;
}

QQuickItem *textEditShowing(QQuickWindow *window, const QString &text)
{
    QList<QQuickItem *> edits;
    collectTextEdits(window->contentItem(), &edits);
    for (QQuickItem *edit : std::as_const(edits)) {
        if (edit->property("text").toString() == text) {
            return edit;
        }
    }
    return nullptr;
}

QPoint pointAt(QQuickItem *edit, int position)
{
    QRectF rectangle;
    QMetaObject::invokeMethod(edit, "positionToRectangle", Q_RETURN_ARG(QRectF, rectangle), Q_ARG(int, position));
    return edit->mapToScene(QPointF(rectangle.x() + 1, rectangle.center().y())).toPoint();
}

void dragBetween(QQuickWindow *window, QPoint from, QPoint to)
{
    QTest::mousePress(window, Qt::LeftButton, {}, from);
    for (int i = 1; i <= 5; ++i) {
        QTest::mouseMove(window, from + (to - from) * i / 5);
    }
    QTest::mouseRelease(window, Qt::LeftButton, {}, to);
}

void tripleClick(QQuickWindow *window, QPoint point)
{
    static quint64 timestamp = 1'000'000'000;
    timestamp += 1'000'000;
    for (int click = 0; click < 3; ++click) {
        for (const QEvent::Type type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
            const Qt::MouseButtons buttons = type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton;
            QMouseEvent event(type, point, window->mapToGlobal(point), Qt::LeftButton, buttons, Qt::NoModifier);
            event.setTimestamp(timestamp += 20);
            QCoreApplication::sendEvent(window, &event);
        }
    }
}

void collectPdfPages(QQuickItem *item, QList<QQuickItem *> *pages)
{
    if (!item->isVisible()) {
        return;
    }
    if (item->property("paper").value<QQuickItem *>() && item->property("zoom").isValid()) {
        pages->append(item);
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        collectPdfPages(child, pages);
    }
}

QQuickItem *pdfPage(QQuickWindow *window, int index)
{
    QList<QQuickItem *> pages;
    collectPdfPages(window->contentItem(), &pages);
    for (QQuickItem *page : std::as_const(pages)) {
        if (page->property("index").toInt() == index) {
            return page;
        }
    }
    return nullptr;
}

QPoint onPage(QQuickItem *page, QPointF point)
{
    const auto *paper = page->property("paper").value<QQuickItem *>();
    return paper->mapToScene(point * page->property("zoom").toReal()).toPoint();
}

QString writeLines(const QTemporaryDir &dir, int count)
{
    const QString path = dir.filePath(u"lines.txt"_s);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return {};
    }
    for (int i = 0; i < count; ++i) {
        file.write("line " + QByteArray::number(i) + "\n");
    }
    return path;
}

bool showActive(Controller &controller, const QString &path)
{
    controller.show({path});
    if (!QTest::qWaitFor([&controller] {
            return status(controller) == u"ready"_s;
        })) {
        return false;
    }
    QQuickWindow *window = controller.window()->quickWindow();
    window->requestActivate();
    return QTest::qWaitForWindowActive(window);
}

QQuickItem *scrollMarker(QQuickWindow *window, const QString &name)
{
    auto *marker = window->contentItem()->findChild<QQuickItem *>(name);
    return marker && marker->isVisible() ? marker : nullptr;
}

void collectResizeHandles(QQuickItem *item, QList<QQuickItem *> *handles)
{
    static const QRegularExpression name(u"^resize\\d+$"_s);
    if (name.match(item->objectName()).hasMatch()) {
        handles->append(item);
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        collectResizeHandles(child, handles);
    }
}

QPoint thumbCentre(const QQuickItem *marker)
{
    const qreal along = marker->property("thumbOffset").toReal() + marker->property("thumbLength").toReal() / 2;
    const bool vertical = marker->property("vertical").toBool();
    return marker->mapToScene(vertical ? QPointF(marker->width() - 1, along) : QPointF(along, marker->height() - 1)).toPoint();
}

LineNumberGutter *lineNumberGutter(QQuickWindow *window)
{
    return window->contentItem()->findChild<LineNumberGutter *>(u"lineNumberGutter"_s);
}

QList<int> selectedLineNumbers(const LineNumberGutter *gutter)
{
    QList<int> lit;
    for (const LineNumberGutter::Row &row : gutter->rows()) {
        if (row.selected && !lit.contains(row.lineNumber)) {
            lit.append(row.lineNumber);
        }
    }
    return lit;
}
}

class SelectionTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"Error:|Binding loop"_s));
    }

    void cleanup()
    {
        restoreDefaultSettings();
    }

    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
    }

    void draggingSelectsTextAndCtrlCCopiesIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"windows.txt"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("first line\r\nsecond line\r\nthird\r\n");
        file.close();

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);
        QClipboard *clipboard = QGuiApplication::clipboard();
        clipboard->clear();

        const QImage before = stableGrab(window);
        dragBetween(window, pointAt(edit, 11), pointAt(edit, 22));
        QVERIFY(differingFraction(before, stableGrab(window), 0) > 0);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), u"second line"_s);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
        auto *notice = window->contentItem()->findChild<QQuickItem *>(u"copyNotice"_s);
        QVERIFY(notice != nullptr);
        QCOMPARE(notice->property("message").toString(), u"Text copied"_s);
        QTRY_VERIFY(notice->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!notice->isVisible(), 5000);

        QTest::mouseClick(window, Qt::LeftButton, {}, pointAt(edit, 3));
        QVERIFY(looksTheSame(stableGrab(window), before));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), path);

        QTest::mouseClick(window, Qt::LeftButton, {}, pointAt(edit, 23));
        QTest::mouseClick(window, Qt::LeftButton, Qt::ShiftModifier, pointAt(edit, 28));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), u"third"_s);
    }

    void theCopyButtonCopiesTheWholeFileOrTheSelection()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"big.txt"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray line(99, 'x');
        for (qint64 written = 0; written <= TextFile::maxBytes; written += line.size() + 1) {
            file.write(line + '\n');
        }
        file.close();
        QFile reread(path);
        QVERIFY(reread.open(QIODevice::ReadOnly));
        const QString whole = QString::fromUtf8(reread.readAll());

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        auto *button = window->contentItem()->findChild<QQuickItem *>(u"copy"_s);
        QVERIFY(button != nullptr);
        QTRY_VERIFY(button->isVisible());
        auto *notice = window->contentItem()->findChild<QQuickItem *>(u"copyNotice"_s);
        QVERIFY(notice != nullptr);
        QClipboard *clipboard = QGuiApplication::clipboard();
        clipboard->clear();

        const QPoint centre = button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, centre);
        QCOMPARE(clipboard->text().size(), whole.size());
        QCOMPARE(clipboard->text(), whole);
        QCOMPARE(notice->property("message").toString(), u"Text copied"_s);
        QCOMPARE(notice->property("detail").toString(), QString());
        QCOMPARE(window->contentItem()->childItems().value(0)->property("textCopied").toBool(), true);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);

        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);
        dragBetween(window, pointAt(edit, 0), pointAt(edit, 5));
        QTest::mouseClick(window, Qt::LeftButton, {}, centre);
        QCOMPARE(clipboard->text(), u"xxxxx"_s);

        controller.show({fixture(u"image-small.png"_s)});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QVERIFY(!button->isVisible());
    }

    void theDetailsAndErrorsCanBeSelected()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"empty"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        QClipboard *clipboard = QGuiApplication::clipboard();

        QQuickItem *type = firstVisibleTextEdit(window);
        QVERIFY(type);
        const QString typeName = type->property("text").toString();
        QVERIFY(!typeName.isEmpty());
        dragBetween(window, pointAt(type, 0), pointAt(type, int(typeName.size())));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), typeName);

        QList<QQuickItem *> edits;
        collectTextEdits(window->contentItem(), &edits);
        QVERIFY(edits.size() >= 2);
        QQuickItem *size = edits.at(1);
        dragBetween(window, pointAt(size, 0), pointAt(size, int(size->property("text").toString().size())));
        QCOMPARE(type->property("selectedText").toString(), QString());
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), size->property("text").toString());

        tripleClick(window, pointAt(type, int(typeName.size() / 2)));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), typeName);

        const QString message = u"This PDF is protected by a password."_s;
        controller.show({fixture(u"pdf-password.pdf"_s)});
        QTRY_COMPARE(status(controller), u"error"_s);
        QQuickItem *error = nullptr;
        QTRY_VERIFY((error = textEditShowing(window, message)) != nullptr);
        dragBetween(window, pointAt(error, 0), pointAt(error, int(message.size())));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), message);
    }

    void theNamesInAFolderCanBeSelected()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString shortName = u"short <b>.txt"_s;
        const QString longName = u"start "_s + u"of a very long name "_s.repeated(8) + u"end.txt"_s;
        for (const QString &name : {shortName, longName}) {
            QFile file(dir.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }

        Controller controller;
        QVERIFY(showActive(controller, dir.path()));
        QQuickWindow *window = controller.window()->quickWindow();
        QClipboard *clipboard = QGuiApplication::clipboard();

        QQuickItem *entry = textEditShowing(window, shortName);
        QVERIFY(entry);
        dragBetween(window, pointAt(entry, 0), pointAt(entry, int(shortName.size())));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), shortName);

        QQuickItem *count = firstVisibleTextEdit(window);
        QVERIFY(count);
        tripleClick(window, pointAt(count, 2));
        QCOMPARE(entry->property("selectedText").toString(), QString());
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), count->property("text").toString());

        QList<QQuickItem *> edits;
        collectTextEdits(window->contentItem(), &edits);
        const auto found = std::ranges::find_if(edits, [](const QQuickItem *edit) {
            return edit->property("text").toString().startsWith(u"start "_s);
        });
        QVERIFY(found != edits.end());
        QQuickItem *shortened = *found;
        const QString shown = shortened->property("text").toString();
        QVERIFY(shown.size() < longName.size());
        const int gap = int(shown.indexOf(u'…'));
        QVERIFY(gap > 0);

        tripleClick(window, pointAt(shortened, 2));
        QCOMPARE(count->property("selectedText").toString(), QString());
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), longName);

        dragBetween(window, pointAt(shortened, 0), pointAt(shortened, gap));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), shown.left(gap));

        dragBetween(window, pointAt(shortened, gap + 1), pointAt(shortened, int(shown.size())));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), shown.mid(gap + 1));
    }

    void theNamesInAnArchiveCanBeSelected()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"archive-project.tar.gz"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        QList<QQuickItem *> edits;
        collectTextEdits(window->contentItem(), &edits);
        QVERIFY(edits.size() > 4);
        for (QQuickItem *edit : std::as_const(edits)) {
            const QString text = edit->property("text").toString();
            tripleClick(window, pointAt(edit, 1));
            QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
            QCOMPARE(QGuiApplication::clipboard()->text(), text);
        }
    }

    void doubleClickSelectsAWord()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"text-plain.txt"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);

        QTest::mouseDClick(window, Qt::LeftButton, {}, pointAt(edit, 7));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), u"fixture"_s);
    }

    void tripleClickSelectsALineWithItsLineEnd()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"windows.txt"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("first line\r\nsecond line\r\nthird\r\n");
        file.close();

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);

        const QPoint point = pointAt(edit, 14);
        QTest::mouseDClick(window, Qt::LeftButton, {}, point);
        QTest::mouseClick(window, Qt::LeftButton, {}, point);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), u"second line\r\n"_s);
    }

    void tripleClickOnAChunksLastLineKeepsItsLineEnd()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = writeLines(dir, 650);

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        QPointer<QQuickItem> edit = firstVisibleTextEdit(window);
        QVERIFY(edit);
        const int lastLine = int(edit->property("length").toInt() - QByteArrayView("line 99").size());
        for (int i = 0; i < 200 && edit && pointAt(edit, lastLine).y() > window->height() / 2; ++i) {
            QTest::keyClick(window, Qt::Key_Down, Qt::ControlModifier);
        }
        QVERIFY(edit);

        const QPoint point = pointAt(edit, lastLine + 2);
        QTest::mouseDClick(window, Qt::LeftButton, {}, point);
        QTest::mouseClick(window, Qt::LeftButton, {}, point);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), u"line 99\n"_s);
    }

    void selectAllCopiesEveryChunkOfALongFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = writeLines(dir, 650);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString expected = QString::fromUtf8(file.readAll()).chopped(1);

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), expected);
    }

    void draggingPastTheEdgeScrollsAcrossChunks()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = writeLines(dir, 650);

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);

        const QPoint start = pointAt(edit, 0);
        const QPoint below(start.x(), window->height() + 40);
        QTest::mousePress(window, Qt::LeftButton, {}, start);
        QTest::mouseMove(window, QPoint(start.x(), window->height() / 2));
        QTest::mouseMove(window, below);
        const QList<QQuickItem *> items = window->contentItem()->findChildren<QQuickItem *>();
        const auto list = std::find_if(items.begin(), items.end(), [](const QQuickItem *item) {
            return item->inherits("QQuickListView") && item->isVisible();
        });
        QVERIFY(list != items.end());
        QTRY_VERIFY_WITH_TIMEOUT((*list)->property("contentY").toReal() > 150 * QFontMetricsF(edit->property("font").value<QFont>()).lineSpacing(), 10000);
        QTest::mouseRelease(window, Qt::LeftButton, {}, below);

        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        const QString copied = QGuiApplication::clipboard()->text();
        QVERIFY(copied.startsWith(u"line 0\nline 1\n"_s));
        QVERIFY2(copied.count(u'\n') > 150, qPrintable(u"copied %1 lines"_s.arg(copied.count(u'\n'))));
    }

    void draggingSelectsPdfTextFromTheMargin()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"pdf-document.pdf"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        PdfText pdf;
        pdf.setSource(QUrl::fromLocalFile(fixture("pdf-document.pdf")));
        const QRectF keek = pdf.bounds(0, 8, 12).value(0);
        QVERIFY(!keek.isEmpty());
        QQuickItem *page = pdfPage(window, 0);
        QVERIFY(page);

        const QImage before = stableGrab(window);
        dragBetween(window, onPage(page, QPointF(2, keek.center().y())), onPage(page, QPointF(418, keek.center().y())));
        QVERIFY(differingFraction(before, stableGrab(window), 0) > 0);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), u"Keek renders every page of this PDF in one scrolling view."_s);
    }

    void doubleAndTripleClicksSelectAWordAndALineInAPdf()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"pdf-document.pdf"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        PdfText pdf;
        pdf.setSource(QUrl::fromLocalFile(fixture("pdf-document.pdf")));
        const QRectF renders = pdf.bounds(0, 13, 20).value(0);
        QVERIFY(!renders.isEmpty());
        QQuickItem *page = pdfPage(window, 0);
        QVERIFY(page);
        const QPoint point = onPage(page, renders.center());

        QTest::mouseDClick(window, Qt::LeftButton, {}, point);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), u"renders"_s);

        QTest::mouseClick(window, Qt::LeftButton, {}, point + QPoint(0, 200));
        QTest::mouseDClick(window, Qt::LeftButton, {}, point);
        QTest::mouseClick(window, Qt::LeftButton, {}, point);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), u"Keek renders every page of this PDF in one scrolling view.\r\n"_s);
    }

    void selectAllCopiesEveryPageOfAPdf()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"pdf-document.pdf"_s)));
        QQuickWindow *window = controller.window()->quickWindow();

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        PdfText pdf;
        pdf.setSource(QUrl::fromLocalFile(fixture("pdf-document.pdf")));
        const QString expected = QStringList{pdf.text(0, 0, -1), pdf.text(1, 0, -1), pdf.text(2, 0, -1)}.join(u'\n');
        QCOMPARE(QGuiApplication::clipboard()->text(), expected);
        QVERIFY(expected.contains(u"\nPage 3\r\n"_s));
    }

    void draggingPastTheEdgeSelectsAcrossPdfPages()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"pdf-document.pdf"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *page = pdfPage(window, 0);
        QVERIFY(page);
        const QPoint start = onPage(page, QPointF(2, 60));
        const QPoint below(start.x(), window->height() + 40);

        QTest::mousePress(window, Qt::LeftButton, {}, start);
        QTest::mouseMove(window, QPoint(start.x(), window->height() / 2));
        QTest::mouseMove(window, below);
        QTRY_VERIFY_WITH_TIMEOUT(pdfPage(window, 1) && pdfPage(window, 1)->mapToScene(QPointF()).y() < window->height() / 2, 10000);
        QTest::mouseRelease(window, Qt::LeftButton, {}, below);

        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        const QString copied = QGuiApplication::clipboard()->text();
        QVERIFY(copied.startsWith(u"Page 1\r\n"_s));
        QVERIFY(copied.contains(u"\nPage 2\r\n"_s));
    }

    void theWheelStillScrollsAPdf()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"pdf-document.pdf"_s)));
        QQuickWindow *window = controller.window()->quickWindow();

        const QImage before = stableGrab(window);
        const QPointF centre(window->width() / 2.0, window->height() / 2.0);
        QWheelEvent wheel(centre, window->mapToGlobal(centre), QPoint(), QPoint(0, -360), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QTRY_VERIFY(differingFraction(before, stableGrab(window), 0) > 0.001);
    }

    void theWheelStillScrollsText()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"text-long.txt"_s)));
        QQuickWindow *window = controller.window()->quickWindow();

        const QImage before = stableGrab(window);
        const QPointF centre(window->width() / 2.0, window->height() / 2.0);
        QWheelEvent wheel(centre, window->mapToGlobal(centre), QPoint(), QPoint(0, -360), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QTRY_VERIFY(differingFraction(before, stableGrab(window), 0) > 0.001);
    }

    void draggingTheScrollMarkerScrollsWithoutSelecting()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"text-long.txt"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        const auto *flickable = window->contentItem()->findChild<QQuickItem *>(u"textFlickable"_s);
        const QQuickItem *marker = scrollMarker(window, u"verticalScrollMarker"_s);
        QVERIFY(flickable && marker);
        const qreal bottom = flickable->property("contentHeight").toReal() - flickable->height();
        const auto contentY = [flickable] {
            return flickable->property("contentY").toReal();
        };

        const QPoint start = thumbCentre(marker);
        const int travel = qRound(marker->property("travel").toReal());
        QTest::mouseMove(window, QPoint(window->width() / 2, window->height() / 2));
        QVERIFY(!marker->property("containsMouse").toBool());
        QTest::mouseMove(window, start);
        QTRY_VERIFY(marker->property("containsMouse").toBool());
        QTRY_COMPARE(window->cursor().shape(), Qt::ArrowCursor);
        QTest::mousePress(window, Qt::LeftButton, {}, start);
        QCOMPARE(contentY(), 0.0);
        QTest::mouseMove(window, start + QPoint(0, travel / 2));
        QVERIFY(std::abs(contentY() - bottom / 2) < bottom / travel * 2);
        QTest::mouseMove(window, start + QPoint(-200, travel + 100));
        QCOMPARE(contentY(), bottom);
        QTest::mouseMove(window, start + QPoint(0, travel / 4));
        QVERIFY(std::abs(contentY() - bottom / 4) < bottom / travel * 2);
        QTest::mouseMove(window, start - QPoint(0, 100));
        QCOMPARE(contentY(), 0.0);
        QTest::mouseRelease(window, Qt::LeftButton, {}, start - QPoint(0, 100));

        const QPoint middle = marker->mapToScene(QPointF(marker->width() - 1, marker->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, middle);
        QVERIFY(std::abs(contentY() - bottom / 2) < bottom / travel * 2);
        QVERIFY(!firstVisibleTextEdit(window)->property("selectedText").toString().size());
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), fixture(u"text-long.txt"_s));

        const qreal beforeWheel = contentY();
        QWheelEvent wheel(middle, window->mapToGlobal(middle), QPoint(), QPoint(0, -360), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QTRY_VERIFY(contentY() > beforeWheel);
    }

    void theScrollMarkerKeepsClearOfTheResizeEdges()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"wide.txt"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write((QByteArray("wide ").repeated(100) + "\n").repeated(100));
        }
        TextSettings::instance()->setWrapLines(false);
        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        QList<QQuickItem *> handles;
        collectResizeHandles(window->contentItem(), &handles);
        QCOMPARE(handles.size(), 8);
        for (const QString &name : {u"verticalScrollMarker"_s, u"horizontalScrollMarker"_s}) {
            const QQuickItem *marker = scrollMarker(window, name);
            QVERIFY(marker);
            const QRectF area = marker->mapRectToScene(QRectF(0, 0, marker->width(), marker->height()));
            for (const QQuickItem *handle : std::as_const(handles)) {
                QVERIFY(!area.intersects(handle->mapRectToScene(QRectF(0, 0, handle->width(), handle->height()))));
            }
        }

        const auto *flickable = window->contentItem()->findChild<QQuickItem *>(u"textFlickable"_s);
        const QPoint start = thumbCentre(scrollMarker(window, u"horizontalScrollMarker"_s));
        dragBetween(window, start, start + QPoint(window->width(), 0));
        QCOMPARE(flickable->property("contentX").toReal(), flickable->property("contentWidth").toReal() - flickable->width());
        QCOMPARE(flickable->property("contentY").toReal(), 0.0);
    }

    void draggingTheScrollMarkerReachesBothEndsOfAChunkedFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"uneven.txt"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            for (int i = 1; i <= 3000; ++i) {
                file.write(QByteArray("word ").repeated(i > 2000 ? 60 : 1) + QByteArray::number(i) + (i < 3000 ? "\n" : ""));
            }
        }
        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        const QQuickItem *marker = scrollMarker(window, u"verticalScrollMarker"_s);
        QVERIFY(marker);
        const LineNumberGutter *gutter = lineNumberGutter(window);
        const auto shows = [gutter](int line) {
            return std::ranges::any_of(gutter->rows(), [line](const LineNumberGutter::Row &row) {
                return row.lineNumber == line;
            });
        };
        QTRY_VERIFY(shows(1));

        const QPoint start = thumbCentre(marker);
        const int travel = qRound(marker->property("travel").toReal());
        QTest::mousePress(window, Qt::LeftButton, {}, start);
        for (int step = 1; step <= 20; ++step) {
            QTest::mouseMove(window, start + QPoint(0, (travel + 20) * step / 20), 5);
            QVERIFY(std::abs(thumbCentre(marker).y() - std::min(start.y() + (travel + 20) * step / 20, start.y() + travel)) <= 12);
        }
        QTRY_VERIFY(shows(3000));
        for (int step = 20; step >= 0; --step) {
            QTest::mouseMove(window, start + QPoint(0, travel * step / 20 - 20), 5);
        }
        QTRY_VERIFY(shows(1));
        QTest::mouseRelease(window, Qt::LeftButton, {}, start - QPoint(0, 20));
        QTRY_COMPARE(marker->property("thumbOffset").toReal(), 0.0);
    }

    void draggingTheScrollMarkerScrollsAPdf()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"pdf-document.pdf"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        const QQuickItem *marker = scrollMarker(window, u"verticalScrollMarker"_s);
        QVERIFY(marker);
        const QPoint start = thumbCentre(marker);
        dragBetween(window, start, start + QPoint(0, window->height()));
        QTRY_COMPARE(marker->property("thumbOffset").toReal(), marker->property("travel").toReal());
        QVERIFY(marker->property("travel").toReal() > 0);
    }

    void lineNumbersMatchShortFilesWithAndWithoutFinalNewline()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString withNewline = dir.filePath(u"with-newline.txt"_s);
        {
            QFile file(withNewline);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("first\n\nthird\n");
        }
        const QString withoutNewline = dir.filePath(u"without-newline.txt"_s);
        {
            QFile file(withoutNewline);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("alpha\nbeta");
        }

        Controller controller;
        QVERIFY(showActive(controller, withNewline));
        QQuickWindow *window = controller.window()->quickWindow();
        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QTRY_COMPARE(gutter->rows().size(), 3);
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);

        const QList<int> positions = {0, 6, 7};
        for (int i = 0; i < 3; ++i) {
            const LineNumberGutter::Row &row = gutter->rows().at(i);
            QCOMPARE(row.lineNumber, i + 1);
            QVERIFY(!row.wrapped);
            QVERIFY(!row.selected);
            QRectF rect;
            QMetaObject::invokeMethod(edit, "positionToRectangle", Q_RETURN_ARG(QRectF, rect), Q_ARG(int, positions.at(i)));
            const qreal editTop = edit->mapToItem(gutter, rect.topLeft()).y();
            QVERIFY2(std::abs(row.y - editTop) <= 1.0, qPrintable(u"row %1 y=%2 editTop=%3"_s.arg(i).arg(row.y).arg(editTop)));
        }

        QVERIFY(showActive(controller, withoutNewline));
        gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QTRY_COMPARE(gutter->rows().size(), 2);
        QCOMPARE(gutter->rows().at(0).lineNumber, 1);
        QCOMPARE(gutter->rows().at(1).lineNumber, 2);
    }

    void lineNumberColumnWidthScalesWithDigitCount()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString lines99 = dir.filePath(u"lines99.txt"_s);
        {
            QFile file(lines99);
            QVERIFY(file.open(QIODevice::WriteOnly));
            for (int i = 0; i < 99; ++i) {
                file.write("short\n");
            }
        }
        const QString lines102 = dir.filePath(u"lines102.txt"_s);
        {
            QFile file(lines102);
            QVERIFY(file.open(QIODevice::WriteOnly));
            for (int i = 0; i < 102; ++i) {
                file.write("short\n");
            }
        }

        Controller controller;
        QVERIFY(showActive(controller, lines99));
        QQuickWindow *window = controller.window()->quickWindow();
        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        const qreal twoDigitWidth = gutter->width();

        QVERIFY(showActive(controller, lines102));
        gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QVERIFY(gutter->width() > twoDigitWidth);
    }

    void lineNumbersContinueAcrossChunkBoundaries()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = writeLines(dir, 650);

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QTRY_VERIFY(!gutter->rows().isEmpty());
        QCOMPARE(gutter->rows().constFirst().lineNumber, 1);

        QPointer<QQuickItem> edit = firstVisibleTextEdit(window);
        QVERIFY(edit);
        const int lastLine = int(edit->property("length").toInt() - QByteArrayView("line 99").size());
        for (int i = 0; i < 200 && edit && pointAt(edit, lastLine).y() > window->height() / 2; ++i) {
            QTest::keyClick(window, Qt::Key_Down, Qt::ControlModifier);
        }
        QTRY_VERIFY(std::ranges::any_of(gutter->rows(), [](const LineNumberGutter::Row &row) {
            return row.lineNumber == 100;
        }));
        QTRY_VERIFY(std::ranges::any_of(gutter->rows(), [](const LineNumberGutter::Row &row) {
            return row.lineNumber == 101;
        }));

        int seen100 = -1;
        for (int i = 0; i < gutter->rows().size(); ++i) {
            if (gutter->rows().at(i).lineNumber == 100) {
                seen100 = i;
                break;
            }
        }
        QVERIFY(seen100 >= 0 && seen100 + 1 < gutter->rows().size());
        QCOMPARE(gutter->rows().at(seen100 + 1).lineNumber, 101);

        QTest::keyClick(window, Qt::Key_End);
        QTRY_VERIFY(std::ranges::any_of(gutter->rows(), [](const LineNumberGutter::Row &row) {
            return row.lineNumber == 650;
        }));

        QTest::keyClick(window, Qt::Key_Home);
        QTRY_VERIFY(!gutter->rows().isEmpty() && gutter->rows().constFirst().lineNumber == 1);
    }

    void wrappedLinesShowArrowsAndFollowResize()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"wrapped.txt"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(QByteArray("word ").repeated(60) + "\nsecond line\n");
        }

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QTRY_VERIFY(gutter->rows().size() >= 3);

        const int initialRows = int(gutter->rows().size());
        QCOMPARE(gutter->rows().at(0).lineNumber, 1);
        QVERIFY(!gutter->rows().at(0).wrapped);
        for (int i = 1; i < initialRows - 1; ++i) {
            QCOMPARE(gutter->rows().at(i).lineNumber, 1);
            QVERIFY(gutter->rows().at(i).wrapped);
        }
        QCOMPARE(gutter->rows().constLast().lineNumber, 2);
        QVERIFY(!gutter->rows().constLast().wrapped);

        window->resize(QSize(480, window->height()));
        QTRY_VERIFY(gutter->rows().size() > initialRows);
        QCOMPARE(gutter->rows().constLast().lineNumber, 2);
        QVERIFY(!gutter->rows().constLast().wrapped);
    }

    void selectedLinesLightUpTheirNumbersAndWrapArrows()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"select.txt"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("first line\n" + QByteArray("wrapped ").repeated(35) + "\nthird line\n");
        }

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);
        QTRY_VERIFY(gutter->rows().size() >= 4);
        QVERIFY(selectedLineNumbers(gutter).isEmpty());

        const QImage before = stableGrab(window);
        dragBetween(window, pointAt(edit, 2), pointAt(edit, 5));
        QTRY_COMPARE(selectedLineNumbers(gutter), QList<int>{1});
        const QImage afterPartial = stableGrab(window);
        const QRect gutterRect = gutter->mapRectToScene(QRectF(0, 0, gutter->width(), gutter->height())).toAlignedRect();
        QVERIFY(differingFraction(before.copy(gutterRect), afterPartial.copy(gutterRect), 0) > 0);

        const QPoint line1 = pointAt(edit, 3);
        QTest::mouseClick(window, Qt::LeftButton, {}, pointAt(edit, 0));
        QTRY_VERIFY(selectedLineNumbers(gutter).isEmpty());
        QTest::mouseDClick(window, Qt::LeftButton, {}, line1);
        QTest::mouseClick(window, Qt::LeftButton, {}, line1);
        QTRY_COMPARE(selectedLineNumbers(gutter), QList<int>{1});

        const QPoint line2 = pointAt(edit, 15);
        QTest::mouseDClick(window, Qt::LeftButton, {}, line2);
        QTest::mouseClick(window, Qt::LeftButton, {}, line2);
        QTRY_COMPARE(selectedLineNumbers(gutter), QList<int>{2});
        int wrappedLit = 0;
        for (const LineNumberGutter::Row &row : gutter->rows()) {
            if (row.lineNumber == 2) {
                QVERIFY(row.selected);
                if (row.wrapped) {
                    ++wrappedLit;
                }
            } else {
                QVERIFY(!row.selected);
            }
        }
        QVERIFY(wrappedLit >= 1);

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(selectedLineNumbers(gutter), (QList<int>{1, 2, 3}));

        QTest::mouseClick(window, Qt::LeftButton, {}, line1);
        QTRY_VERIFY(selectedLineNumbers(gutter).isEmpty());
    }

    void tripleClickOnChunkBoundaryLightsOnlyClickedLine()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = writeLines(dir, 650);

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QPointer<QQuickItem> edit = firstVisibleTextEdit(window);
        QVERIFY(edit);

        const int lastLine = int(edit->property("length").toInt() - QByteArrayView("line 99").size());
        for (int i = 0; i < 200 && edit && pointAt(edit, lastLine).y() > window->height() / 2; ++i) {
            QTest::keyClick(window, Qt::Key_Down, Qt::ControlModifier);
        }
        QVERIFY(edit);

        const QPoint lastLinePoint = pointAt(edit, lastLine + 2);
        QTest::mouseDClick(window, Qt::LeftButton, {}, lastLinePoint);
        QTest::mouseClick(window, Qt::LeftButton, {}, lastLinePoint);
        QTRY_COMPARE(selectedLineNumbers(gutter), QList<int>{100});

        QTest::keyClick(window, Qt::Key_End);
        QTRY_VERIFY(std::ranges::any_of(gutter->rows(), [](const LineNumberGutter::Row &row) {
            return row.lineNumber == 650;
        }));
        QVERIFY(selectedLineNumbers(gutter).isEmpty());

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_VERIFY(std::ranges::all_of(gutter->rows(), [](const LineNumberGutter::Row &row) {
            return row.selected;
        }));
    }

    void draggingInNumberColumnSelectsTextWithoutCopyingNumbers()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"gutter-drag.txt"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("alpha\nbeta\ngamma\n");
        }

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);
        QTRY_COMPARE(gutter->rows().size(), 3);

        const qreal gutterX = gutter->mapToScene(QPointF(gutter->width() / 2.0, 0)).x();
        const QPoint start(static_cast<int>(gutterX), pointAt(edit, 0).y());
        const QPoint end = pointAt(edit, 10);
        dragBetween(window, start, end);

        QClipboard *clipboard = QGuiApplication::clipboard();
        clipboard->clear();
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), u"alpha\nbeta"_s);
        QVERIFY(!clipboard->text().contains(u'1'));
        QVERIFY(!clipboard->text().contains(u"\u21AA"_s));

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), u"alpha\nbeta\ngamma\n"_s);
    }

    void lineNumbersSettingControlsVisibilityAndAppliesLive()
    {
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"text-plain.txt"_s)));
        QQuickWindow *window = controller.window()->quickWindow();
        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);
        const qreal xWithNumbers = edit->x();
        const int widthWithNumbers = window->width();
        QVERIFY(xWithNumbers > 16);

        TextSettings::instance()->setLineNumbers(TextSettings::LineNumbers::CodeOnly);
        QTRY_VERIFY(!gutter->isVisible());
        QCOMPARE(edit->x(), 16.0);
        QTRY_VERIFY(window->width() <= widthWithNumbers);

        TextSettings::instance()->setLineNumbers(TextSettings::LineNumbers::All);
        QTRY_VERIFY(gutter->isVisible());
        QCOMPARE(edit->x(), xWithNumbers);

        QVERIFY(showActive(controller, fixture(u"text-code.cpp"_s)));
        gutter = lineNumberGutter(window);
        edit = firstVisibleTextEdit(window);
        QVERIFY(gutter && edit && gutter->isVisible());

        TextSettings::instance()->setLineNumbers(TextSettings::LineNumbers::CodeOnly);
        QVERIFY(gutter->isVisible());

        TextSettings::instance()->setLineNumbers(TextSettings::LineNumbers::Never);
        QTRY_VERIFY(!gutter->isVisible());
        QCOMPARE(edit->x(), 16.0);
    }

    void wrapOffShowsNoArrowsAndScrollsSidewaysWithShiftWheelAndTouchpad()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString firstPath = dir.filePath(u"a-wide.txt"_s);
        {
            QFile file(firstPath);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("\t\t" + QByteArray("0123456789 ").repeated(20) + QStringLiteral("日本語テストEND\n").toUtf8());
            for (int i = 2; i <= 80; ++i) {
                file.write("line " + QByteArray::number(i) + "\n");
            }
        }
        const QString secondPath = dir.filePath(u"b-wide.txt"_s);
        {
            QFile file(secondPath);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(QByteArray("second ").repeated(40) + "\n");
        }

        TextSettings::instance()->setWrapLines(false);
        Controller controller;
        controller.show({firstPath, secondPath});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QTRY_VERIFY(!gutter->rows().isEmpty());
        QVERIFY(std::ranges::none_of(gutter->rows(), [](const LineNumberGutter::Row &row) {
            return row.wrapped;
        }));

        auto *flickable = window->contentItem()->findChild<QQuickItem *>(u"textFlickable"_s);
        auto *horizontalMarker = window->contentItem()->findChild<QQuickItem *>(u"horizontalScrollMarker"_s);
        QVERIFY(flickable && horizontalMarker);
        QVERIFY(horizontalMarker->isVisible());
        QCOMPARE(flickable->property("contentX").toReal(), 0.0);
        QVERIFY(flickable->property("contentWidth").toReal() > flickable->width());

        const QRect gutterRect = gutter->mapRectToScene(QRectF(0, 0, gutter->width(), gutter->height())).toAlignedRect();
        const QImage gutterBefore = stableGrab(window).copy(gutterRect);

        const QPointF centre(window->width() / 2.0, window->height() / 2.0);
        QWheelEvent shiftWheel(centre, window->mapToGlobal(centre), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::ShiftModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &shiftWheel);
        QTRY_VERIFY(flickable->property("contentX").toReal() > 0);
        const qreal afterShiftWheel = flickable->property("contentX").toReal();
        QCOMPARE(flickable->property("contentY").toReal(), 0.0);
        QCOMPARE(gutter->x(), 0.0);
        QVERIFY(looksTheSame(stableGrab(window).copy(gutterRect), gutterBefore));

        ulong timestamp = 1000;
        const auto swipe = [&](QPoint delta, Qt::ScrollPhase phase) {
            QWheelEvent event(centre, window->mapToGlobal(centre), delta, delta * 2, Qt::NoButton, Qt::NoModifier, phase, false);
            event.setTimestamp(timestamp += 10);
            QCoreApplication::sendEvent(window, &event);
            QTest::qWait(10);
        };
        swipe(QPoint(), Qt::ScrollBegin);
        for (int step = 0; step < 10; ++step) {
            swipe(QPoint(-10, 0), Qt::ScrollUpdate);
        }
        swipe(QPoint(), Qt::ScrollEnd);
        QTRY_VERIFY(flickable->property("contentX").toReal() > afterShiftWheel);
        QTRY_VERIFY(!flickable->property("moving").toBool());
        QCOMPARE(flickable->property("contentY").toReal(), 0.0);
        const qreal afterTouchpadX = flickable->property("contentX").toReal();

        QWheelEvent plainWheel(centre, window->mapToGlobal(centre), QPoint(), QPoint(0, -360), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        plainWheel.setTimestamp(timestamp += 1000);
        QCoreApplication::sendEvent(window, &plainWheel);
        QTRY_VERIFY(flickable->property("contentY").toReal() > 0);
        QCOMPARE(flickable->property("contentX").toReal(), afterTouchpadX);

        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit);
        QRectF endRect;
        const int lineEndPos = edit->property("text").toString().indexOf(u"END"_s) + 3;
        QMetaObject::invokeMethod(edit, "positionToRectangle", Q_RETURN_ARG(QRectF, endRect), Q_ARG(int, lineEndPos));
        QVERIFY(edit->x() + endRect.right() <= flickable->property("contentWidth").toReal());

        QTest::keyClick(window, Qt::Key_Right);
        QTRY_COMPARE(controller.currentFile(), secondPath);
        QTRY_COMPARE(status(controller), u"ready"_s);
        flickable = window->contentItem()->findChild<QQuickItem *>(u"textFlickable"_s);
        QVERIFY(flickable);
        QCOMPARE(flickable->property("contentX").toReal(), 0.0);
    }

    void wrapOffChunkedFileScrollsSidewaysWithoutJumping()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"chunked-wide.txt"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            for (int i = 1; i <= 650; ++i) {
                if (i == 640) {
                    file.write("\t\t" + QByteArray("wide ").repeated(50) + QStringLiteral("日本語終わり\n").toUtf8());
                } else {
                    file.write("short " + QByteArray::number(i) + "\n");
                }
            }
        }

        TextSettings::instance()->setWrapLines(false);
        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();

        auto *chunkList = window->contentItem()->findChild<QQuickItem *>(u"textChunkList"_s);
        QVERIFY(chunkList && chunkList->isVisible());
        const qreal initialContentWidth = chunkList->property("contentWidth").toReal();
        QVERIFY(initialContentWidth > chunkList->width());

        QTest::keyClick(window, Qt::Key_End);
        LineNumberGutter *gutter = lineNumberGutter(window);
        QTRY_VERIFY(std::ranges::any_of(gutter->rows(), [](const LineNumberGutter::Row &row) {
            return row.lineNumber == 640;
        }));
        QCOMPARE(chunkList->property("contentWidth").toReal(), initialContentWidth);

        const QPointF centre(window->width() / 2.0, window->height() / 2.0);
        QWheelEvent shiftWheel(centre, window->mapToGlobal(centre), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::ShiftModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &shiftWheel);
        QTRY_VERIFY(chunkList->property("contentX").toReal() > 0);
    }

    void wrapOffDraggingPastEdgesScrollsSidewaysAndDiagonally()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"drag-wide.txt"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            for (int i = 0; i < 80; ++i) {
                file.write("L" + QByteArray::number(i) + " " + QByteArray("0123456789").repeated(25) + "\n");
            }
        }

        TextSettings::instance()->setWrapLines(false);
        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        auto *flickable = window->contentItem()->findChild<QQuickItem *>(u"textFlickable"_s);
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(flickable && edit);

        const QPoint start = pointAt(edit, 0);
        const QPoint pastRight(window->width() + 40, start.y());
        QTest::mousePress(window, Qt::LeftButton, {}, start);
        QTest::mouseMove(window, QPoint(window->width() / 2, start.y()));
        QTest::mouseMove(window, pastRight);
        QTRY_VERIFY_WITH_TIMEOUT(flickable->property("contentX").toReal() > 100, 5000);
        QTest::mouseRelease(window, Qt::LeftButton, {}, pastRight);

        QClipboard *clipboard = QGuiApplication::clipboard();
        clipboard->clear();
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QVERIFY(clipboard->text().startsWith(u"L0 0123456789"_s));
        QVERIFY(clipboard->text().size() > 100);

        const qreal scrolledX = flickable->property("contentX").toReal();
        const QPoint midRight(window->width() - 40, start.y());
        const QPoint pastLeft(-20, start.y());
        QTest::mousePress(window, Qt::LeftButton, {}, midRight);
        QTest::mouseMove(window, QPoint(window->width() / 2, start.y()));
        QTest::mouseMove(window, pastLeft);
        QTRY_VERIFY_WITH_TIMEOUT(flickable->property("contentX").toReal() < scrolledX - 40, 5000);
        QTest::mouseRelease(window, Qt::LeftButton, {}, pastLeft);

        const qreal beforeCornerX = flickable->property("contentX").toReal();
        const qreal beforeCornerY = flickable->property("contentY").toReal();
        const QPoint corner(window->width() + 40, window->height() + 40);
        QTest::mousePress(window, Qt::LeftButton, {}, start);
        QTest::mouseMove(window, QPoint(window->width() / 2, window->height() / 2));
        QTest::mouseMove(window, corner);
        QTRY_VERIFY_WITH_TIMEOUT(flickable->property("contentX").toReal() > beforeCornerX + 40 && flickable->property("contentY").toReal() > beforeCornerY + 40,
                                 5000);
        QTest::mouseRelease(window, Qt::LeftButton, {}, corner);
    }

    void rightToLeftFilesKeepWrappingWithWrapOff()
    {
        TextSettings::instance()->setWrapLines(false);
        Controller controller;
        QVERIFY(showActive(controller, fixture(u"text-arabic.txt"_s)));
        QQuickWindow *window = controller.window()->quickWindow();

        LineNumberGutter *gutter = lineNumberGutter(window);
        QVERIFY(gutter && gutter->isVisible());
        QTRY_VERIFY(std::ranges::any_of(gutter->rows(), [](const LineNumberGutter::Row &row) {
            return row.wrapped;
        }));
        auto *horizontalMarker = window->contentItem()->findChild<QQuickItem *>(u"horizontalScrollMarker"_s);
        QVERIFY(horizontalMarker && !horizontalMarker->isVisible());
    }

    void controlClickOpensLinksInTextFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"links.txt"_s);
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(
                "Visit (https://example.org/docs). Or mailto:cat@example.org today.\n"
                "Not a link: example.org or src/main.cpp:42\n");
        }

        Controller controller;
        QList<QUrl> opened;
        controller.setUrlOpener([&opened](const QUrl &url, const QString &) {
            opened.append(url);
        });
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *edit = firstVisibleTextEdit(window);
        QVERIFY(edit != nullptr);
        auto *overlay = window->contentItem()->findChild<TextLinkOverlay *>(u"textLinkOverlay"_s);
        auto *selection = window->contentItem()->findChild<QQuickItem *>(u"textSelection"_s);
        QVERIFY(overlay != nullptr && selection != nullptr);

        const QString text = edit->property("text").toString();
        const QPoint urlPoint = pointAt(edit, text.indexOf(u"example.org/docs"_s) + 3);
        const QPoint barePoint = pointAt(edit, text.indexOf(u"example.org or"_s) + 3);

        QTest::mouseMove(window, urlPoint);
        QVERIFY(!overlay->isActive());
        QVERIFY(overlay->lines().isEmpty());
        QVERIFY(!selection->property("pointing").toBool());

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, urlPoint);
        QVERIFY(opened.isEmpty());

        QTest::keyPress(window, Qt::Key_Control);
        QTRY_VERIFY(overlay->isActive());
        QCOMPARE(overlay->hoveredUrl(), QUrl(u"https://example.org/docs"_s));
        QTRY_VERIFY(!overlay->lines().isEmpty());
        QVERIFY(selection->property("pointing").toBool());

        QTest::mouseMove(window, barePoint);
        QTRY_VERIFY(!overlay->isActive());
        QVERIFY(!selection->property("pointing").toBool());

        QTest::mouseMove(window, QPoint(window->width() - 30, urlPoint.y()));
        QVERIFY(!overlay->isActive());

        QTest::keyRelease(window, Qt::Key_Control);
        QTest::mouseMove(window, urlPoint);
        QVERIFY(!overlay->isActive());

        controller.setPinned(true);
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, urlPoint);
        QTRY_COMPARE(opened.size(), 1);
        QCOMPARE(opened.constFirst(), QUrl(u"https://example.org/docs"_s));
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);

        const QPoint mailPoint = pointAt(edit, text.indexOf(u"cat@example.org"_s) + 2);
        QTest::mousePress(window, Qt::LeftButton, Qt::ControlModifier, mailPoint);
        QTest::mouseMove(window, mailPoint + QPoint(24, 0));
        QTest::mouseRelease(window, Qt::LeftButton, Qt::ControlModifier, mailPoint + QPoint(24, 0));
        QCOMPARE(opened.size(), 1);

        controller.setPinned(false);
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, mailPoint);
        QTRY_COMPARE(opened.size(), 2);
        QCOMPARE(opened.constLast(), QUrl(u"mailto:cat@example.org"_s));
        QTRY_COMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void controlClickOpensLinksInPdfs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"links.pdf"_s);
        {
            QPdfWriter writer(path);
            writer.setPageSize(QPageSize(QPageSize::A4));
            QTextDocument doc;
            doc.setHtml(u"<p style=\"font-size:18pt\">Visit <a href=\"https://example.org/pdf\">Keek PDF Link</a> now.</p>"_s);
            doc.print(&writer);
        }

        PdfText pdfText;
        pdfText.setSource(QUrl::fromLocalFile(path));
        const QString allText = pdfText.text(0, 0, -1);
        const int linkStart = allText.indexOf(u"Keek PDF Link"_s);
        QVERIFY(linkStart >= 0);
        const QList<QRectF> wordBoxes = pdfText.bounds(0, linkStart, linkStart + 4);
        QVERIFY(!wordBoxes.isEmpty());
        const QPointF linkPagePoint = wordBoxes.constFirst().center();
        QCOMPARE(pdfText.linkUrlAt(0, linkPagePoint), QUrl(u"https://example.org/pdf"_s));
        QVERIFY(!pdfText.linkBoundsAt(0, linkPagePoint).isEmpty());

        Controller controller;
        QList<QUrl> opened;
        controller.setUrlOpener([&opened](const QUrl &url, const QString &) {
            opened.append(url);
        });
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *page = pdfPage(window, 0);
        auto *selection = window->contentItem()->findChild<QQuickItem *>(u"pdfSelection"_s);
        QVERIFY(page != nullptr && selection != nullptr);
        const QPoint scenePoint = onPage(page, linkPagePoint);

        QTest::mouseMove(window, scenePoint);
        QVERIFY(!selection->property("pointing").toBool());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, scenePoint);
        QVERIFY(opened.isEmpty());

        QTest::keyPress(window, Qt::Key_Control);
        QTRY_VERIFY(selection->property("pointing").toBool());
        QTest::keyRelease(window, Qt::Key_Control);
        QTRY_VERIFY(!selection->property("pointing").toBool());

        controller.setPinned(true);
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, scenePoint);
        QTRY_COMPARE(opened.size(), 1);
        QCOMPARE(opened.constFirst(), QUrl(u"https://example.org/pdf"_s));
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);

        controller.setPinned(false);
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, scenePoint);
        QTRY_COMPARE(opened.size(), 2);
        QTRY_COMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void wheelAndTouchpadScrollAtBrowserSpeed()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = writeLines(dir, 200);

        Controller controller;
        QVERIFY(showActive(controller, path));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *flickable = window->contentItem()->findChild<QQuickItem *>(u"textFlickable"_s);
        QVERIFY(flickable != nullptr);
        QCOMPARE(flickable->property("contentY").toReal(), 0.0);

        const QPointF centre(window->width() / 2.0, window->height() / 2.0);
        const qreal expectedNotch = 40.0 * std::max(1, QGuiApplication::styleHints()->wheelScrollLines());
        const QPointingDevice waylandPointer(u"touchpad"_s,
                                             0,
                                             QInputDevice::DeviceType::TouchPad,
                                             QPointingDevice::PointerType::Finger,
                                             QInputDevice::Capability::Position,
                                             5,
                                             0);
        QWheelEvent notch(centre,
                          window->mapToGlobal(centre),
                          QPoint(0, -15),
                          QPoint(0, -120),
                          Qt::NoButton,
                          Qt::NoModifier,
                          Qt::NoScrollPhase,
                          false,
                          Qt::MouseEventNotSynthesized,
                          &waylandPointer);
        QCoreApplication::sendEvent(window, &notch);
        QTRY_VERIFY(std::abs(flickable->property("contentY").toReal() - expectedNotch) <= 1.0);

        const qreal beforePad = flickable->property("contentY").toReal();
        QWheelEvent begin(centre, window->mapToGlobal(centre), QPoint(), QPoint(), Qt::NoButton, Qt::NoModifier, Qt::ScrollBegin, false);
        QCoreApplication::sendEvent(window, &begin);
        for (int i = 0; i < 4; ++i) {
            QWheelEvent pad(centre, window->mapToGlobal(centre), QPoint(0, -25), QPoint(0, -50), Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false);
            QCoreApplication::sendEvent(window, &pad);
            QTest::qWait(10);
        }
        const qreal atRelease = flickable->property("contentY").toReal();
        QVERIFY(atRelease > beforePad + 200.0);
        QWheelEvent end(centre, window->mapToGlobal(centre), QPoint(), QPoint(), Qt::NoButton, Qt::NoModifier, Qt::ScrollEnd, false);
        QCoreApplication::sendEvent(window, &end);
        QTRY_VERIFY(flickable->property("contentY").toReal() > atRelease + 50.0);
        QTRY_VERIFY(!flickable->property("moving").toBool());
    }
};

QTEST_MAIN(SelectionTest)

#include "tst_selection.moc"
