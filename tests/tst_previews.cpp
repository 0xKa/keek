#include "controller.h"
#include "desktopsettings.h"
#include "fixtures.h"
#include "imagecompare.h"
#include "mediasettings.h"
#include "popupwindow.h"
#include "testenvironment.h"
#include "textfile.h"
#include "thumbnail.h"

#include <KIO/PreviewJob>

#include <QClipboard>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>

#include <algorithm>
#include <cstring>
#include <memory>

using namespace Qt::StringLiterals;

namespace
{
constexpr double maximumDifferingFraction = 0.001;

QString status(const Controller &controller)
{
    return controller.state()["status"_L1].toString();
}

bool settled(const Controller &controller)
{
    const QString current = status(controller);
    return current == "ready"_L1 || current == "error"_L1;
}

QString kdeglobalsPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/kdeglobals"_s;
}

bool writeAnimationFactor(const char *factor)
{
    const QString path = kdeglobalsPath();
    if (!path.startsWith(QStringLiteral(KEEK_TEST_HOME "/")) || !QDir().mkpath(QFileInfo(path).path())) {
        return false;
    }
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(QByteArray("[KDE]\nAnimationDurationFactor=") + factor + '\n') > 0;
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

class PreviewsTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_copies;
    std::unique_ptr<Controller> m_fixtureController;

    static QString kdeglobalsPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/kdeglobals"_s;
    }

