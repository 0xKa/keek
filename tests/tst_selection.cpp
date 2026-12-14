#include "controller.h"
#include "fixtures.h"
#include "imagecompare.h"
#include "popupwindow.h"
#include "testenvironment.h"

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

        QTest::mouseClick(window, Qt::LeftButton, {}, pointAt(edit, 3));
        QCOMPARE(stableGrab(window), before);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), path);

        QTest::mouseClick(window, Qt::LeftButton, {}, pointAt(edit, 23));
        QTest::mouseClick(window, Qt::LeftButton, Qt::ShiftModifier, pointAt(edit, 28));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), u"third"_s);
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
