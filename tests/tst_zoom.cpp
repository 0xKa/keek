#include "controller.h"
#include "defaultsettings.h"
#include "fixtures.h"
#include "imagecompare.h"
#include "linenumbergutter.h"
#include "popupwindow.h"
#include "testenvironment.h"
#include "textsettings.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QJsonObject>
#include <QNativeGestureEvent>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <functional>

using namespace Qt::StringLiterals;

namespace
{
QString status(const Controller &controller)
{
    return controller.state()["status"_L1].toString();
}

int zoom(const Controller &controller)
{
    return controller.state()["zoom"_L1].toInt(-1);
}

bool showActive(Controller &controller, const QStringList &paths)
{
    controller.show(paths);
    if (!QTest::qWaitFor([&controller] {
            return status(controller) == u"ready"_s;
        })) {
        return false;
    }
    QQuickWindow *window = controller.window()->quickWindow();
    window->requestActivate();
    return QTest::qWaitForWindowActive(window);
}

QQuickItem *find(QQuickItem *item, const std::function<bool(QQuickItem *)> &matches)
{
    if (!item->isVisible() || item->opacity() <= 0) {
        return nullptr;
    }
    if (matches(item)) {
        return item;
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = find(child, matches)) {
            return found;
        }
    }
    return nullptr;
}

QQuickItem *named(const Controller &controller, const QString &name)
{
    return find(controller.window()->quickWindow()->contentItem(), [&name](QQuickItem *item) {
        return item->objectName() == name;
    });
}

QQuickItem *pdfPage(const Controller &controller, int index)
{
    return find(controller.window()->quickWindow()->contentItem(), [index](QQuickItem *item) {
        return item->property("paper").value<QQuickItem *>() && item->property("index").toInt() == index;
    });
}

void wheel(QQuickWindow *window, QPointF point, int angle, Qt::KeyboardModifiers modifiers = Qt::ControlModifier)
{
    static ulong timestamp = 1000;
    QWheelEvent event(point, window->mapToGlobal(point), QPoint(), QPoint(0, angle), Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
    event.setTimestamp(timestamp += 1000);
    QCoreApplication::sendEvent(window, &event);
}

void pinch(QQuickWindow *window, QPointF point, const QList<qreal> &factors)
{
    static QPointingDevice touchpad(u"touchpad"_s,
                                    4242,
                                    QInputDevice::DeviceType::TouchPad,
                                    QPointingDevice::PointerType::Finger,
                                    QInputDevice::Capability::Position | QInputDevice::Capability::PixelScroll,
                                    5,
                                    0);
    const auto send = [&](Qt::NativeGestureType type, qreal value) {
        QNativeGestureEvent event(type, &touchpad, 2, point, point, window->mapToGlobal(point), value, QPointF());
        QCoreApplication::sendEvent(window, &event);
    };
    send(Qt::BeginNativeGesture, 0);
    for (const qreal factor : factors) {
        send(Qt::ZoomNativeGesture, factor - 1);
    }
    send(Qt::EndNativeGesture, 0);
}

QPointF fractionUnder(const QQuickItem *item, QPointF point)
{
    const QPointF local = item->mapFromScene(point);
    return {local.x() / item->width(), local.y() / item->height()};
}

QString writeLines(const QTemporaryDir &dir, const QString &name, int count)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return {};
    }
    for (int i = 1; i <= count; ++i) {
        file.write("line " + QByteArray::number(i) + "\n");
    }
    return path;
}

int lineAt(const LineNumberGutter *gutter, qreal sceneY)
{
    const qreal y = gutter->mapFromScene(QPointF(0, sceneY)).y();
    for (const LineNumberGutter::Row &row : gutter->rows()) {
        if (y >= row.y && y < row.y + row.height) {
            return row.lineNumber;
        }
    }
    return -1;
}
}

class ZoomTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"TypeError|RangeError|ReferenceError|Binding loop"_s));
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

    void keysZoomAnImageWithoutResizingThePopup()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"image-landscape.png"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QSize size = window->size();
        QCOMPARE(zoom(controller), 100);

        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        QCOMPARE(zoom(controller), 125);
        QTest::keyClick(window, Qt::Key_Equal, Qt::ControlModifier);
        QCOMPARE(zoom(controller), 156);
        const QQuickItem *image = named(controller, u"previewImage"_s);
        QVERIFY(image);
        QCOMPARE(image->width(), 1000.0);
        auto *notice = window->contentItem()->findChild<QQuickItem *>(u"copyNotice"_s);
        QVERIFY(notice);
        QCOMPARE(notice->property("message").toString(), u"156%"_s);

        QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier);
        QCOMPARE(zoom(controller), 100);
        QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier);
        QCOMPARE(zoom(controller), 80);
        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(zoom(controller), 100);

        for (int i = 0; i < 40; ++i) {
            QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        }
        QCOMPARE(zoom(controller), 3200);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(window->size(), size);
        QCOMPARE(controller.state()["resized"_L1].toBool(), false);
    }

    void aLargeImageStopsAtFullSizeAndDecodesSharply()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"image-large.webp"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const int fitted = zoom(controller);
        QVERIFY(fitted > 0 && fitted < 100);
        QQuickItem *image = named(controller, u"previewImage"_s);
        QVERIFY(image);
        QVERIFY(image->property("sourceSize").toSize().width() < 3840);
        const QImage before = stableGrab(window);

        QStringList seen;
        for (int i = 0; i < 8; ++i) {
            QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
            seen.append(QString::number(zoom(controller)));
        }
        QVERIFY2(seen.contains(u"100"_s), qPrintable(seen.join(u' ')));
        QTest::keyClick(window, Qt::Key_1, Qt::ControlModifier);
        QCOMPARE(zoom(controller), 100);
        QCOMPARE(status(controller), u"loading"_s);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(image->property("sourceSize").toSize(), QSize(3840, 2160));
        QCOMPARE(image->width(), 3840.0);

        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(zoom(controller), fitted);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTRY_VERIFY_WITH_TIMEOUT(named(controller, u"copyNotice"_s) == nullptr, 5000);
        QVERIFY(differingFraction(stableGrab(window), before) < 0.001);
    }

    void theWheelZoomsAroundThePointer()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"image-dark.jpg"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const int fitted = zoom(controller);
        const QQuickItem *image = named(controller, u"previewImage"_s);
        QVERIFY(image);
        const QPointF point(window->width() * 0.7, window->height() * 0.6);
        const QPointF before = fractionUnder(image, point);

        for (int i = 0; i < 4; ++i) {
            wheel(window, point, 120);
            const QPointF now = fractionUnder(image, point);
            QVERIFY2(std::abs(now.x() - before.x()) < 0.002 && std::abs(now.y() - before.y()) < 0.002,
                     qPrintable(u"%1,%2 became %3,%4"_s.arg(before.x()).arg(before.y()).arg(now.x()).arg(now.y())));
        }
        QVERIFY(zoom(controller) > fitted * 1.5);
        for (int i = 0; i < 8 && zoom(controller) != fitted; ++i) {
            wheel(window, point, -120);
        }
        QCOMPARE(zoom(controller), fitted);

        wheel(window, point, 120, Qt::NoModifier);
        QCOMPARE(zoom(controller), fitted);
    }

    void pinchingZoomsAndMiddleClickStillCloses()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"image-landscape.png"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QQuickItem *image = named(controller, u"previewImage"_s);
        QVERIFY(image);
        const QPointF point(window->width() * 0.3, window->height() * 0.7);
        const QPointF before = fractionUnder(image, point);

        pinch(window, point, {1.2, 1.25, 1.2});
        QCOMPARE(zoom(controller), 180);
        const QPointF now = fractionUnder(image, point);
        QVERIFY(std::abs(now.x() - before.x()) < 0.004 && std::abs(now.y() - before.y()) < 0.004);
        pinch(window, point, {0.5});
        QCOMPARE(zoom(controller), 90);
        wheel(window, point, 120);
        QCOMPARE(zoom(controller), 100);

        QTest::mouseClick(window, Qt::MiddleButton, {}, point.toPoint());
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void aZoomedImagePansAndArrowsStillChangeFiles()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"image-landscape.png"_s), fixture(u"image-dark.jpg"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QQuickItem *flickable = named(controller, u"imageFlickable"_s);
        QVERIFY(flickable);
        const QPoint centre(window->width() / 2, window->height() / 2);

        QTest::mouseDClick(window, Qt::LeftButton, {}, centre);
        QCOMPARE(zoom(controller), 200);
        const qreal startX = flickable->property("contentX").toReal();
        const qreal startY = flickable->property("contentY").toReal();
        QVERIFY(startX > 0 && startY > 0);

        QTest::keyClick(window, Qt::Key_Right, Qt::ControlModifier);
        QCOMPARE(flickable->property("contentX").toReal(), startX + 40);
        QTest::keyClick(window, Qt::Key_Up, Qt::ControlModifier);
        QCOMPARE(flickable->property("contentY").toReal(), startY - 40);
        wheel(window, centre, 120, Qt::ShiftModifier);
        QCOMPARE(flickable->property("contentX").toReal(), startX);
        wheel(window, centre, -120, Qt::NoModifier);
        QTRY_VERIFY(flickable->property("contentY").toReal() > startY - 40);
        QTRY_VERIFY(!flickable->property("moving").toBool());

        const qreal beforeDrag = flickable->property("contentX").toReal();
        QTest::mousePress(window, Qt::LeftButton, {}, centre);
        for (int i = 1; i <= 10; ++i) {
            QTest::mouseMove(window, centre + QPoint(i * 10, 0), 10);
        }
        QVERIFY(flickable->property("contentX").toReal() < beforeDrag - 40);
        QTest::mouseRelease(window, Qt::LeftButton, {}, centre + QPoint(100, 0));
        QTRY_VERIFY(!flickable->property("moving").toBool());

        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 50);
        QTest::mouseDClick(window, Qt::LeftButton, {}, centre);
        QCOMPARE(zoom(controller), 100);

        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(controller.currentFile(), fixture(u"image-dark.jpg"_s));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QVERIFY(zoom(controller) < 100);
        QTest::keyClick(window, Qt::Key_Left);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(zoom(controller), 100);
    }

    void draggingTheScrollMarkersMovesAZoomedImage()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"image-landscape.png"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QQuickItem *flickable = named(controller, u"imageFlickable"_s);
        QVERIFY(flickable);
        QTest::mouseDClick(window, Qt::LeftButton, {}, QPoint(window->width() / 2, window->height() / 2));
        QCOMPARE(zoom(controller), 200);

        for (const bool vertical : {true, false}) {
            const QQuickItem *marker = named(controller, vertical ? u"verticalScrollMarker"_s : u"horizontalScrollMarker"_s);
            QVERIFY(marker && marker->isVisible());
            const char *position = vertical ? "contentY" : "contentX";
            const char *other = vertical ? "contentX" : "contentY";
            const qreal otherBefore = flickable->property(other).toReal();
            const qreal along = marker->property("thumbOffset").toReal() + marker->property("thumbLength").toReal() / 2;
            const QPoint start = marker->mapToScene(vertical ? QPointF(marker->width() - 1, along) : QPointF(along, marker->height() - 1)).toPoint();
            const QPoint away = vertical ? QPoint(0, window->height()) : QPoint(window->width(), 0);
            QTest::mousePress(window, Qt::LeftButton, {}, start);
            QTest::mouseMove(window, start - away);
            QCOMPARE(flickable->property(position).toReal(), 0.0);
            QTest::mouseMove(window, start + away);
            const qreal end = vertical ? flickable->property("contentHeight").toReal() - flickable->height()
                                       : flickable->property("contentWidth").toReal() - flickable->width();
            QCOMPARE(flickable->property(position).toReal(), end);
            QTest::mouseRelease(window, Qt::LeftButton, {}, start + away);
            QCOMPARE(flickable->property(other).toReal(), otherBefore);
        }
        QCOMPARE(zoom(controller), 200);
    }

    void aVectorImageIsRedrawnAtEachZoom()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"image-vector.svg"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QQuickItem *image = named(controller, u"previewImage"_s);
        QVERIFY(image);
        QCOMPARE(zoom(controller), 100);
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(image->property("sourceSize").toSize().width(), 640);
        for (int i = 0; i < 20; ++i) {
            QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        }
        QCOMPARE(zoom(controller), 800);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(image->property("sourceSize").toSize().width(), 4096);
    }

    void anImageTooLargeToDecodeInFullKeepsItsSmallerVersion()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"large.jpg"_s);
        QImage large(4000, 2250, QImage::Format_RGB32);
        large.fill(Qt::darkCyan);
        QVERIFY(large.save(path));

        const int limit = QImageReader::allocationLimit();
        const auto restore = qScopeGuard([limit] {
            QImageReader::setAllocationLimit(limit);
        });
        QImageReader::setAllocationLimit(20);

        Controller controller;
        QVERIFY(showActive(controller, {path}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QQuickItem *image = named(controller, u"previewImage"_s);
        QVERIFY(image);
        const QSize fitted = image->property("sourceSize").toSize();
        QTest::keyClick(window, Qt::Key_1, Qt::ControlModifier);
        QTest::qWait(200);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(zoom(controller), 100);
        QCOMPARE(image->property("sourceSize").toSize(), fitted);
        QCOMPARE(image->width(), 4000.0);
    }

    void aPdfZoomsAroundThePointerAndScrollsSideways()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"pdf-document.pdf"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QSize size = window->size();
        const int fitted = zoom(controller);
        QVERIFY(fitted > 0 && fitted <= 100);
        const QPointF point(window->width() * 0.6, window->height() * 0.7);
        const auto under = [&controller, point] {
            QQuickItem *page = pdfPage(controller, 0);
            return page ? fractionUnder(page->property("paper").value<QQuickItem *>(), point) : QPointF(-1, -1);
        };
        const QPointF before = under();
        for (int i = 0; i < 4; ++i) {
            wheel(window, point, 120);
            const QPointF now = under();
            QVERIFY2(std::abs(now.x() - before.x()) < 0.004 && std::abs(now.y() - before.y()) < 0.004,
                     qPrintable(u"%1,%2 became %3,%4"_s.arg(before.x()).arg(before.y()).arg(now.x()).arg(now.y())));
        }
        QVERIFY(zoom(controller) > 150);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(window->size(), size);

        const auto paperX = [&controller] {
            return pdfPage(controller, 0)->property("paper").value<QQuickItem *>()->mapToScene(QPointF()).x();
        };
        const qreal left = paperX();
        QVERIFY(left < 0);
        QTest::keyClick(window, Qt::Key_Left, Qt::ControlModifier);
        QCOMPARE(paperX(), left + 40);
        wheel(window, point, -120, Qt::ShiftModifier);
        QCOMPARE(paperX(), left);

        QClipboard *clipboard = QGuiApplication::clipboard();
        clipboard->clear();
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QVERIFY(clipboard->text().size() > 20);

        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(zoom(controller), fitted);
        QTRY_COMPARE(status(controller), u"ready"_s);
    }

    void aPdfKeepsItsPlaceOnALaterPage()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"pdf-document.pdf"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_End);
        int last = 0;
        while (pdfPage(controller, last + 1)) {
            ++last;
        }
        QVERIFY(last > 0);
        const QPointF point(window->width() / 2.0, window->height() * 0.4);
        const auto under = [&controller, point, last] {
            QQuickItem *page = pdfPage(controller, last);
            return page ? fractionUnder(page->property("paper").value<QQuickItem *>(), point) : QPointF(-1, -1);
        };
        const QPointF before = under();
        for (int i = 0; i < 4; ++i) {
            wheel(window, point, 120);
        }
        const QPointF now = under();
        QVERIFY2(std::abs(now.y() - before.y()) < 0.004, qPrintable(u"%1 became %2"_s.arg(before.y()).arg(now.y())));
    }

    void textGrowsAndKeepsTheLineUnderThePointer_data()
    {
        QTest::addColumn<int>("lines");
        QTest::addColumn<bool>("wrap");
        QTest::newRow("one piece") << 450 << true;
        QTest::newRow("chunks") << 2000 << true;
        QTest::newRow("chunks without wrapping") << 2000 << false;
    }

    void textGrowsAndKeepsTheLineUnderThePointer()
    {
        QFETCH(int, lines);
        QFETCH(bool, wrap);
        TextSettings::instance()->setWrapLines(wrap);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Controller controller;
        QVERIFY(showActive(controller, {writeLines(dir, u"lines.txt"_s, lines)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QSize size = window->size();
        QCOMPARE(zoom(controller), 100);

        auto *gutter = window->contentItem()->findChild<LineNumberGutter *>(u"lineNumberGutter"_s);
        QVERIFY(gutter);
        QTRY_VERIFY(!gutter->rows().isEmpty());
        const qreal rowHeight = gutter->rows().constFirst().height;
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        QCOMPARE(zoom(controller), 110);
        QTRY_VERIFY(gutter->rows().constFirst().height > rowHeight);
        QCOMPARE(gutter->rows().constFirst().lineNumber, 1);
        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(zoom(controller), 100);

        for (int i = 0; i < 4; ++i) {
            QTest::keyClick(window, Qt::Key_PageDown);
        }
        stableGrab(window);
        const QPointF point(window->width() / 2.0, gutter->mapToScene(QPointF(0, gutter->rows().at(10).y + gutter->rows().at(10).height / 2)).y());
        const int line = lineAt(gutter, point.y());
        QVERIFY(line > 50);
        for (int i = 0; i < 6; ++i) {
            wheel(window, point, 120);
        }
        QVERIFY(zoom(controller) >= 170);
        stableGrab(window);
        QCOMPARE(lineAt(gutter, point.y()), line);
        for (int i = 0; i < 12; ++i) {
            wheel(window, point, -120);
        }
        QVERIFY(zoom(controller) < 70);
        stableGrab(window);
        QCOMPARE(lineAt(gutter, point.y()), line);
        QCOMPARE(window->size(), size);
    }

    void theTextSizeStaysUntilThePopupCloses()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString first = writeLines(dir, u"a.txt"_s, 30);
        const QString second = writeLines(dir, u"b.txt"_s, 30);
        Controller controller;
        QVERIFY(showActive(controller, {first, fixture(u"image-landscape.png"_s), second}));
        QQuickWindow *window = controller.window()->quickWindow();
        for (int i = 0; i < 4; ++i) {
            QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        }
        const int grown = zoom(controller);
        QVERIFY(grown >= 140);

        QTest::keyClick(window, Qt::Key_Right);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(zoom(controller), 100);
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(zoom(controller), grown);

        controller.hide();
        QVERIFY(controller.state()["zoom"_L1].isNull());
        QVERIFY(showActive(controller, {second}));
        QCOMPARE(zoom(controller), 100);
    }

    void otherPreviewsDoNotZoom_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("folder") << u"folder"_s;
        QTest::newRow("archive") << u"archive-files.zip"_s;
        QTest::newRow("audio") << u"audio-tone.flac"_s;
        QTest::newRow("video") << u"video-clip.webm"_s;
        QTest::newRow("binary") << u"binary.bin"_s;
    }

    void otherPreviewsDoNotZoom()
    {
        QFETCH(QString, name);
        Controller controller;
        QVERIFY(showActive(controller, {fixture(name)}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        wheel(window, QPointF(window->width() / 2.0, window->height() / 2.0), 120);
        QVERIFY(controller.state()["zoom"_L1].isNull());
        QString error;
        QVERIFY(!controller.zoomTo(150, &error));
        QCOMPARE(error, u"This preview cannot be zoomed"_s);
    }
};

QTEST_MAIN(ZoomTest)

#include "tst_zoom.moc"
