#include "controller.h"
#include "fixtures.h"
#include "imagecompare.h"
#include "pdftext.h"
#include "popupwindow.h"
#include "testenvironment.h"
#include "textfile.h"

#include <QClipboard>
#include <QFile>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>

#include <algorithm>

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
}

class SelectionTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"TypeError|RangeError|Binding loop"_s));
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
        QCOMPARE(stableGrab(window), before);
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
        QVERIFY(differingFraction(before, stableGrab(window), 0) > 0.001);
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
        QVERIFY(differingFraction(before, stableGrab(window), 0) > 0.001);
    }
};

QTEST_MAIN(SelectionTest)

#include "tst_selection.moc"
