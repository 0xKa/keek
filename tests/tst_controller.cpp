#include "controller.h"
#include "defaultsettings.h"
#include "fixtures.h"
#include "generalsettings.h"
#include "mainwindow.h"
#include "mediasettings.h"
#include "popupwindow.h"
#include "testenvironment.h"

#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWindow>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

class ControllerTest : public QObject
{
    Q_OBJECT

private:
    static QString fileA()
    {
        return fixture("text-plain.txt");
    }

    static QString fileB()
    {
        return fixture("text-code.cpp");
    }

    static bool showAndActivate(Controller &controller, const QString &file)
    {
        return showAndActivate(controller, QStringList{file});
    }

    static bool showAndActivate(Controller &controller, const QStringList &files)
    {
        controller.show(files);
        QQuickWindow *window = controller.window()->quickWindow();
        window->requestActivate();
        return QTest::qWaitForWindowActive(window);
    }

    static QString current(const Controller &controller)
    {
        return QFileInfo(controller.currentFile()).fileName();
    }

    QTemporaryDir m_folder;

    QString inFolder(const QString &name) const
    {
        return m_folder.filePath(name);
    }

    static QString status(const Controller &controller)
    {
        return controller.state()["status"_L1].toString();
    }

    static void click(QQuickWindow *window, const QQuickItem *item)
    {
        QTest::mouseClick(window, Qt::LeftButton, {}, item->mapToScene(QPointF(item->height() / 2, item->height() / 2)).toPoint());
    }

    static void drag(QQuickWindow *window, QPoint from)
    {
        const QPoint centre(window->width() / 2, window->height() / 2);
        const QPoint step = (centre - from) / 10;
        QTest::mousePress(window, Qt::LeftButton, {}, from);
        for (int i = 1; i <= 5; ++i) {
            QTest::mouseMove(window, from + step * i);
        }
        QTest::mouseRelease(window, Qt::LeftButton, {}, from + step * 5);
    }