private Q_SLOTS:
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"TypeError|RangeError|Binding loop"_s));
        if (m_fixtureController && std::strcmp(QTest::currentTestFunction(), "fixtures") != 0) {
            m_fixtureController.reset();
        }
    }

    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
        QVERIFY(m_copies.isValid());
        QVERIFY(QDir(m_copies.path()).mkdir(u"locked"_s));
        QVERIFY(QFile::copy(fixture("text-plain.txt"), m_copies.filePath(u"unreadable.txt"_s)));
        QVERIFY(copyFixtures(m_copies.path()));
        for (const QString &name : {u"unreadable.txt"_s, u"locked"_s}) {
            QVERIFY(setFixtureTime(m_copies.filePath(name)));
            QVERIFY(QFile::setPermissions(m_copies.filePath(name), QFile::Permissions()));
        }
    }

    void cleanupTestCase()
    {
        m_fixtureController.reset();
        QFile::remove(kdeglobalsPath());
        QFile::setPermissions(m_copies.filePath(u"locked"_s), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }

    void fixtures_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("renderer");
        QTest::addColumn<QString>("status");

        const auto row = [](const char *file, const char *renderer, const char *status) {
            QTest::newRow(file) << QString::fromUtf8(file) << QString::fromUtf8(renderer) << QString::fromUtf8(status);
        };
        row("image-landscape.png", "image", "ready");
        row("image-portrait.jpg", "image", "ready");
        row("image-small.png", "image", "ready");
        row("image-wide.webp", "image", "ready");
        row("image-vector.svg", "image", "ready");
        row("image-broken.png", "image", "error");
        row("text-plain.txt", "text", "ready");
        row("text-code.cpp", "text", "ready");
        row("text-script.py", "text", "ready");
        row("text-data.json", "text", "ready");
        row("text-notes.md", "text", "ready");
        row("text-settings.ini", "text", "ready");
        row("text-long.txt", "text", "ready");
        row("text-arabic.txt", "text", "ready");
        row("text-arabic-first.txt", "text", "ready");
        row("pdf-document.pdf", "pdf", "ready");
        row("pdf-broken.pdf", "pdf", "error");
        row("pdf-password.pdf", "pdf", "error");
        row("video-clip.webm", "video", "ready");
        row("video-broken.mp4", "fallback", "ready");
        row("audio-tone.flac", "audio", "ready");
        row("binary.bin", "fallback", "ready");
        row("empty", "fallback", "ready");
        row("folder", "folder", "ready");
        row("archive-files.zip", "archive", "ready");
        row("archive-project.tar.gz", "archive", "ready");
        row("archive-broken.zip", "archive", "error");
        row("archive-password.7z", "archive", "error");
        row("missing.png", "fallback", "error");
        row("unreadable.txt", "fallback", "error");
        row("locked", "fallback", "error");
    }

    void fixtures()
    {
        QFETCH(QString, file);
        QFETCH(QString, renderer);
        QFETCH(QString, status);

        if ((file == "unreadable.txt"_L1 || file == "locked"_L1) && QFileInfo(m_copies.filePath(file)).isReadable()) {
            QSKIP("Permissions are not enforced for this user");
        }

        if (!m_fixtureController) {
            const QString globals = kdeglobalsPath();
            QVERIFY2(globals.startsWith(QStringLiteral(KEEK_TEST_HOME "/")), qPrintable(u"Refusing to replace %1"_s.arg(globals)));
            QVERIFY(QDir().mkpath(QFileInfo(globals).path()));
            QFile config(globals);
            QVERIFY(config.open(QIODevice::WriteOnly));
            QVERIFY(config.write("[KDE]\nAnimationDurationFactor=0\n") > 0);
            config.close();
            m_fixtureController = std::make_unique<Controller>();
            QVERIFY(QFile::remove(globals));
        }
        Controller &controller = *m_fixtureController;
        QVERIFY(controller.isReady());
        controller.hide();
        controller.show({m_copies.filePath(file)});
        QTRY_VERIFY(settled(controller));

        const QJsonObject state = controller.state();
        QCOMPARE(state["renderer"_L1].toString(), renderer);
        QCOMPARE(state["status"_L1].toString(), status);
        QCOMPARE(state["lastError"_L1].isNull(), status == "ready"_L1);

        const QImage actual = stableGrab(controller.window()->quickWindow());
        const QString referencePath = QStringLiteral(KEEK_REFERENCE_DIR "/") + file + ".png"_L1;

        if (qEnvironmentVariableIsSet("KEEK_UPDATE_REFERENCES")) {
            QVERIFY(QDir().mkpath(QStringLiteral(KEEK_REFERENCE_DIR)));
            QVERIFY(actual.save(referencePath));
            return;
        }

        const QImage expected(referencePath);
        QVERIFY2(!expected.isNull(), qPrintable(u"No reference image at %1"_s.arg(referencePath)));

        const double difference = differingFraction(actual, expected);
        if (difference > maximumDifferingFraction) {
            QVERIFY(QDir().mkpath(QStringLiteral(KEEK_TEST_OUTPUT_DIR)));
            const QString actualPath = QStringLiteral(KEEK_TEST_OUTPUT_DIR "/") + file + ".actual.png"_L1;
            actual.save(actualPath);
            QFAIL(qPrintable(u"%1% of the pixels differ from the reference; the popup as drawn is in %2"_s.arg(difference * 100, 0, 'f', 2).arg(actualPath)));
        }
    }

    void thePopupFitsTheFile_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QSize>("size");
        QTest::newRow("wide image at its own size") << fixture(u"image-wide.webp"_s) << QSize(1600, 340);
        QTest::newRow("small image at the minimum") << fixture(u"image-small.png"_s) << QSize(480, 320);
        QTest::newRow("portrait image") << fixture(u"image-portrait.jpg"_s) << QSize(480, 640);
        QTest::newRow("first PDF page whole") << fixture(u"pdf-document.pdf"_s) << QSize(608, 865);
        QTest::newRow("large image shrunk to the screen") << m_copies.filePath(u"large.png"_s) << QSize(1171, 918);
        QTest::newRow("error with its message") << fixture(u"image-broken.png"_s) << QSize(496, 351);
    }

    void thePopupFitsTheFile()
    {
        QFETCH(QString, file);
        QFETCH(QSize, size);

        QImage large(4000, 3000, QImage::Format_RGB32);
        large.fill(Qt::darkCyan);
        QVERIFY(QFileInfo::exists(m_copies.filePath(u"large.png"_s)) || large.save(m_copies.filePath(u"large.png"_s)));

        Controller controller;
        controller.show({file});
        QTRY_VERIFY(settled(controller));
        QTRY_COMPARE(controller.window()->size(), size);
    }

    void movingFitsThePopupToEachFile()
    {
        Controller controller;
        controller.show({fixture(u"image-small.png"_s), fixture(u"image-wide.webp"_s), fixture(u"image-portrait.jpg"_s)});
        QTRY_COMPARE(controller.window()->size(), QSize(480, 320));

        QVERIFY(controller.next());
        QTRY_COMPARE(controller.window()->size(), QSize(1600, 340));

        QVERIFY(controller.next());
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTRY_VERIFY(controller.window()->size().width() < 1600);
        const QSize portrait = controller.window()->size();
        QVERIFY(portrait.height() > 340);

        QVERIFY(controller.previous());
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTRY_COMPARE(controller.window()->size(), QSize(1600, 340));

        QVERIFY(controller.previous());
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTRY_COMPARE(controller.window()->size(), QSize(480, 320));
    }

    void movingAnimatesTheResize()
    {
        QVERIFY(writeAnimationFactor("4"));
        QSet<int> widths;
        Controller controller;
        controller.show({fixture(u"image-wide.webp"_s), fixture(u"image-small.png"_s)});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTRY_COMPARE(controller.window()->size(), QSize(1600, 340));
        QQuickItem *root = controller.window()->quickWindow()->contentItem()->childItems().value(0);
        QVERIFY(root);
        QCOMPARE(root->property("resizeDuration").toInt(), 480);

        connect(controller.window()->quickWindow(), &QWindow::widthChanged, this, [&widths](int width) {
            widths.insert(width);
        });
        QVERIFY(controller.next());
        QTRY_COMPARE_WITH_TIMEOUT(status(controller), u"ready"_s, 10000);
        QCOMPARE(controller.window()->size(), QSize(480, 320));
        QCOMPARE(root->property("resizing").toBool(), false);
        QVERIFY2(widths.size() > 2, qPrintable(u"Only %1 widths on the way"_s.arg(widths.size())));
        QVERIFY(QFile::remove(kdeglobalsPath()));
    }

    void theOldPreviewKeepsItsSizeWhileItFades()
    {
        QVERIFY(writeAnimationFactor("4"));
        Controller controller;
        controller.show({fixture(u"image-wide.webp"_s), fixture(u"image-small.png"_s)});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTRY_COMPARE(controller.window()->size(), QSize(1600, 340));
        QQuickItem *root = controller.window()->quickWindow()->contentItem()->childItems().value(0);
        QVERIFY(root);

        QVERIFY(controller.next());
        QTRY_VERIFY(root->property("leaving").toBool());
        QObject *leaving = qvariant_cast<QObject *>(root->property("back"));
        QVERIFY(leaving);
        QTRY_VERIFY(controller.window()->size().width() < 1500);
        QVERIFY(root->property("leaving").toBool());
        QCOMPARE(leaving->property("width").toReal(), 1600.0);
        QTRY_COMPARE_WITH_TIMEOUT(status(controller), u"ready"_s, 10000);
        QVERIFY(QFile::remove(kdeglobalsPath()));
    }

    void reopeningStartsFromTheFilesOwnSize()
    {
        Controller controller;
        controller.show({fixture(u"image-wide.webp"_s), fixture(u"image-small.png"_s)});
        QTRY_COMPARE(controller.window()->size(), QSize(1600, 340));

        controller.hide();
        controller.show({fixture(u"image-small.png"_s)});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(controller.window()->size(), QSize(480, 320));
    }

    void anArchiveOpensAtItsFinalSizeWithoutJumping()
    {
        Controller controller;
        QQuickWindow *window = controller.window()->quickWindow();

        for (const QString &name : {u"archive-files.zip"_s, u"archive-broken.zip"_s}) {
            QList<QSize> visibleSizes;
            const auto recordSize = [window, &visibleSizes] {
                const QSize size = window->size();
                if (visibleSizes.isEmpty() || visibleSizes.constLast() != size) {
                    visibleSizes.append(size);
                }
            };
            const auto onVisible = QObject::connect(window, &QWindow::visibleChanged, this, [&recordSize](bool visible) {
                if (visible) {
                    recordSize();
                }
            });
            const auto onWidth = QObject::connect(window, &QWindow::widthChanged, this, [window, &visibleSizes, &recordSize] {
                if (window->isVisible() && !visibleSizes.isEmpty()) {
                    recordSize();
                }
            });
            const auto onHeight = QObject::connect(window, &QWindow::heightChanged, this, [window, &visibleSizes, &recordSize] {
                if (window->isVisible() && !visibleSizes.isEmpty()) {
                    recordSize();
                }
            });

            controller.show({fixture(name)});
            QVERIFY(!window->isVisible());
            QTRY_VERIFY(settled(controller));
            QTest::qWait(50);

            QObject::disconnect(onVisible);
            QObject::disconnect(onWidth);
            QObject::disconnect(onHeight);
            QCOMPARE(visibleSizes, QList<QSize>{window->size()});
            controller.hide();
        }
    }

    void theTitleShowsThePositionInTheList()
    {
        Controller controller;
        controller.show({fixture(u"text-plain.txt"_s), fixture(u"text-code.cpp"_s)});
        QQuickItem *root = controller.window()->quickWindow()->contentItem()->childItems().value(0);
        QVERIFY(root);
        auto *position = root->findChild<QQuickItem *>(u"position"_s);
        QVERIFY(position);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QVERIFY(position->isVisible());
        QCOMPARE(position->property("text").toString(), u"1 / 2"_s);

        QVERIFY(controller.next());
        QCOMPARE(position->property("text").toString(), u"2 / 2"_s);

        controller.show({fixture(u"missing.png"_s)});
        QVERIFY(!position->isVisible());
    }

    void readyMeansTheContentHasFadedIn()
    {
        Controller controller;
        controller.show({fixture(u"text-plain.txt"_s), fixture(u"text-code.cpp"_s)});
        QQuickItem *root = controller.window()->quickWindow()->contentItem()->childItems().value(0);
        QVERIFY(root);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(root->property("revealProgress").toReal(), 1.0);

        QVERIFY(controller.next());
        QCOMPARE(status(controller), u"loading"_s);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(root->property("revealProgress").toReal(), 1.0);
    }

    void theOldPreviewStaysUntilTheNewOneIsSized()
    {
        Controller controller;
        controller.show({fixture(u"text-plain.txt"_s), fixture(u"image-landscape.png"_s)});
        QQuickItem *root = controller.window()->quickWindow()->contentItem()->childItems().value(0);
        QVERIFY(root);
        const auto slot = [root](const char *name) {
            return qvariant_cast<QObject *>(root->property(name));
        };
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(slot("front")->property("source").toUrl(), QUrl::fromLocalFile(fixture(u"text-plain.txt"_s)));

        QVERIFY(controller.next());
        QCOMPARE(slot("front")->property("source").toUrl(), QUrl::fromLocalFile(fixture(u"text-plain.txt"_s)));
        QCOMPARE(slot("back")->property("source").toUrl(), QUrl::fromLocalFile(fixture(u"image-landscape.png"_s)));

        QTRY_COMPARE(slot("front")->property("source").toUrl(), QUrl::fromLocalFile(fixture(u"image-landscape.png"_s)));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(slot("back")->property("loaded").toBool(), false);
    }

    void anErrorReplacesThePreviewWithoutAFade()
    {
        Controller controller;
        controller.show({fixture(u"text-plain.txt"_s), fixture(u"image-broken.png"_s)});
        QQuickItem *root = controller.window()->quickWindow()->contentItem()->childItems().value(0);
        QVERIFY(root);
        QTRY_COMPARE(status(controller), u"ready"_s);

        QVERIFY(controller.next());
        QTRY_COMPARE(status(controller), u"error"_s);
        QCOMPARE(qvariant_cast<QObject *>(root->property("back"))->property("loaded").toBool(), false);
        QCOMPARE(root->property("revealProgress").toReal(), 1.0);
    }

    void theFadeFollowsThePlasmaAnimationSpeed()
    {
        QVERIFY2(kdeglobalsPath().startsWith(QStringLiteral(KEEK_TEST_HOME "/")), qPrintable(u"Refusing to replace %1"_s.arg(kdeglobalsPath())));

        QVERIFY(writeAnimationFactor("0.25"));
        QCOMPARE(DesktopSettings().animationFactor(), 0.25);

        QVERIFY(writeAnimationFactor("0"));
        {
            QList<int> widths;
            Controller controller;
            controller.show({fixture(u"image-wide.webp"_s), fixture(u"image-small.png"_s)});
            QTRY_COMPARE(status(controller), u"ready"_s);
            QTRY_COMPARE(controller.window()->size(), QSize(1600, 340));
            connect(controller.window()->quickWindow(), &QWindow::widthChanged, this, [&widths](int width) {
                widths.append(width);
            });
            QVERIFY(controller.next());
            QTRY_COMPARE(status(controller), u"ready"_s);
            QCOMPARE(controller.window()->size(), QSize(480, 320));
            QCOMPARE(widths, QList<int>{480});
        }
        QVERIFY(QFile::remove(kdeglobalsPath()));
        QCOMPARE(DesktopSettings().animationFactor(), 1.0);
    }

    void aVideoThatCannotBePlayedSaysWhy()
    {
        Controller controller;
        controller.show({fixture(u"video-broken.mp4"_s)});
        QTRY_COMPARE(controller.state()["renderer"_L1].toString(), u"fallback"_s);
        QVERIFY(!controller.state()["notice"_L1].isNull());

        controller.show({fixture(u"video-clip.webm"_s)});
        QVERIFY(controller.state()["notice"_L1].isNull());
    }

    void scrollsLongText()
    {
        Controller controller;
        controller.show({fixture(u"text-long.txt"_s)});
        QTRY_COMPARE(status(controller), u"ready"_s);

        QQuickWindow *window = controller.window()->quickWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        const QImage before = stableGrab(window);
        QTest::keyClick(window, Qt::Key_PageDown);
        QVERIFY(differingFraction(before, stableGrab(window), 0) > 0.001);

        QTest::keyClick(window, Qt::Key_Home);
        QCOMPARE(stableGrab(window), before);

        QTest::keyClick(window, Qt::Key_Down, Qt::ControlModifier);
        QVERIFY(differingFraction(before, stableGrab(window), 0) > 0.001);
        QCOMPARE(controller.currentFile(), fixture(u"text-long.txt"_s));

        QTest::keyClick(window, Qt::Key_Up, Qt::ControlModifier);
        QCOMPARE(stableGrab(window), before);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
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

    void textAtTheSizeLimitOpensWithoutStalling()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"large.cpp"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("/* block comment\n");
        for (int line = 0; file.pos() <= TextFile::maxBytes; ++line) {
            if (line == 250) {
                file.write("end comment */\n");
            }
            file.write("int value_" + QByteArray::number(line) + " = " + QByteArray::number(line) + "; // lorem ipsum dolor sit amet\n");
        }
        file.close();

        Controller controller;
        QElapsedTimer timer;
        timer.start();
        controller.show({path});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QVERIFY2(timer.elapsed() < 2000, qPrintable(u"took %1 ms"_s.arg(timer.elapsed())));

        QQuickWindow *window = controller.window()->quickWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        const QImage top = stableGrab(window);
        QTest::keyClick(window, Qt::Key_End);
        QVERIFY(differingFraction(top, stableGrab(window), 0) > 0.001);
    }

    void movingFromLongTextToMarkdownKeepsRunning()
    {
        Controller controller;
        controller.show({fixture(u"text-long.txt"_s), fixture(u"text-notes.md"_s)});
        QTRY_COMPARE(status(controller), u"ready"_s);

        for (int i = 0; i < 15; ++i) {
            QVERIFY(controller.next());
            QTest::qWait(1);
            QVERIFY(controller.previous());
            QTest::qWait(1);
        }
        QVERIFY(controller.next());
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTest::qWait(50);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
    }

    void pageDownScrollsAPdf()
    {
        Controller controller;
        controller.show({fixture(u"pdf-document.pdf"_s)});
        QTRY_COMPARE(status(controller), u"ready"_s);

        QQuickWindow *window = controller.window()->quickWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        const QImage before = stableGrab(window);
        QTest::keyClick(window, Qt::Key_PageDown);
        QVERIFY(differingFraction(before, stableGrab(window), 0) > 0.001);
        QTest::keyClick(window, Qt::Key_Down, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Home);
        QCOMPARE(stableGrab(window), before);
        QCOMPARE(controller.currentFile(), fixture(u"pdf-document.pdf"_s));
    }

    void mediaKeys_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<bool>("startsMuted");
        QTest::newRow("video") << u"video-clip.webm"_s << true;
        QTest::newRow("audio") << u"audio-tone.flac"_s << false;
    }

    void mediaKeys()
    {
        QFETCH(QString, file);
        QFETCH(bool, startsMuted);

        MediaSettings *settings = MediaSettings::instance();
        settings->setVideoMuted(true);
        settings->setAudioMuted(false);

        Controller controller;
        controller.show({fixture(file)});
        QTRY_COMPARE(status(controller), u"ready"_s);

        QQuickWindow *window = controller.window()->quickWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        QObject *player = window->contentItem()->findChild<QObject *>(u"player"_s);
        QVERIFY(player);
        QObject *output = player->property("audioOutput").value<QObject *>();
        QVERIFY(output);
        QCOMPARE(output->property("muted").toBool(), startsMuted);
        QCOMPARE(player->property("playbackState").toInt(), 2);

        QTest::keyClick(window, Qt::Key_K);
        QTRY_COMPARE(player->property("playbackState").toInt(), 1);
        QTest::keyClick(window, Qt::Key_K);
        QTRY_COMPARE(player->property("playbackState").toInt(), 2);

        QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
        QTRY_VERIFY(player->property("position").toLongLong() > 0);
        QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
        QTRY_COMPARE(player->property("position").toLongLong(), 0);

        QTest::keyClick(window, Qt::Key_M);
        QCOMPARE(output->property("muted").toBool(), !startsMuted);
        QCOMPARE(file.startsWith("video"_L1) ? settings->isVideoMuted() : settings->isAudioMuted(), !startsMuted);

        QCOMPARE(controller.currentFile(), fixture(file));
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
        settings->setVideoMuted(true);
        settings->setAudioMuted(false);
    }

    void aThumbnailReplacesTheIcon()
    {
        if (!KIO::PreviewJob::defaultPlugins().contains(u"comicbookthumbnail"_s)) {
            QSKIP("The comic book thumbnailer is not installed");
        }

        Controller controller;
        controller.show({fixture(u"comic.cbz"_s)});
        QTRY_COMPARE_WITH_TIMEOUT(status(controller), u"ready"_s, 10000);
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"fallback"_s);

        const auto *thumbnail = controller.window()->quickWindow()->contentItem()->findChild<Thumbnail *>();
        QVERIFY(thumbnail);
        QVERIFY(thumbnail->isAvailable());
        QVERIFY(thumbnail->implicitWidth() > 0);
    }
};

QTEST_MAIN(PreviewsTest)

#include "tst_previews.moc"
