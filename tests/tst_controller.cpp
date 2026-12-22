#include "controller.h"
#include "defaultsettings.h"
#include "fixtures.h"
#include "generalsettings.h"
#include "mainwindow.h"
#include "mediasettings.h"
#include "popupwindow.h"
#include "testenvironment.h"
#include "textsettings.h"
#include "titlebarsettings.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QClipboard>
#include <QDBusConnection>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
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
    QByteArray m_shortcutScript = qgetenv("KEEK_SHORTCUT_SCRIPT");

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

    static bool clickOnceSettled(QQuickWindow *window, const QQuickItem *item)
    {
        QPointF before;
        do {
            before = item->mapToScene(QPointF());
            QSignalSpy frame(window, &QQuickWindow::frameSwapped);
            window->update();
            if (!frame.wait()) {
                return false;
            }
        } while (item->mapToScene(QPointF()) != before);
        click(window, item);
        return true;
    }

    static QQuickItem *findItem(QQuickItem *parent, const QString &name)
    {
        const QList<QQuickItem *> children = parent->childItems();
        for (QQuickItem *child : children) {
            if (child->objectName() == name) {
                return child;
            }
            if (QQuickItem *found = findItem(child, name)) {
                return found;
            }
        }
        return nullptr;
    }

    static bool openPage(QQuickWindow *window, const QString &name)
    {
        const QQuickItem *entry = nullptr;
        const auto findEntry = [&entry, window, &name] {
            entry = findItem(window->contentItem(), name + u"Entry"_s);
            return entry != nullptr;
        };
        if (!QTest::qWaitFor(findEntry)) {
            return false;
        }
        click(window, entry);
        const QQuickItem *page = findItem(window->contentItem(), name);
        return QTest::qWaitFor([page] {
            return page && page->isVisible();
        });
    }

    static QString dolphinShortcuts()
    {
        return qEnvironmentVariable("XDG_DATA_HOME") + u"/kxmlgui5/dolphin/dolphinui.rc"_s;
    }

    static QString noticeTitle(QQuickWindow *window)
    {
        const QQuickItem *notice = findItem(window->contentItem(), u"spaceNotice"_s);
        const QQuickItem *title = notice && notice->isVisible() ? findItem(window->contentItem(), u"noticeTitle"_s) : nullptr;
        return title ? title->property("text").toString() : QString();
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

    static void type(QQuickWindow *window, const QString &text)
    {
        for (const QChar character : text) {
            QTest::keyClick(window, character.toLatin1());
        }
    }

    static QString typedPassword(const Controller &controller)
    {
        const QQuickItem *field = findItem(controller.window()->quickWindow()->contentItem(), u"passwordField"_s);
        return field ? field->property("text").toString() : u"no field"_s;
    }

    static QJsonObject animation(const Controller &controller)
    {
        return controller.state()["animation"_L1].toObject();
    }

    static bool isPlaying(const Controller &controller)
    {
        return animation(controller)["playing"_L1].toBool();
    }

    static int frame(const Controller &controller)
    {
        return animation(controller)["frame"_L1].toInt(-1);
    }

    static bool advances(const Controller &controller)
    {
        const int before = frame(controller);
        return QTest::qWaitFor([&controller, before] {
            return frame(controller) != before;
        });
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
        QTest::failOnWarning(QRegularExpression(u"Error:|Binding loop"_s));
        qputenv("KEEK_SHORTCUT_SCRIPT", QByteArray());
        qputenv("KEEK_AUTOPLAY", "0");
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
        QTest::newRow("pdf") << fixture("pdf-document.pdf") << false;
        QTest::newRow("video") << fixture("video-clip.webm") << false;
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

    void copyKeysCopyThePathOrTheName()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, fileA()));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        QClipboard *clipboard = QGuiApplication::clipboard();
        clipboard->clear();

        auto *notice = window->contentItem()->findChild<QQuickItem *>(u"copyNotice"_s);
        QVERIFY(notice != nullptr);
        QVERIFY(!notice->isVisible());

        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(clipboard->text(), fileA());
        QTRY_VERIFY(notice->isVisible());
        QCOMPARE(notice->property("message").toString(), u"Path copied"_s);
        QCOMPARE(notice->property("detail").toString(), controller.currentFileDisplayPath());

        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(clipboard->text(), u"text-plain.txt"_s);
        QCOMPARE(notice->property("message").toString(), u"Name copied"_s);
        QCOMPARE(notice->property("detail").toString(), u"text-plain.txt"_s);
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);
        QTRY_VERIFY_WITH_TIMEOUT(!notice->isVisible(), 5000);
    }

    void theDisplayPathShortensTheHomeFolder()
    {
        Controller controller;
        controller.show({QDir::homePath() + u"/Documents/report.pdf"_s, u"/tmp/report.pdf"_s});
        QCOMPARE(controller.currentFileDisplayPath(), u"~/Documents/report.pdf"_s);
        QVERIFY(controller.next());
        QCOMPARE(controller.currentFileDisplayPath(), u"/tmp/report.pdf"_s);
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

    void pinKeyAndButtons()
    {
        Controller controller;
        controller.setPinned(true);
        QVERIFY(!controller.isPinned());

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
        controller.setPinned(true);
        click(window, close);
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
        QVERIFY(!controller.isPinned());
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

    void animatedImagesPlayAndKPausesThem_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("gif") << u"image-animated.gif"_s;
        QTest::newRow("webp") << u"image-animated.webp"_s;
    }

    void animatedImagesPlayAndKPausesThem()
    {
        QFETCH(QString, name);
        qputenv("KEEK_AUTOPLAY", "1");
        Controller controller;
        QVERIFY(showAndActivate(controller, fixture(name)));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        QTRY_VERIFY(isPlaying(controller));
        QVERIFY(advances(controller));

        QTest::keyClick(window, Qt::Key_K);
        QVERIFY(!isPlaying(controller));
        const int paused = frame(controller);
        const QImage drawn = window->grabWindow();
        QTest::qWait(300);
        QCOMPARE(frame(controller), paused);
        QCOMPARE(window->grabWindow(), drawn);

        QTest::keyClick(window, Qt::Key_K);
        QVERIFY(isPlaying(controller));
        QVERIFY(advances(controller));
        QTRY_VERIFY(window->grabWindow() != drawn);

        controller.hide();
        QVERIFY(controller.state()["animation"_L1].isNull());
    }

    void animatedImagesZoomWhilePlaying()
    {
        qputenv("KEEK_AUTOPLAY", "1");
        Controller controller;
        QVERIFY(showAndActivate(controller, fixture("image-animated.gif")));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(controller.state()["zoom"_L1].toInt(), 100);
        QVERIFY(controller.zoomTo(200));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(controller.state()["zoom"_L1].toInt(), 200);
        const QQuickItem *picture = findItem(controller.window()->quickWindow()->contentItem(), u"animatedImage"_s);
        QVERIFY(picture);
        QCOMPARE(picture->size(), QSizeF(960, 640));
        QVERIFY(advances(controller));
    }

    void anAnimationThatPlaysOnceStopsAndKReplaysIt()
    {
        qputenv("KEEK_AUTOPLAY", "1");
        Controller controller;
        QVERIFY(showAndActivate(controller, fixture("image-animated-once.gif")));
        QTRY_VERIFY(isPlaying(controller));
        QTRY_VERIFY(!isPlaying(controller));
        QCOMPARE(frame(controller), 9);
        QTest::keyClick(controller.window()->quickWindow(), Qt::Key_K);
        QVERIFY(isPlaying(controller));
        QTRY_VERIFY(frame(controller) < 9);
        QTRY_VERIFY(!isPlaying(controller));
        QCOMPARE(frame(controller), 9);
    }

    void animatedImagesWaitWhenAnimationsAreOff()
    {
        qputenv("KEEK_AUTOPLAY", "1");
        const KSharedConfig::Ptr globals = KSharedConfig::openConfig(u"kdeglobals"_s, KConfig::NoGlobals);
        KConfigGroup group = globals->group(u"KDE"_s);
        const auto restore = qScopeGuard([&group] {
            group.deleteEntry("AnimationDurationFactor");
            group.sync();
        });
        group.writeEntry("AnimationDurationFactor", 0.0);
        QVERIFY(group.sync());

        Controller controller;
        QVERIFY(showAndActivate(controller, fixture("image-animated.gif")));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QVERIFY(!isPlaying(controller));
        QCOMPARE(frame(controller), 0);
        QTest::keyClick(controller.window()->quickWindow(), Qt::Key_K);
        QVERIFY(isPlaying(controller));
        QVERIFY(advances(controller));
    }

    void stillImagesReportNoAnimation()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, {fixture("image-animated.gif"), fixture("image-still.gif")}));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QVERIFY(!isPlaying(controller));
        QCOMPARE(frame(controller), 0);
        QVERIFY(controller.next());
        QTRY_COMPARE(status(controller), u"ready"_s);
        QVERIFY(controller.state()["animation"_L1].isNull());
        QTest::keyClick(controller.window()->quickWindow(), Qt::Key_K);
        QCOMPARE(status(controller), u"ready"_s);
    }

    void aLockedPdfAsksForItsPassword()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, {fixture("pdf-password.pdf"), fileA()}));
        QTRY_COMPARE(status(controller), u"error"_s);
        QCOMPARE(controller.state()["locked"_L1].toBool(), true);
        QQuickWindow *window = controller.window()->quickWindow();
        const QSize asking = window->size();

        type(window, u"not it"_s);
        QCOMPARE(typedPassword(controller), u"not it"_s);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(status(controller), u"error"_s);
        QCOMPARE(controller.state()["lastError"_L1].toString(), u"That password did not work. Try again."_s);
        QCOMPARE(typedPassword(controller), u"not it"_s);

        type(window, u"keek"_s);
        QCOMPARE(typedPassword(controller), u"keek"_s);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(controller.state()["locked"_L1].toBool(), false);
        QVERIFY(controller.state()["lastError"_L1].isNull());
        QCOMPARE(typedPassword(controller), u"no field"_s);
        QTRY_VERIFY(window->height() > asking.height());
        QVERIFY(!QJsonDocument(controller.state()).toJson().contains("\"keek\""));

        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(controller.currentFile(), fileA());
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(current(controller), u"pdf-password.pdf"_s);

        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!controller.window()->isVisible());
        QVERIFY(showAndActivate(controller, fixture("pdf-password.pdf")));
        QTRY_COMPARE(status(controller), u"error"_s);
        QCOMPARE(typedPassword(controller), QString());
    }

    void thePasswordFieldLeavesThePopupsKeysAlone()
    {
        Controller controller;
        QStringList opened;
        controller.setFileOpener([&opened](const QString &file, const QString &) {
            opened.append(file);
        });
        const QStringList files{fileA(), fixture("pdf-password.pdf"), fileB()};
        QVERIFY(showAndActivate(controller, files));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_COMPARE(status(controller), u"error"_s);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(controller.currentFile(), fileB());
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTest::keyClick(window, Qt::Key_Left);
        QTRY_COMPARE(status(controller), u"error"_s);

        type(window, u"p k"_s);
        QCOMPARE(typedPassword(controller), u"p k"_s);
        QVERIFY(controller.window()->isVisible());
        QVERIFY(!controller.isPinned());
        QTest::keyClick(window, Qt::Key_Right);
        QTest::keyClick(window, Qt::Key_Home);
        QTest::keyClick(window, Qt::Key_Left);
        QCOMPARE(current(controller), u"pdf-password.pdf"_s);
        QGuiApplication::clipboard()->clear();
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), fixture("pdf-password.pdf"));

        const QQuickItem *field = findItem(window->contentItem(), u"passwordField"_s);
        QVERIFY(field);
        QVERIFY(!field->property("displayText").toString().contains(u'k'));
        const QQuickItem *show = findItem(window->contentItem(), u"showPassword"_s);
        QVERIFY(show);
        QVERIFY(clickOnceSettled(window, show));
        QCOMPARE(field->property("displayText").toString(), u"p k"_s);

        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(controller.currentFile(), fileB());
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE(status(controller), u"error"_s);
        QCOMPARE(typedPassword(controller), QString());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(opened, QStringList{fixture("pdf-password.pdf")});
        QVERIFY(!controller.window()->isVisible());

        QVERIFY(showAndActivate(controller, files.at(1)));
        QTRY_COMPARE(status(controller), u"error"_s);
        type(window, u"x"_s);
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(!controller.window()->isVisible());
    }

    void cleanup()
    {
        restoreDefaultSettings();
        QFile::remove(dolphinShortcuts());
        KSharedConfig::openConfig(u"keekrc"_s, KConfig::SimpleConfig)->deleteGroup(u"Dolphin"_s);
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

        QQuickWindow *view = controller.mainWindow()->quickWindow();
        const QQuickItem *page = view->contentItem()->childItems().constFirst();
        QTRY_COMPARE(page->size().toSize(), view->size());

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

    void theSidebarSwitchesBetweenThePages()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        const QStringList names = {u"generalPage"_s, u"titleBarPage"_s, u"textPage"_s, u"mediaPage"_s, u"keysPage"_s, u"aboutPage"_s};
        const auto visiblePages = [window, &names] {
            QStringList visible;
            for (const QString &name : names) {
                if (findItem(window->contentItem(), name)->isVisible()) {
                    visible.append(name);
                }
            }
            return visible;
        };
        const QQuickItem *apply = findItem(window->contentItem(), u"apply"_s);
        const QQuickItem *defaults = findItem(window->contentItem(), u"defaults"_s);
        QVERIFY(apply && defaults);
        QCOMPARE(visiblePages(), QStringList{names.constFirst()});

        for (const QString &name : names) {
            QVERIFY(openPage(window, name));
            QCOMPARE(visiblePages(), QStringList{name});
            const bool hasSettings = name != u"keysPage"_s && name != u"aboutPage"_s;
            QCOMPARE(apply->isVisible(), hasSettings);
            QCOMPARE(defaults->isVisible(), hasSettings);
        }

        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE(visiblePages(), QStringList{u"keysPage"_s});
    }

    void theAboutPageShowsTheVersion()
    {
        const QString version = QCoreApplication::applicationVersion();
        const auto restore = qScopeGuard([&version] {
            QCoreApplication::setApplicationVersion(version);
        });
        QCoreApplication::setApplicationVersion(u"9.8.7"_s);
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(openPage(window, u"aboutPage"_s));
        QCOMPARE(findItem(window->contentItem(), u"version"_s)->property("text").toString(), u"Version 9.8.7"_s);
    }

    void spaceIsTakenAndGivenBackInTheWindow()
    {
        qputenv("KEEK_SHORTCUT_SCRIPT", m_shortcutScript);
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const QQuickItem *notice = findItem(window->contentItem(), u"spaceNotice"_s);
        const QQuickItem *change = findItem(window->contentItem(), u"changeSpace"_s);
        QVERIFY(notice && change);
        QTRY_COMPARE(noticeTitle(window), u"Use Space to preview files?"_s);
        QVERIFY(!change->isVisible());
        QVERIFY(!QFile::exists(dolphinShortcuts()));

        QVERIFY(clickOnceSettled(window, findItem(window->contentItem(), u"useSpace"_s)));
        QTRY_VERIFY(!notice->isVisible());
        QFile file(dolphinShortcuts());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("name=\"servicemenu_keek.desktop::preview\" shortcut=\"Space\""));
        QTRY_COMPARE(change->property("text").toString(), u"Give Space back to Dolphin"_s);

        QTRY_VERIFY(change->isVisible() && change->isEnabled());
        QVERIFY(clickOnceSettled(window, change));
        QTRY_COMPARE(change->property("text").toString(), u"Use Space for previews"_s);
        QVERIFY(!QFile::exists(dolphinShortcuts()));
        QVERIFY(!notice->isVisible());
    }

    void theWindowSaysWhetherSpaceIsOn()
    {
        qputenv("KEEK_SHORTCUT_SCRIPT", m_shortcutScript);
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const QQuickItem *status = findItem(window->contentItem(), u"spaceStatus"_s);
        const QQuickItem *keyOn = findItem(window->contentItem(), u"spaceOn"_s);
        const QQuickItem *keyOff = findItem(window->contentItem(), u"spaceOff"_s);
        QVERIFY(status && keyOn && keyOff);
        QTRY_VERIFY(status->isVisible());
        QVERIFY(status->property("text").toString().startsWith(u"Off."_s));

        QVERIFY(openPage(window, u"keysPage"_s));
        QVERIFY(keyOff->isVisible());
        QVERIFY(!keyOn->isVisible());
        QVERIFY(clickOnceSettled(window, findItem(window->contentItem(), u"setUpSpace"_s)));
        QTRY_VERIFY(findItem(window->contentItem(), u"generalPage"_s)->isVisible());

        QVERIFY(clickOnceSettled(window, findItem(window->contentItem(), u"useSpace"_s)));
        QTRY_VERIFY(status->property("text").toString().startsWith(u"On."_s));
        QVERIFY(status->isVisible());
        QVERIFY(openPage(window, u"keysPage"_s));
        QVERIFY(keyOn->isVisible());
        QVERIFY(!keyOff->isVisible());
    }

    void theSpaceNoticeStaysAwayAfterNotNow()
    {
        qputenv("KEEK_SHORTCUT_SCRIPT", m_shortcutScript);
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTRY_COMPARE(noticeTitle(window), u"Use Space to preview files?"_s);
        QVERIFY(clickOnceSettled(window, findItem(window->contentItem(), u"dismissSpace"_s)));
        QVERIFY(!findItem(window->contentItem(), u"spaceNotice"_s)->isVisible());
        QVERIFY(closeMainWindow(controller));

        QVERIFY(controller.openWindow());
        window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const QQuickItem *change = findItem(window->contentItem(), u"changeSpace"_s);
        QTRY_VERIFY(change->isVisible() && change->isEnabled());
        QVERIFY(!findItem(window->contentItem(), u"spaceNotice"_s)->isVisible());
        QVERIFY(!QFile::exists(dolphinShortcuts()));
    }

    void spaceIsNotTakenWhileDolphinIsOpen()
    {
        if (QStandardPaths::findExecutable(u"busctl"_s).isEmpty()) {
            QSKIP("busctl is not installed");
        }
        qputenv("KEEK_SHORTCUT_SCRIPT", m_shortcutScript);
        QDBusConnection bus = QDBusConnection::sessionBus();
        QObject dolphin;
        const QString service = u"org.kde.dolphin-1"_s;
        const QString path = u"/dolphin/Dolphin_1"_s;
        QVERIFY(bus.registerObject(path, &dolphin, QDBusConnection::ExportAllProperties));
        QVERIFY(bus.registerService(service));
        const auto closeDolphin = qScopeGuard([&bus, &service, &path] {
            bus.unregisterService(service);
            bus.unregisterObject(path);
        });

        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTRY_COMPARE(noticeTitle(window), u"Use Space to preview files?"_s);
        QVERIFY(clickOnceSettled(window, findItem(window->contentItem(), u"useSpace"_s)));
        QTRY_COMPARE(noticeTitle(window), u"Close Dolphin first"_s);
        QVERIFY(!QFile::exists(dolphinShortcuts()));

        QVERIFY(bus.unregisterService(service));
        const QQuickItem *retry = findItem(window->contentItem(), u"retrySpace"_s);
        QTRY_VERIFY(retry->isVisible() && retry->isEnabled());
        QVERIFY(clickOnceSettled(window, retry));
        QTRY_COMPARE(noticeTitle(window), QString());
        QVERIFY(QFile::exists(dolphinShortcuts()));
    }

    void defaultsCoversOnlyTheOpenPage()
    {
        GeneralSettings::instance()->setSelectInDolphin(false);
        TextSettings::instance()->setWrapLines(false);
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const QQuickItem *apply = findItem(window->contentItem(), u"apply"_s);
        const QQuickItem *defaults = findItem(window->contentItem(), u"defaults"_s);
        QVERIFY(apply && defaults);

        QVERIFY(openPage(window, u"mediaPage"_s));
        QVERIFY(!defaults->isEnabled());
        QVERIFY(openPage(window, u"textPage"_s));
        QVERIFY(defaults->isEnabled());
        click(window, defaults);
        QVERIFY(!defaults->isEnabled());

        QVERIFY(openPage(window, u"generalPage"_s));
        QVERIFY(defaults->isEnabled());
        QVERIFY(apply->isEnabled());
        click(window, apply);
        QVERIFY(TextSettings::instance()->wrapsLines());
        QVERIFY(!GeneralSettings::instance()->selectsInDolphin());
    }

    void theWindowFollowsTheSettings()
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

        auto *lineNumbers = window->contentItem()->findChild<QQuickItem *>(u"lineNumbers"_s);
        QVERIFY(lineNumbers);
        QCOMPARE(lineNumbers->property("currentIndex").toInt(), 0);
        TextSettings::instance()->setLineNumbers(TextSettings::LineNumbers::CodeOnly);
        QCOMPARE(lineNumbers->property("currentIndex").toInt(), 1);
        TextSettings::instance()->setLineNumbers(TextSettings::LineNumbers::Never);
        QCOMPARE(lineNumbers->property("currentIndex").toInt(), 2);

        auto *wrapLines = window->contentItem()->findChild<QQuickItem *>(u"wrapLines"_s);
        QVERIFY(wrapLines);
        QVERIFY(wrapLines->property("checked").toBool());
        TextSettings::instance()->setWrapLines(false);
        QVERIFY(!wrapLines->property("checked").toBool());
    }

    void titleBarFollowsTheSettings()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        const auto shown = [window] {
            QList<QQuickItem *> buttons;
            for (const QString &name : TitleBarSettings::defaultButtonOrder()) {
                auto *button = window->contentItem()->findChild<QQuickItem *>(name);
                if (button && button->isVisible()) {
                    buttons.append(button);
                }
            }
            std::ranges::sort(buttons, {}, &QQuickItem::x);
            QStringList names;
            for (const QQuickItem *button : std::as_const(buttons)) {
                names.append(button->objectName());
            }
            return names;
        };
        auto *position = window->contentItem()->findChild<QQuickItem *>(u"position"_s);
        auto *close = window->contentItem()->findChild<QQuickItem *>(u"close"_s);
        QVERIFY(position && close);
        QCOMPARE(shown(), QStringList({u"search"_s, u"copy"_s, u"pin"_s, u"close"_s}));
        QVERIFY(position->isVisible());
        const qreal rightEdge = close->mapToScene(QPointF(close->width(), 0)).x();

        TitleBarSettings *settings = TitleBarSettings::instance();
        settings->setButtonOrder({u"pin"_s, u"close"_s, u"search"_s, u"copy"_s});
        QCOMPARE(shown(), QStringList({u"pin"_s, u"close"_s, u"search"_s, u"copy"_s}));
        settings->setHiddenButtons({u"copy"_s, u"search"_s});
        QCOMPARE(shown(), QStringList({u"pin"_s, u"close"_s}));
        QCOMPARE(close->mapToScene(QPointF(close->width(), 0)).x(), rightEdge);
        settings->setShowPosition(false);
        QVERIFY(!position->isVisible());

        settings->setHiddenButtons(TitleBarSettings::defaultButtonOrder());
        QCOMPARE(shown(), QStringList());
        QTest::keyClick(window, Qt::Key_P);
        QVERIFY(controller.isPinned());
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QTRY_COMPARE(controller.state()["search"_L1].isNull(), false);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(controller.state()["search"_L1].isNull());
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(controller.state()["visible"_L1].toBool(), false);
    }

    void rightClickingTheTitleBarChoosesTheButtons()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        const auto item = [window](const QString &name) {
            return findItem(window->contentItem(), name);
        };
        const auto isShown = [item](const QString &name) {
            const QQuickItem *found = item(name);
            return found && found->isVisible();
        };
        const auto visible = [&controller] {
            return controller.state()["visible"_L1].toBool();
        };
        const auto rightClick = [window](const QPointF &point) {
            QTest::mouseClick(window, Qt::RightButton, {}, point.toPoint());
        };
        TitleBarSettings *settings = TitleBarSettings::instance();
        settings->setButtonOrder({u"pin"_s, u"close"_s, u"search"_s, u"copy"_s});
        const QPointF title = item(u"titleBar"_s)->mapToScene(QPointF(200, 20));

        rightClick(QPointF(200, 200));
        QVERIFY(!isShown(u"menu-pin"_s));
        rightClick(title);
        QTRY_VERIFY(isShown(u"menu-pin"_s));
        QVERIFY(item(u"menu-pin"_s)->mapToScene({}).y() < item(u"menu-search"_s)->mapToScene({}).y());
        QVERIFY(QRectF(QPointF(), window->size()).contains(item(u"menu-configure"_s)->mapRectToScene(QRectF(0, 0, 1, 20))));

        click(window, item(u"menu-pin"_s));
        click(window, item(u"menu-close"_s));
        click(window, item(u"menu-position"_s));
        QCOMPARE(settings->hiddenButtons(), QStringList({u"pin"_s, u"close"_s}));
        QVERIFY(!settings->showsPosition());
        QVERIFY(!isShown(u"pin"_s));
        QVERIFY(isShown(u"menu-pin"_s));
        QVERIFY(!item(u"menu-pin"_s)->property("checked").toBool());
        click(window, item(u"menu-pin"_s));
        QVERIFY(isShown(u"pin"_s));
        QVERIFY(visible());

        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!isShown(u"menu-pin"_s));
        QVERIFY(visible());

        rightClick(item(u"pin"_s)->mapToScene(QPointF(10, 10)));
        QTRY_VERIFY(isShown(u"menu-pin"_s));
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Space);
        QCOMPARE(settings->hiddenButtons(), QStringList({u"pin"_s, u"close"_s}));
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(settings->hiddenButtons(), QStringList{u"close"_s});
        click(window, item(u"menu-close"_s));
        QCOMPARE(settings->hiddenButtons(), QStringList());
        QVERIFY(isShown(u"close"_s));
        click(window, item(u"menu-close"_s));
        QCOMPARE(settings->hiddenButtons(), QStringList{u"close"_s});
        QTest::mouseClick(window, Qt::LeftButton, {}, QPoint(window->width() / 2, window->height() - 40));
        QTRY_VERIFY(!isShown(u"menu-pin"_s));
        QVERIFY(visible());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(!visible());

        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QVERIFY(!isShown(u"menu-pin"_s));
        rightClick(title);
        QTRY_VERIFY(isShown(u"menu-pin"_s));
        controller.hide();
        QVERIFY(showAndActivate(controller, inFolder(u"a.txt"_s)));
        QVERIFY(!isShown(u"menu-pin"_s));
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!visible());
    }

    void theTitleBarMenuTellsWhichButtonsTheFileCannotUse()
    {
        Controller controller;
        QVERIFY(showAndActivate(controller, {fixture("image-landscape.png"), fileA()}));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        const auto hint = [window](const QString &name) {
            QQuickItem *row = findItem(window->contentItem(), name);
            return row ? findItem(row, u"hint"_s)->property("text").toString() : QString();
        };
        QTest::mouseClick(window, Qt::RightButton, {}, QPoint(200, 20));
        QTRY_COMPARE(hint(u"menu-search"_s), u"Not for this file"_s);
        QCOMPARE(hint(u"menu-copy"_s), u"Not for this file"_s);
        QCOMPARE(hint(u"menu-pin"_s), u"P"_s);

        controller.next();
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTRY_COMPARE(hint(u"menu-search"_s), u"Ctrl+F"_s);
        QCOMPARE(hint(u"menu-copy"_s), QString());
    }

    void configureButtonsOpensTheTitleBarPage()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *settingsWindow = controller.mainWindow()->quickWindow();
        QVERIFY(QTest::qWaitForWindowExposed(settingsWindow));
        auto *list = findItem(settingsWindow->contentItem(), u"titleButtonList"_s);
        QVERIFY(openPage(settingsWindow, u"keysPage"_s));
        QVERIFY(!list->isVisible());

        QVERIFY(showAndActivate(controller, fileA()));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::mouseClick(window, Qt::RightButton, {}, QPoint(200, 20));
        const QQuickItem *configure = nullptr;
        QTRY_VERIFY((configure = findItem(window->contentItem(), u"menu-configure"_s)) && configure->isVisible());
        click(window, configure);
        QTRY_VERIFY(list->isVisible());
        QTRY_VERIFY(settingsWindow->isActive());
        QTRY_VERIFY(!controller.state()["visible"_L1].toBool());
    }

    void titleButtonsAreReorderedInTheSettings()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        window->resize(700, 1000);
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        QVERIFY(openPage(window, u"titleBarPage"_s));
        const auto rowOf = [window](const QString &name) {
            return findItem(window->contentItem(), u"titleButton-"_s + name);
        };
        const auto partOf = [rowOf](const QString &name, const QString &part) {
            return findItem(rowOf(name), part);
        };
        const auto rowOrder = [rowOf] {
            QStringList names = TitleBarSettings::defaultButtonOrder();
            std::ranges::sort(names, {}, [rowOf](const QString &name) {
                return rowOf(name)->y();
            });
            return names;
        };
        auto *apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        auto *defaults = window->contentItem()->findChild<QQuickItem *>(u"defaults"_s);
        QVERIFY(rowOf(u"search"_s) && apply && defaults);
        QTRY_COMPARE(rowOrder(), TitleBarSettings::defaultButtonOrder());
        TitleBarSettings *settings = TitleBarSettings::instance();

        QVERIFY(!partOf(u"search"_s, u"up"_s)->isEnabled());
        QVERIFY(!partOf(u"close"_s, u"down"_s)->isEnabled());
        click(window, partOf(u"source"_s, u"up"_s));
        const QStringList sourceFirst = {u"source"_s, u"search"_s, u"copy"_s, u"pin"_s, u"close"_s};
        QTRY_COMPARE(rowOrder(), sourceFirst);
        QVERIFY(!partOf(u"source"_s, u"up"_s)->isEnabled());
        QVERIFY(partOf(u"source"_s, u"down"_s)->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(rowOrder(), TitleBarSettings::defaultButtonOrder());
        QVERIFY(partOf(u"source"_s, u"down"_s)->hasActiveFocus());
        QVERIFY(!apply->isEnabled());

        const QQuickItem *handle = partOf(u"close"_s, u"drag"_s);
        QPoint point = handle->mapToScene(QPointF(handle->width() / 2, handle->height() / 2)).toPoint();
        const int rowHeight = qRound(rowOf(u"close"_s)->height());
        QTest::mousePress(window, Qt::LeftButton, {}, point);
        for (int moved = 0; moved < 4 * rowHeight; moved += 6) {
            point.ry() -= 6;
            QTest::mouseMove(window, point);
            QTest::qWait(1);
        }
        QTest::mouseRelease(window, Qt::LeftButton, {}, point);
        const QStringList closeFirst = {u"close"_s, u"search"_s, u"source"_s, u"copy"_s, u"pin"_s};
        QTRY_COMPARE(rowOrder(), closeFirst);
        click(window, partOf(u"pin"_s, u"shown"_s));
        QVERIFY(apply->isEnabled());
        QCOMPARE(settings->buttonOrder(), TitleBarSettings::defaultButtonOrder());
        QCOMPARE(settings->hiddenButtons(), QStringList());

        click(window, apply);
        QCOMPARE(settings->buttonOrder(), closeFirst);
        QCOMPARE(settings->hiddenButtons(), QStringList{u"pin"_s});
        click(window, partOf(u"pin"_s, u"shown"_s));
        QVERIFY(apply->isEnabled());
        click(window, apply);
        QCOMPARE(settings->hiddenButtons(), QStringList());
        click(window, partOf(u"pin"_s, u"shown"_s));
        click(window, apply);
        QCOMPARE(settings->hiddenButtons(), QStringList{u"pin"_s});
        click(window, defaults);
        QTRY_COMPARE(rowOrder(), TitleBarSettings::defaultButtonOrder());
        QVERIFY(partOf(u"pin"_s, u"shown"_s)->property("checked").toBool());
        QCOMPARE(settings->buttonOrder(), closeFirst);
    }

    void settingsAreSavedOnlyByApply()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        window->resize(700, 1000);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        auto *count = window->contentItem()->findChild<QQuickItem *>(u"stopAfter"_s);
        auto *muteAudio = window->contentItem()->findChild<QQuickItem *>(u"muteAudio"_s);
        auto *apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        QVERIFY(stop && count && muteAudio && apply);
        QVERIFY(!apply->isEnabled());

        click(window, stop);
        QVERIFY(openPage(window, u"mediaPage"_s));
        click(window, muteAudio);
        QVERIFY(stop->property("checked").toBool());
        QVERIFY(muteAudio->property("checked").toBool());
        QVERIFY(apply->isEnabled());
        QCOMPARE(GeneralSettings::instance()->whenClosed(), GeneralSettings::WhenClosed::KeepReady);
        QVERIFY(!MediaSettings::instance()->isAudioMuted());

        QVERIFY(openPage(window, u"generalPage"_s));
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

    void aChangeMadeElsewhereKeepsOtherUnappliedSettings()
    {
        Controller controller;
        QVERIFY(controller.openWindow());
        QQuickWindow *window = controller.mainWindow()->quickWindow();
        window->resize(700, 1000);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *stop = window->contentItem()->findChild<QQuickItem *>(u"stop"_s);
        auto *muteAudio = window->contentItem()->findChild<QQuickItem *>(u"muteAudio"_s);
        auto *muteVideo = window->contentItem()->findChild<QQuickItem *>(u"muteVideo"_s);
        auto *apply = window->contentItem()->findChild<QQuickItem *>(u"apply"_s);
        QVERIFY(stop && muteAudio && muteVideo && apply);

        click(window, stop);
        QVERIFY(openPage(window, u"mediaPage"_s));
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
        QVERIFY(!defaults->isEnabled());
        QVERIFY(openPage(window, u"mediaPage"_s));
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
        QVERIFY(openPage(window, u"mediaPage"_s));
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