    static bool closeMainWindow(Controller &controller)
    {
        controller.mainWindow()->close();
        return QTest::qWaitFor([&controller] {
            return controller.mainWindow() == nullptr;
        });
    }

private Q_SLOTS:
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"TypeError"_s));
    }

    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
        QVERIFY(m_folder.isValid());
        for (const QString &name : {u"a.txt"_s, u"b.txt"_s, u"c.txt"_s}) {
            QFile file(inFolder(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("keek\n");
        }
    }

    void startsHiddenWithNoFile()
    {
        Controller controller;
        QVERIFY(controller.isReady());

        const QJsonObject state = controller.state();
        QCOMPARE(state["visible"_L1].toBool(), false);
        QCOMPARE(state["status"_L1].toString(), u"hidden"_s);
        QVERIFY(state["file"_L1].isNull());
        QVERIFY(state["renderer"_L1].isNull());
        QVERIFY(state["lastError"_L1].isNull());
    }

    void showMakesThePopupVisible()
    {
        Controller controller;
        controller.show({fileA(), fileB()});

        const QJsonObject state = controller.state();
        QCOMPARE(state["visible"_L1].toBool(), true);
        QCOMPARE(state["file"_L1].toString(), fileA());
        QCOMPARE(state["files"_L1].toArray().size(), 2);
        QCOMPARE(state["activationToken"_L1].toBool(), false);
        QCOMPARE(state["mimeType"_L1].toString(), u"text/plain"_s);
        QCOMPARE(controller.currentFileName(), u"text-plain.txt"_s);
        QVERIFY(state["width"_L1].toInt() > 0);
        QVERIFY(state["height"_L1].toInt() > 0);
    }

    void showWithNoPathsDoesNothing()
    {
        Controller controller;
        controller.show({});
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void showRecordsTheActivationToken()
    {
        Controller controller;
        controller.show({fileA()}, u"token"_s);
        QCOMPARE(controller.state()["activationToken"_L1].toBool(), true);

        controller.show({fileA()});
        QCOMPARE(controller.state()["activationToken"_L1].toBool(), false);
    }

    void toggleHidesTheSameFile()
    {
        Controller controller;
        controller.toggle({fileA()});
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);

        controller.toggle({fileA()});
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);

        controller.toggle({fileA()});
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);

        const QFileInfo file(fileA());
        controller.toggle({file.absolutePath() + u"/./"_s + file.fileName()});
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void toggleSwitchesToAnotherFile()
    {
        Controller controller;
        controller.toggle({fileA()});
        controller.toggle({fileB()});

        const QJsonObject state = controller.state();
        QCOMPARE(state["visible"_L1].toBool(), true);
        QCOMPARE(state["file"_L1].toString(), fileB());
    }

    void closeKeys_data()
    {
        QTest::addColumn<Qt::Key>("key");
        QTest::newRow("space") << Qt::Key_Space;
        QTest::newRow("escape") << Qt::Key_Escape;
    }

    void closeKeys()
    {
        QFETCH(Qt::Key, key);

        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));

        QTest::keyClick(controller.window()->quickWindow(), key);
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void middleClickCloses_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<bool>("onTitle");
        QTest::newRow("title") << fileA() << true;
        QTest::newRow("text") << fileA() << false;
        QTest::newRow("image") << fixture("image-landscape.png") << false;
        QTest::newRow("pdf") << fixture("pdf-document.pdf") << false;
        QTest::newRow("video") << fixture("video-clip.webm") << false;
        QTest::newRow("folder") << fixture("folder") << false;
        QTest::newRow("archive") << fixture("archive-files.zip") << false;
    }

    void middleClickCloses()
    {
        QFETCH(QString, file);
        QFETCH(bool, onTitle);

        Controller controller;
        QVERIFY(showAndActivate(controller, file));
        QTRY_VERIFY(status(controller) == u"ready"_s || status(controller) == u"error"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        const QPoint point(window->width() / 2, onTitle ? 20 : window->height() / 2);

        QTest::mouseClick(window, Qt::LeftButton, {}, point);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
        QTest::mouseClick(window, Qt::MiddleButton, {}, point);
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void middleClickAfterMovingSelectsTheFileInDolphin()
    {
        Controller controller;
        QStringList selected;
        controller.setDolphinSelector([&selected](const QString &path) {
            selected.append(path);
        });
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QVERIFY(controller.next());
        QQuickWindow *window = controller.window()->quickWindow();

        QTest::mouseClick(window, Qt::MiddleButton, {}, QPoint(window->width() / 2, window->height() / 2));
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
        QCOMPARE(selected, QStringList{inFolder(u"b.txt"_s)});
    }

    void otherKeysDoNotClose()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));

        QTest::keyClick(controller.window()->quickWindow(), Qt::Key_A);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
    }

    void heldSpaceDoesNotClose()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));

        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, u" "_s, true);
        QCoreApplication::sendEvent(controller.window()->quickWindow(), &repeat);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
    }

    void oneFileBrowsesItsFolder()
    {
        Controller controller;
        controller.show({inFolder(u"b.txt"_s)});
        QCOMPARE(controller.state()["index"_L1].toInt(), 1);
        QCOMPARE(controller.state()["count"_L1].toInt(), 3);
        QCOMPARE(controller.state()["files"_L1].toArray().size(), 1);

        QVERIFY(controller.next());
        QCOMPARE(current(controller), u"c.txt"_s);
        QVERIFY(!controller.next());
        QCOMPARE(current(controller), u"c.txt"_s);

        QVERIFY(controller.previous());
        QVERIFY(controller.previous());
        QCOMPARE(current(controller), u"a.txt"_s);
        QVERIFY(!controller.previous());
        QCOMPARE(controller.state()["index"_L1].toInt(), 0);
    }

    void aHeldArrowMovesAtOnceButPreviewsLater()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QTRY_COMPARE(controller.state()["status"_L1].toString(), u"ready"_s);
        QSignalSpy previews(&controller, &Controller::previewChanged);
        QQuickWindow *window = controller.window()->quickWindow();

        QKeyEvent first(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
        QCoreApplication::sendEvent(window, &first);
        QCOMPARE(current(controller), u"b.txt"_s);
        QCOMPARE(controller.previewUrl(), QUrl::fromLocalFile(inFolder(u"b.txt"_s)));
        QCOMPARE(previews.count(), 1);

        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier, QString(), true);
        QCoreApplication::sendEvent(window, &repeat);
        QCOMPARE(current(controller), u"c.txt"_s);
        QCOMPARE(controller.previewUrl(), QUrl::fromLocalFile(inFolder(u"b.txt"_s)));
        QCOMPARE(controller.state()["status"_L1].toString(), u"loading"_s);
        QCOMPARE(previews.count(), 1);

        QTRY_COMPARE(controller.previewUrl(), QUrl::fromLocalFile(inFolder(u"c.txt"_s)));
        QCOMPARE(previews.count(), 2);
    }

    void releasingAHeldArrowPreviewsAtOnce()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QQuickWindow *window = controller.window()->quickWindow();

        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier, QString(), true);
        QCoreApplication::sendEvent(window, &repeat);
        QCOMPARE(controller.previewUrl(), QUrl::fromLocalFile(inFolder(u"a.txt"_s)));

        QKeyEvent release(QEvent::KeyRelease, Qt::Key_Down, Qt::NoModifier);
        QCoreApplication::sendEvent(window, &release);
        QCOMPARE(controller.previewUrl(), QUrl::fromLocalFile(inFolder(u"b.txt"_s)));
    }

    void severalFilesBrowseOnlyThemInTheGivenOrder()
    {
        Controller controller;
        controller.show({inFolder(u"c.txt"_s), inFolder(u"a.txt"_s)});
        QCOMPARE(controller.state()["count"_L1].toInt(), 2);
        QCOMPARE(current(controller), u"c.txt"_s);

        QVERIFY(controller.next());
        QCOMPARE(current(controller), u"a.txt"_s);
        QVERIFY(!controller.next());
    }

    void movingNeedsAVisiblePopup()
    {
        Controller controller;
        QVERIFY(!controller.next());

        controller.show({inFolder(u"a.txt"_s)});
        controller.hide();
        QVERIFY(!controller.next());
        QCOMPARE(current(controller), u"a.txt"_s);
    }

    void hidingBeforeThePopupAppearsStopsThePreview()
    {
        Controller controller;
        controller.show({fixture("video-clip.webm")});
        QVERIFY(controller.isShowing());
        QVERIFY(!controller.window()->quickWindow()->isVisible());

        controller.hide();
        QVERIFY(!controller.isShowing());
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
        QTest::qWait(300);
        QVERIFY(!controller.window()->quickWindow()->isVisible());
    }

    void movingPicksTheRendererForTheNewFile()
    {
        Controller controller;
        controller.show({fixture("text-plain.txt"), fixture("image-small.png")});
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
        QVERIFY(controller.next());
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"image"_s);
        QCOMPARE(controller.state()["mimeType"_L1].toString(), u"image/png"_s);
    }

    void arrowKeysMove_data()
    {
        QTest::addColumn<Qt::Key>("key");
        QTest::addColumn<Qt::KeyboardModifiers>("modifiers");
        QTest::addColumn<QString>("expected");
        QTest::newRow("down") << Qt::Key_Down << Qt::KeyboardModifiers() << u"c.txt"_s;
        QTest::newRow("right") << Qt::Key_Right << Qt::KeyboardModifiers() << u"c.txt"_s;
        QTest::newRow("up") << Qt::Key_Up << Qt::KeyboardModifiers() << u"a.txt"_s;
        QTest::newRow("left") << Qt::Key_Left << Qt::KeyboardModifiers() << u"a.txt"_s;
        QTest::newRow("ctrl+down") << Qt::Key_Down << Qt::KeyboardModifiers(Qt::ControlModifier) << u"b.txt"_s;
        QTest::newRow("shift+right") << Qt::Key_Right << Qt::KeyboardModifiers(Qt::ShiftModifier) << u"b.txt"_s;
    }

    void arrowKeysMove()
    {
        QFETCH(Qt::Key, key);
        QFETCH(Qt::KeyboardModifiers, modifiers);
        QFETCH(QString, expected);

        Controller controller;
        QVERIFY(showAndActivate(controller, inFolder(u"b.txt"_s)));
        QTest::keyClick(controller.window()->quickWindow(), key, modifiers);
        QCOMPARE(current(controller), expected);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
    }

    void heldArrowKeepsMoving()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));

        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier, QString(), true);
        QCoreApplication::sendEvent(controller.window()->quickWindow(), &repeat);
        QCOMPARE(current(controller), u"b.txt"_s);
    }

    void enterOpensTheCurrentFileAndCloses_data()
    {
        QTest::addColumn<Qt::Key>("key");
        QTest::newRow("return") << Qt::Key_Return;
        QTest::newRow("enter") << Qt::Key_Enter;
    }

    void enterOpensTheCurrentFileAndCloses()
    {
        QFETCH(Qt::Key, key);

        Controller controller;
        QStringList opened;
        controller.setFileOpener([&opened](const QString &file, const QString &) {
            opened.append(file);
        });
        QStringList selected;
        controller.setDolphinSelector([&selected](const QString &file) {
            selected.append(file);
        });
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QVERIFY(controller.next());

        QTest::keyClick(controller.window()->quickWindow(), key);
        QTRY_COMPARE(opened, QStringList{inFolder(u"b.txt"_s)});
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
        QVERIFY(selected.isEmpty());
    }

    void closingAfterMovingSelectsTheFileInDolphin_data()
    {
        QTest::addColumn<Qt::Key>("key");
        QTest::newRow("space") << Qt::Key_Space;
        QTest::newRow("escape") << Qt::Key_Escape;
    }

    void closingAfterMovingSelectsTheFileInDolphin()
    {
        QFETCH(Qt::Key, key);

        Controller controller;
        QStringList selected;
        controller.setDolphinSelector([&selected](const QString &file) {
            selected.append(file);
        });
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QVERIFY(controller.next());

        QTest::keyClick(controller.window()->quickWindow(), key);
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
        QCOMPARE(selected, QStringList{inFolder(u"b.txt"_s)});
    }

    void closingWithoutSelectingInDolphin()
    {
        QStringList selected;
        const auto selector = [&selected](const QString &file) {
            selected.append(file);
        };

        {
            Controller controller;
            controller.setDolphinSelector(selector);
            controller.show({inFolder(u"a.txt"_s)});
            controller.hide();
        }
        {
            Controller controller;
            controller.setDolphinSelector(selector);
            controller.show({inFolder(u"a.txt"_s)});
            QVERIFY(controller.next());
            QVERIFY(controller.previous());
            controller.hide();
        }
        {
            Controller controller;
            controller.setDolphinSelector(selector);
            controller.show({inFolder(u"a.txt"_s), inFolder(u"b.txt"_s)});
            QVERIFY(controller.next());
            controller.hide();
        }
        {
            GeneralSettings::instance()->setSelectInDolphin(false);
            Controller controller;
            controller.setDolphinSelector(selector);
            controller.show({inFolder(u"a.txt"_s)});
            QVERIFY(controller.next());
            controller.hide();
        }
        QVERIFY(selected.isEmpty());
    }

    void losingFocusCloses()
    {
        Controller controller;
        QStringList selected;
        controller.setDolphinSelector([&selected](const QString &file) {
            selected.append(file);
        });
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QVERIFY(controller.next());

        QWindow other;
        other.show();
        other.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&other));
        QTRY_COMPARE(controller.state()["visible"_L1].toBool(), false);
        QVERIFY(selected.isEmpty());
    }

    void aPinnedPopupStaysOpenWhenItLosesFocus()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));
        controller.setPinned(true);
        QCOMPARE(controller.state()["pinned"_L1].toBool(), true);

        QWindow other;
        other.show();
        other.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&other));
        QTest::qWait(50);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
    }

    void aPinnedPopupFollowsWithoutTakingFocus()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        controller.setPinned(true);
        QWindow other;
        other.show();
        other.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&other));

        controller.toggle({inFolder(u"c.txt"_s)});
        QCOMPARE(current(controller), u"c.txt"_s);
        QCOMPARE(controller.state()["count"_L1].toInt(), 3);
        QTest::qWait(50);
        QVERIFY(other.isActive());
        QCOMPARE(controller.state()["active"_L1].toBool(), false);
        QCOMPARE(controller.state()["pinned"_L1].toBool(), true);

        controller.toggle({inFolder(u"c.txt"_s)});
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void anUnpinnedPopupTakesFocusWhenShownAgain()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));
        controller.setPinned(true);
        QWindow other;
        other.show();
        other.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&other));
        controller.setPinned(false);

        controller.show({fileB()});
        QTRY_VERIFY(controller.window()->isActive());
        QVERIFY(!other.isActive());
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
    }

    void aLateFocusLossDoesNotCloseThePopupShownAgain()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));
        controller.setPinned(true);
        QWindow other;
        other.show();
        other.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&other));
        controller.setPinned(false);

        Q_EMIT controller.window()->focusLost();
        controller.show({fileB()});
        QTest::qWait(50);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
    }

    void aScreenTooSmallKeepsTheMinimumWithoutCountingAsResized()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));
        QTRY_COMPARE(status(controller), u"ready"_s);
        auto *view = qobject_cast<QQuickView *>(controller.window()->quickWindow());

        view->rootObject()->setProperty("availableSize", QSizeF(400, 300));
        QTRY_COMPARE(view->size(), QSize(480, 320));
        QTest::qWait(50);
        QCOMPARE(controller.state()["resized"_L1].toBool(), false);
    }

    void controlsKeepClearOfTheResizeCorners_data()
    {
        QTest::addColumn<QString>("file");
        QTest::newRow("text") << fixture("text-plain.txt");
        QTest::newRow("audio") << fixture("audio-tone.flac");
        QTest::newRow("video") << fixture("video-clip.webm");
    }

    void controlsKeepClearOfTheResizeCorners()
    {
        QFETCH(QString, file);

        Controller controller;
        controller.show({file});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        const int edge = 6;
        const int corner = 16;
        const int width = window->width();
        const int height = window->height();
        const QList<QRect> edges = {
            QRect(0, 0, edge, height),
            QRect(width - edge, 0, edge, height),
            QRect(0, height - edge, width, edge),
        };
        const QList<QRect> corners = {
            QRect(0, 0, corner, corner),
            QRect(width - corner, 0, corner, corner),
            QRect(0, height - corner, corner, corner),
            QRect(width - corner, height - corner, corner, corner),
        };
        const QStringList titleButtons = {u"pin"_s, u"close"_s};
        int buttons = 0;
        const QList<QQuickItem *> items = window->contentItem()->findChildren<QQuickItem *>();
        for (const QQuickItem *item : items) {
            if (!item->inherits("QQuickAbstractButton") || !item->isVisible()) {
                continue;
            }
            ++buttons;
            const QRect area = item->mapRectToScene(QRectF(0, 0, item->width(), item->height())).toAlignedRect();
            for (const QRect &rect : edges) {
                QVERIFY2(!area.intersects(rect), qPrintable(u"%1 covers a resize edge"_s.arg(item->objectName())));
            }
            if (titleButtons.contains(item->objectName())) {
                continue;
            }
            for (const QRect &rect : corners) {
                QVERIFY2(!area.intersects(rect), qPrintable(u"%1 covers a resize corner"_s.arg(item->objectName())));
            }
        }
        QVERIFY(buttons >= 2);
    }

    void aSizeSetOutsideKeekStaysUntilThePopupCloses()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(controller.state()["resized"_L1].toBool(), false);
        QQuickWindow *window = controller.window()->quickWindow();
        const QSize fitted = window->size();
        const QSize chosen = fitted + QSize(123, 77);

        window->resize(chosen);
        QTRY_COMPARE(controller.state()["resized"_L1].toBool(), true);
        controller.show({fixture("image-small.png")});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTest::qWait(50);
        QCOMPARE(window->size(), chosen);

        controller.hide();
        controller.show({fileA()});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(controller.state()["resized"_L1].toBool(), false);
        QTRY_COMPARE(window->size(), fitted);
    }

    void pinningNeedsAVisiblePopupAndEndsWhenItCloses()
    {
        Controller controller;
        controller.setPinned(true);
        QVERIFY(!controller.isPinned());

        controller.show({fileA()});
        controller.setPinned(true);
        QVERIFY(controller.isPinned());
        controller.hide();
        QVERIFY(!controller.isPinned());

        controller.show({fileA()});
        QVERIFY(!controller.isPinned());
    }

    void pinKeyAndButtons()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));
        QQuickWindow *window = controller.window()->quickWindow();
        QTRY_COMPARE(status(controller), u"ready"_s);

        QTest::keyClick(window, Qt::Key_P);
        QVERIFY(controller.isPinned());
        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_P, Qt::NoModifier, u"p"_s, true);
        QCoreApplication::sendEvent(window, &repeat);
        QVERIFY(controller.isPinned());
        QTest::keyClick(window, Qt::Key_P);
        QVERIFY(!controller.isPinned());

        auto *pin = window->contentItem()->findChild<QQuickItem *>(u"pin"_s);
        QVERIFY(pin);
        click(window, pin);
        QVERIFY(controller.isPinned());
        QVERIFY(pin->property("checked").toBool());
        click(window, pin);
        QVERIFY(!controller.isPinned());
        QVERIFY(!pin->property("checked").toBool());
        QTest::keyClick(window, Qt::Key_P);
        QVERIFY(pin->property("checked").toBool());
        QTest::keyClick(window, Qt::Key_P);

        const QString before = controller.currentFile();
        QTest::keyClick(window, Qt::Key_Down);
        QVERIFY(controller.currentFile() != before);

        auto *close = window->contentItem()->findChild<QQuickItem *>(u"close"_s);
        QVERIFY(close);
        click(window, close);
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void theTitleMovesAndTheEdgesResize()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));
        QTRY_COMPARE(status(controller), u"ready"_s);
        auto *view = qobject_cast<QQuickView *>(controller.window()->quickWindow());
        QQuickItem *root = view->rootObject();
        QSignalSpy moves(root, SIGNAL(moveRequested()));
        QSignalSpy resizes(root, SIGNAL(resizeRequested(int)));
        const int width = view->width();
        const int height = view->height();

        drag(view, QPoint(width / 2, 20));
        QCOMPARE(moves.count(), 1);
        QCOMPARE(resizes.count(), 0);

        const QList<std::pair<QPoint, Qt::Edges>> edges = {
            {QPoint(width - 2, height - 2), Qt::BottomEdge | Qt::RightEdge},
            {QPoint(2, height / 2), Qt::LeftEdge},
            {QPoint(width / 2, 2), Qt::TopEdge},
            {QPoint(width - 2, 2), Qt::TopEdge | Qt::RightEdge},
            {QPoint(width - 3, 12), Qt::TopEdge | Qt::RightEdge},
            {QPoint(8, height - 8), Qt::BottomEdge | Qt::LeftEdge},
        };
        for (const auto &[point, expected] : edges) {
            resizes.clear();
            drag(view, point);
            QCOMPARE(resizes.count(), 1);
            QCOMPARE(Qt::Edges(resizes.constFirst().constFirst().toInt()), expected);
        }
        QCOMPARE(moves.count(), 1);
        QVERIFY(!controller.window()->isSizedByUser());
        QCOMPARE(view->minimumSize(), QSize(480, 320));
    }

    void openingNeedsAVisiblePopup()
    {
        Controller controller;
        bool opened = false;
        controller.setFileOpener([&opened](const QString &, const QString &) {
            opened = true;
        });
        controller.openCurrentFile();
        QTest::qWait(10);
        QVERIFY(!opened);
    }

    void useFallbackSwitchesTheRenderer()
    {
        Controller controller;
        controller.show({fileA()});
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);

        controller.useFallback();
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"fallback"_s);
        QCOMPARE(controller.rendererComponent(), u"FallbackView"_s);

        QVERIFY(controller.next());
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
    }

    void screenshotSavesWhatThePopupDraws()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(u"popup.png"_s);

        Controller controller;
        controller.show({fileA()});
        QVERIFY(controller.screenshot(file));

        const QImage image(file);
        QVERIFY(!image.isNull());
        const QJsonObject state = controller.state();
        QCOMPARE(image.width(), state["width"_L1].toInt());
        QCOMPARE(image.height(), state["height"_L1].toInt());

        bool hasContent = false;
        const QRgb background = image.pixel(0, 0);
        for (int y = 0; y < image.height() && !hasContent; ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (image.pixel(x, y) != background) {
                    hasContent = true;
                    break;
                }
            }
        }
        QVERIFY2(hasContent, "the screenshot is a single flat colour");
    }

    void screenshotFailsWhenHidden()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(u"popup.png"_s);

        Controller controller;
        QString error;
        QVERIFY(!controller.screenshot(file, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFile::exists(file));
        QCOMPARE(controller.state()["lastError"_L1].toString(), error);

        controller.show({fileA()});
        QVERIFY(controller.state()["lastError"_L1].isNull());
    }

    void cleanup()
    {
        restoreDefaultSettings();
    }

    void openWindowShowsTheMainWindow()
    {
        Controller controller;
        QVERIFY(controller.mainWindow() == nullptr);
        QCOMPARE(controller.state()["window"_L1].toBool(), false);

        QVERIFY(controller.openWindow());
        QVERIFY(controller.mainWindow());
        QVERIFY(QTest::qWaitForWindowExposed(controller.mainWindow()->quickWindow()));
        QCOMPARE(controller.state()["window"_L1].toBool(), true);
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);

        MainWindow *window = controller.mainWindow();
        QVERIFY(controller.openWindow());
        QCOMPARE(controller.mainWindow(), window);

        QVERIFY(closeMainWindow(controller));
        QCOMPARE(controller.state()["window"_L1].toBool(), false);
    }

    void windowScreenshotSavesWhatTheWindowDraws()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(u"window.png"_s);

        Controller controller;
        QString error;
        QVERIFY(!controller.screenshotWindow(file, &error));
        QVERIFY(!error.isEmpty());

        QVERIFY(controller.openWindow());
        QVERIFY(QTest::qWaitForWindowExposed(controller.mainWindow()->quickWindow()));
        QVERIFY(controller.screenshotWindow(file));
        const QImage image(file);
        QCOMPARE(image.size(), controller.mainWindow()->size());
    }

    void keysTabShowsTheKeys()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *tab = window->contentItem()->findChild<QQuickItem *>(u"keysTab"_s);
        auto *keys = window->contentItem()->findChild<QQuickItem *>(u"keysPage"_s);
        auto *stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        QVERIFY(tab && keys && stop);
        QVERIFY(!keys->isVisible());
        QVERIFY(stop->isVisible());

        click(window, tab);
        QTRY_VERIFY(keys->isVisible());
        QVERIFY(!stop->isVisible());
    }

    void settingsTabFollowsTheSettings()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        QVERIFY(stop);
        QVERIFY(!stop->property("checked").toBool());

        GeneralSettings::instance()->setWhenClosed(GeneralSettings::WhenClosed::Stop);
        QVERIFY(stop->property("checked").toBool());

        auto *count = window->contentItem()->findChild<QQuickItem *>(u"stopAfter"_s);
        auto *unit = window->contentItem()->findChild<QQuickItem *>(u"stopAfterUnit"_s);
        QVERIFY(count && unit);
        QCOMPARE(count->property("value").toInt(), 10);
        QCOMPARE(count->property("from").toInt(), 0);
        QCOMPARE(unit->property("currentIndex").toInt(), 1);

        GeneralSettings::instance()->setStopAfter(30);
        GeneralSettings::instance()->setStopAfterUnit(GeneralSettings::Unit::Seconds);
        QCOMPARE(count->property("value").toInt(), 30);
        QCOMPARE(unit->property("currentIndex").toInt(), 0);

        auto *muteVideo = window->contentItem()->findChild<QQuickItem *>(u"muteVideo"_s);
        QVERIFY(muteVideo);
        QVERIFY(muteVideo->property("checked").toBool());
        MediaSettings::instance()->setVideoMuted(false);
        QVERIFY(!muteVideo->property("checked").toBool());
    }

    void settingsAreSavedOnlyByApply()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        auto *count = window->contentItem()->findChild<QQuickItem *>(u"stopAfter"_s);
        auto *muteAudio = window->contentItem()->findChild<QQuickItem *>(u"muteAudio"_s);
        auto *apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        QVERIFY(stop && count && muteAudio && apply);
        QVERIFY(!apply->isEnabled());

        click(window, stop);
        click(window, muteAudio);
        QVERIFY(stop->property("checked").toBool());
        QVERIFY(muteAudio->property("checked").toBool());
        QVERIFY(apply->isEnabled());
        QCOMPARE(GeneralSettings::instance()->whenClosed(), GeneralSettings::WhenClosed::KeepReady);
        QVERIFY(!MediaSettings::instance()->isAudioMuted());

        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        QVERIFY(QMetaObject::invokeMethod(count, "forceActiveFocus"));
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_5);
        QCOMPARE(count->property("value").toInt(), 5);
        QCOMPARE(GeneralSettings::instance()->stopAfter(), 10);

        click(window, apply);
        QCOMPARE(GeneralSettings::instance()->whenClosed(), GeneralSettings::WhenClosed::Stop);
        QCOMPARE(GeneralSettings::instance()->stopAfter(), 5);
        QCOMPARE(GeneralSettings::instance()->stopAfterUnit(), GeneralSettings::Unit::Minutes);
        QVERIFY(MediaSettings::instance()->isAudioMuted());
        QVERIFY(MediaSettings::instance()->isVideoMuted());
        QVERIFY(stop->property("checked").toBool());
        QVERIFY(!apply->isEnabled());
    }

    void theDolphinCheckboxIsAppliedLikeTheOthers()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *select = window->contentItem()->findChild<QQuickItem *>(u"selectInDolphin"_s);
        auto *apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        auto *defaults = window->contentItem()->findChild<QQuickItem *>(u"defaults"_s);
        QVERIFY(select && apply && defaults);
        QVERIFY(select->property("checked").toBool());

        click(window, select);
        QVERIFY(!select->property("checked").toBool());
        QVERIFY(GeneralSettings::instance()->selectsInDolphin());
        QVERIFY(defaults->isEnabled());

        click(window, apply);
        QVERIFY(!GeneralSettings::instance()->selectsInDolphin());

        GeneralSettings::instance()->setSelectInDolphin(true);
        QVERIFY(select->property("checked").toBool());
    }

    void closingTheWindowDropsUnappliedSettings()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        QVERIFY(stop);
        click(window, stop);
        QVERIFY(stop->property("checked").toBool());
        QVERIFY(closeMainWindow(controller));
        QCOMPARE(GeneralSettings::instance()->whenClosed(), GeneralSettings::WhenClosed::KeepReady);

        QVERIFY(controller.openWindow());
        window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        QVERIFY(stop);
        QVERIFY(!stop->property("checked").toBool());
    }

    void aChangeMadeElsewhereKeepsOtherUnappliedSettings()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        auto *muteAudio = window->contentItem()->findChild<QQuickItem *>(u"muteAudio"_s);
        auto *muteVideo = window->contentItem()->findChild<QQuickItem *>(u"muteVideo"_s);
        auto *apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        QVERIFY(stop && muteAudio && muteVideo && apply);

        click(window, stop);
        click(window, muteAudio);
        MediaSettings::instance()->setVideoMuted(false);
        QVERIFY(!muteVideo->property("checked").toBool());
        QVERIFY(stop->property("checked").toBool());
        QVERIFY(muteAudio->property("checked").toBool());
        QVERIFY(apply->isEnabled());
    }

    void defaultsButtonStagesDefaultsUntilApply()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        auto *defaults = window->contentItem()->findChild<QQuickItem *>(u"defaults"_s);
        auto *apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        QVERIFY(stop && defaults && apply);
        QVERIFY(!defaults->isEnabled());
        QVERIFY(!apply->isEnabled());

        click(window, stop);
        QVERIFY(defaults->isEnabled());
        QVERIFY(apply->isEnabled());

        click(window, defaults);
        QVERIFY(!stop->property("checked").toBool());
        QVERIFY(!defaults->isEnabled());
        QVERIFY(!apply->isEnabled());

        QVERIFY(closeMainWindow(controller));

        GeneralSettings::instance()->setWhenClosed(GeneralSettings::WhenClosed::Stop);
        GeneralSettings::instance()->setStopAfter(5);
        GeneralSettings::instance()->setStopAfterUnit(GeneralSettings::Unit::Seconds);
        MediaSettings::instance()->setAudioMuted(true);
        MediaSettings::instance()->setVideoMuted(false);

        QVERIFY(controller.openWindow());
        window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        auto *count = window->contentItem()->findChild<QQuickItem *>(u"stopAfter"_s);
        auto *unit = window->contentItem()->findChild<QQuickItem *>(u"stopAfterUnit"_s);
        auto *muteAudio = window->contentItem()->findChild<QQuickItem *>(u"muteAudio"_s);
        auto *muteVideo = window->contentItem()->findChild<QQuickItem *>(u"muteVideo"_s);
        defaults = window->contentItem()->findChild<QQuickItem *>(u"defaults"_s);
        apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        QVERIFY(stop && count && unit && muteAudio && muteVideo && defaults && apply);
        QVERIFY(defaults->isEnabled());
        QVERIFY(!apply->isEnabled());

        click(window, defaults);
        QVERIFY(!stop->property("checked").toBool());
        QCOMPARE(count->property("value").toInt(), GeneralSettings::defaultStopAfter);
        QCOMPARE(unit->property("currentIndex").toInt(), 1);
        QVERIFY(!muteAudio->property("checked").toBool());
        QVERIFY(muteVideo->property("checked").toBool());
        QVERIFY(!defaults->isEnabled());
        QVERIFY(apply->isEnabled());
        QCOMPARE(GeneralSettings::instance()->whenClosed(), GeneralSettings::WhenClosed::Stop);

        QVERIFY(closeMainWindow(controller));
        QCOMPARE(GeneralSettings::instance()->whenClosed(), GeneralSettings::WhenClosed::Stop);

        QVERIFY(controller.openWindow());
        window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        defaults = window->contentItem()->findChild<QQuickItem *>(u"defaults"_s);
        apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        QVERIFY(defaults && apply);
        click(window, defaults);
        click(window, apply);

        QCOMPARE(GeneralSettings::instance()->whenClosed(), GeneralSettings::defaultWhenClosed);
        QCOMPARE(GeneralSettings::instance()->stopAfter(), GeneralSettings::defaultStopAfter);
        QCOMPARE(GeneralSettings::instance()->stopAfterUnit(), GeneralSettings::defaultStopAfterUnit);
        QCOMPARE(MediaSettings::instance()->isAudioMuted(), MediaSettings::defaultAudioMuted);
        QCOMPARE(MediaSettings::instance()->isVideoMuted(), MediaSettings::defaultVideoMuted);
        QVERIFY(!defaults->isEnabled());
        QVERIFY(!apply->isEnabled());
    }

    void thePopupReopensAfterItsMemoryIsReleased()
    {
        Controller controller;
        controller.setIdleInterval(10ms);
        controller.show({fileA()});
        QTRY_COMPARE(status(controller), u"ready"_s);
        controller.hide();
        QTest::qWait(100);

        controller.show({fileB()});
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
    }

    void stopIsRequestedOnlyWhenEverythingIsClosed()
    {
        GeneralSettings::instance()->setWhenClosed(GeneralSettings::WhenClosed::Stop);
        Controller controller;
        QSignalSpy stopRequested(&controller, &Controller::stopRequested);
        QVERIFY(controller.openWindow());
        controller.show({fileA()});
        controller.setIdleInterval(10ms);

        controller.hide();
        QTest::qWait(100);
        QCOMPARE(stopRequested.count(), 0);

        QVERIFY(closeMainWindow(controller));
        QTRY_COMPARE(stopRequested.count(), 1);
    }

    void stopWithNoDelayWaitsForStartupThenStopsOnClose()
    {
        GeneralSettings::instance()->setWhenClosed(GeneralSettings::WhenClosed::Stop);
        GeneralSettings::instance()->setStopAfter(0);
        Controller controller;
        QSignalSpy stopRequested(&controller, &Controller::stopRequested);
        QTest::qWait(200);
        QCOMPARE(stopRequested.count(), 0);

        controller.show({fileA()});
        QTRY_COMPARE(status(controller), u"ready"_s);
        controller.hide();
        QTRY_COMPARE_WITH_TIMEOUT(stopRequested.count(), 1, 1000);
    }
};

QTEST_MAIN(ControllerTest)

#include "tst_controller.moc"
