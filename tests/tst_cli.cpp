#include "testenvironment.h"

#include <QDBusConnection>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class FakeNotifications : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")

public:
    QStringList bodies;

public Q_SLOTS:
    uint Notify(const QString &, uint, const QString &, const QString &, const QString &body, const QStringList &, const QVariantMap &, int)
    {
        bodies.append(body);
        return bodies.size();
    }
};

class CliTest : public QObject
{
    Q_OBJECT

private:
    struct Result {
        int exitCode = -1;
        QString out;
        QString err;
    };

    Result keek(const QStringList &arguments, const QString &activationToken = {}, const QString &workingDirectory = {})
    {
        return run(m_keek, arguments, activationToken, workingDirectory);
    }

    Result run(const QString &program, const QStringList &arguments, const QString &activationToken = {}, const QString &workingDirectory = {})
    {
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.remove(u"XDG_ACTIVATION_TOKEN"_s);
        if (!activationToken.isEmpty()) {
            environment.insert(u"XDG_ACTIVATION_TOKEN"_s, activationToken);
        }

        QProcess process;
        process.setProcessEnvironment(environment);
        if (!workingDirectory.isEmpty()) {
            process.setWorkingDirectory(workingDirectory);
        }
        process.start(program, arguments);

        Result result;
        if (!QTest::qWaitFor(
                [&process] {
                    return process.state() == QProcess::NotRunning;
                },
                10000)) {
            process.kill();
            process.waitForFinished();
            return result;
        }
        result.exitCode = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
        result.out = QString::fromUtf8(process.readAllStandardOutput());
        result.err = QString::fromUtf8(process.readAllStandardError());
        return result;
    }

    QJsonObject state()
    {
        const Result result = keek({u"state"_s});
        if (result.exitCode != 0) {
            return {};
        }
        return QJsonDocument::fromJson(result.out.toUtf8()).object();
    }

    QString m_keek;
    QString m_keekd;
    QTemporaryDir m_dir;
    QString m_fileA;
    QString m_fileB;
    QProcess m_daemon;

private Q_SLOTS:
    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
        if (qEnvironmentVariable("KEEK_TEST_PRIVATE_BUS") != "1"_L1) {
            QSKIP("Run through ctest, which gives this test a private session bus");
        }
        m_keek = qEnvironmentVariable("KEEK_BIN");
        m_keekd = qEnvironmentVariable("KEEKD_BIN");
        QVERIFY(QFile::exists(m_keek));
        QVERIFY(QFile::exists(m_keekd));

        QVERIFY(m_dir.isValid());
        m_fileA = m_dir.filePath(u"a.txt"_s);
        m_fileB = m_dir.filePath(u"b.txt"_s);
        for (const QString &path : {m_fileA, m_fileB}) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("keek\n");
        }
    }

    void usageErrors_data()
    {
        QTest::addColumn<QStringList>("arguments");
        QTest::newRow("unknown command") << QStringList{u"bogus"_s};
        QTest::newRow("unknown command with argument") << QStringList{u"bogus"_s, u"x"_s};
        QTest::newRow("show without paths") << QStringList{u"show"_s};
        QTest::newRow("toggle without paths") << QStringList{u"toggle"_s};
        QTest::newRow("screenshot without file") << QStringList{u"screenshot"_s};
        QTest::newRow("window screenshot without file") << QStringList{u"screenshot"_s, u"--window"_s};
        QTest::newRow("hide with argument") << QStringList{u"hide"_s, u"x"_s};
        QTest::newRow("next with argument") << QStringList{u"next"_s, u"x"_s};
        QTest::newRow("pin with an unknown mode") << QStringList{u"pin"_s, u"x"_s};
        QTest::newRow("pin with two modes") << QStringList{u"pin"_s, u"on"_s, u"off"_s};
        QTest::newRow("source with an unknown mode") << QStringList{u"source"_s, u"x"_s};
        QTest::newRow("source with two modes") << QStringList{u"source"_s, u"on"_s, u"off"_s};
        QTest::newRow("search without a text") << QStringList{u"search"_s};
        QTest::newRow("search with an empty text") << QStringList{u"search"_s, QString()};
        QTest::newRow("search with two texts") << QStringList{u"search"_s, u"a"_s, u"b"_s};
        QTest::newRow("search with an unknown option") << QStringList{u"search"_s, u"--regex"_s};
        QTest::newRow("search with only match case") << QStringList{u"search"_s, u"--match-case"_s};
        QTest::newRow("zoom without a level") << QStringList{u"zoom"_s};
        QTest::newRow("zoom with an unknown level") << QStringList{u"zoom"_s, u"big"_s};
        QTest::newRow("zoom with a negative level") << QStringList{u"zoom"_s, u"-50"_s};
    }

    void usageErrors()
    {
        QFETCH(QStringList, arguments);
        const Result result = keek(arguments);
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains("Usage:"_L1));
    }

    void helpAndVersion()
    {
        const Result help = keek({u"--help"_s});
        QCOMPARE(help.exitCode, 0);
        QVERIFY(help.out.contains("Usage:"_L1));

        const Result version = keek({u"--version"_s});
        QCOMPARE(version.exitCode, 0);
        QVERIFY(version.out.startsWith("keek "_L1));
    }

    void commandsFailWithoutTheDaemon_data()
    {
        QTest::addColumn<QStringList>("arguments");
        QTest::newRow("state") << QStringList{u"state"_s};
        QTest::newRow("show") << QStringList{u"show"_s, u"x"_s};
        QTest::newRow("hide") << QStringList{u"hide"_s};
        QTest::newRow("quit") << QStringList{u"quit"_s};
        QTest::newRow("open the window") << QStringList{};
    }

    void commandsFailWithoutTheDaemon()
    {
        QFETCH(QStringList, arguments);
        const Result result = keek(arguments);
        QCOMPARE(result.exitCode, 2);
        QVERIFY(result.err.contains("not running"_L1));
    }

    void explainsADaemonThatCannotStart()
    {
        QTemporaryDir broken;
        QVERIFY(broken.isValid());
        const QString dir = broken.path();
        const QString keekCopy = dir + u"/keek"_s;
        QVERIFY(QFile::copy(m_keek, keekCopy));
        QFile keekd(dir + u"/keekd"_s);
        QVERIFY(keekd.open(QIODevice::WriteOnly));
        keekd.write(
            "#!/bin/sh\n"
            "echo \"keekd: /lib64/libQt6Qml.so.6: version \\`Qt_6.11_PRIVATE_API' not found (required by keekd)\" >&2\n"
            "exit 1\n");
        keekd.close();
        QVERIFY(keekd.setPermissions(keekd.permissions() | QFileDevice::ExeOwner));

        FakeNotifications notifications;
        QDBusConnection bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerObject(u"/org/freedesktop/Notifications"_s, &notifications, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(u"org.freedesktop.Notifications"_s));

        const Result state = run(keekCopy, {u"state"_s});
        QCOMPARE(state.exitCode, 2);
        QVERIFY(state.err.contains("Rebuild Keek and install it again"_L1));
        QVERIFY(state.err.contains("Qt_6.11_PRIVATE_API"_L1));
        QVERIFY(notifications.bodies.isEmpty());

        const Result show = run(keekCopy, {u"show"_s, m_fileA});
        QCOMPARE(show.exitCode, 2);
        QCOMPARE(notifications.bodies.size(), 1);
        QVERIFY(notifications.bodies.constFirst().contains("Rebuild Keek and install it again"_L1));

        bus.unregisterService(u"org.freedesktop.Notifications"_s);
        bus.unregisterObject(u"/org/freedesktop/Notifications"_s);
    }

    void daemonStarts()
    {
        m_daemon.setProcessChannelMode(QProcess::ForwardedChannels);
        m_daemon.start(m_keekd, QStringList{});
        QVERIFY(m_daemon.waitForStarted());
        QTRY_COMPARE_WITH_TIMEOUT(keek({u"state"_s}).exitCode, 0, 10000);

        const QJsonObject initial = state();
        QCOMPARE(initial["visible"_L1].toBool(), false);
        QVERIFY(initial["file"_L1].isNull());
    }

    void showReportsTheFile()
    {
        QCOMPARE(keek({u"show"_s, m_fileA, m_fileB}).exitCode, 0);

        const QJsonObject current = state();
        QCOMPARE(current["visible"_L1].toBool(), true);
        QCOMPARE(current["file"_L1].toString(), m_fileA);
        QCOMPARE(current["files"_L1].toArray().size(), 2);
        QCOMPARE(current["activationToken"_L1].toBool(), false);
        QCOMPARE(current["renderer"_L1].toString(), u"text"_s);
        QTRY_COMPARE(state()["status"_L1].toString(), u"ready"_s);
    }

    void relativePathsBecomeAbsolute()
    {
        QCOMPARE(keek({u"show"_s, u"b.txt"_s}, {}, m_dir.path()).exitCode, 0);
        QCOMPARE(state()["file"_L1].toString(), m_fileB);
    }

    void activationTokenIsForwarded()
    {
        QCOMPARE(keek({u"show"_s, m_fileA}, u"test-token"_s).exitCode, 0);
        QCOMPARE(state()["activationToken"_L1].toBool(), true);
    }

    void nextAndPreviousMoveThroughTheFolder()
    {
        QCOMPARE(keek({u"show"_s, m_fileA}).exitCode, 0);
        QCOMPARE(state()["count"_L1].toInt(), 2);

        QCOMPARE(keek({u"next"_s}).exitCode, 0);
        QCOMPARE(state()["file"_L1].toString(), m_fileB);
        QCOMPARE(state()["index"_L1].toInt(), 1);

        QCOMPARE(keek({u"next"_s}).exitCode, 0);
        QCOMPARE(state()["file"_L1].toString(), m_fileB);

        QCOMPARE(keek({u"previous"_s}).exitCode, 0);
        QCOMPARE(state()["file"_L1].toString(), m_fileA);
    }

    void toggleHidesAndShows()
    {
        QCOMPARE(keek({u"toggle"_s, m_fileA}).exitCode, 0);
        QCOMPARE(state()["visible"_L1].toBool(), false);

        QCOMPARE(keek({u"toggle"_s, m_fileA}).exitCode, 0);
        QCOMPARE(state()["visible"_L1].toBool(), true);
    }

    void pinShowsInTheState()
    {
        QCOMPARE(keek({u"show"_s, m_fileA}).exitCode, 0);
        QCOMPARE(state()["pinned"_L1].toBool(), false);

        QCOMPARE(keek({u"pin"_s}).exitCode, 0);
        QCOMPARE(state()["pinned"_L1].toBool(), true);
        QCOMPARE(keek({u"pin"_s, u"toggle"_s}).exitCode, 0);
        QCOMPARE(state()["pinned"_L1].toBool(), false);
        QCOMPARE(keek({u"pin"_s, u"toggle"_s}).exitCode, 0);
        QCOMPARE(state()["pinned"_L1].toBool(), true);
        QCOMPARE(keek({u"pin"_s, u"off"_s}).exitCode, 0);
        QCOMPARE(state()["pinned"_L1].toBool(), false);

        QCOMPARE(keek({u"pin"_s, u"on"_s}).exitCode, 0);
        QCOMPARE(keek({u"hide"_s}).exitCode, 0);
        QCOMPARE(state()["pinned"_L1].toBool(), false);
        QCOMPARE(keek({u"show"_s, m_fileA}).exitCode, 0);
        QCOMPARE(state()["pinned"_L1].toBool(), false);
    }

    void zoomShowsInTheState()
    {
        QTRY_COMPARE(state()["status"_L1].toString(), u"ready"_s);
        QCOMPARE(state()["zoom"_L1].toInt(), 100);
        QCOMPARE(keek({u"zoom"_s, u"in"_s}).exitCode, 0);
        QCOMPARE(state()["zoom"_L1].toInt(), 110);
        QCOMPARE(keek({u"zoom"_s, u"200%"_s}).exitCode, 0);
        QCOMPARE(state()["zoom"_L1].toInt(), 200);
        QCOMPARE(keek({u"zoom"_s, u"out"_s}).exitCode, 0);
        QCOMPARE(state()["zoom"_L1].toInt(), 180);
        QCOMPARE(keek({u"zoom"_s, u"reset"_s}).exitCode, 0);
        QCOMPARE(state()["zoom"_L1].toInt(), 100);
    }

    void searchShowsInTheState()
    {
        const QString path = m_dir.filePath(u"search.txt"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("cat Cat --next\ncat\n");
        file.close();
        QCOMPARE(keek({u"show"_s, path}).exitCode, 0);
        QTRY_COMPARE(state()["status"_L1].toString(), u"ready"_s);
        QVERIFY(state()["search"_L1].isNull());
        const Result closed = keek({u"search"_s, u"--next"_s});
        QCOMPARE(closed.exitCode, 3);
        QVERIFY(closed.err.contains("No search is open"_L1));

        const auto search = [this](const QString &field) -> QJsonValue {
            return state()["search"_L1].toObject()[field];
        };
        QCOMPARE(keek({u"search"_s, u"cat"_s}).exitCode, 0);
        QCOMPARE(search(u"text"_s).toString(), u"cat"_s);
        QCOMPARE(search(u"count"_s).toInt(), 3);
        QCOMPARE(search(u"current"_s).toInt(-1), 0);
        QCOMPARE(search(u"matchCase"_s).toBool(), false);
        QCOMPARE(search(u"running"_s).toBool(), false);
        QCOMPARE(keek({u"search"_s, u"--next"_s}).exitCode, 0);
        QCOMPARE(search(u"current"_s).toInt(-1), 1);
        QCOMPARE(keek({u"search"_s, u"--previous"_s}).exitCode, 0);
        QCOMPARE(search(u"current"_s).toInt(-1), 0);
        QCOMPARE(keek({u"search"_s, u"--match-case"_s, u"Cat"_s}).exitCode, 0);
        QCOMPARE(search(u"count"_s).toInt(), 1);
        QCOMPARE(keek({u"search"_s, u"--"_s, u"--next"_s}).exitCode, 0);
        QCOMPARE(search(u"count"_s).toInt(), 1);
        QCOMPARE(search(u"matchCase"_s).toBool(), false);
        QCOMPARE(keek({u"search"_s, u"dog"_s}).exitCode, 0);
        QCOMPARE(search(u"count"_s).toInt(), 0);
        QVERIFY(search(u"current"_s).isNull());
        QCOMPARE(keek({u"search"_s, u"--close"_s}).exitCode, 0);
        QVERIFY(state()["search"_L1].isNull());
        QCOMPARE(keek({u"show"_s, m_fileA}).exitCode, 0);
    }

    void sourceShowsInTheState()
    {
        const QString path = m_dir.filePath(u"readme.md"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("# Hello\n");
        file.close();
        QCOMPARE(keek({u"show"_s, path}).exitCode, 0);
        QTRY_COMPARE(state()["status"_L1].toString(), u"ready"_s);
        QCOMPARE(state()["renderer"_L1].toString(), u"markdown"_s);
        QCOMPARE(state()["source"_L1].toBool(), false);
        QCOMPARE(keek({u"source"_s}).exitCode, 0);
        QTRY_COMPARE(state()["renderer"_L1].toString(), u"text"_s);
        QCOMPARE(state()["source"_L1].toBool(), true);
        QCOMPARE(keek({u"source"_s, u"toggle"_s}).exitCode, 0);
        QTRY_COMPARE(state()["renderer"_L1].toString(), u"markdown"_s);
        QCOMPARE(state()["source"_L1].toBool(), false);
        QCOMPARE(keek({u"source"_s, u"toggle"_s}).exitCode, 0);
        QTRY_COMPARE(state()["renderer"_L1].toString(), u"text"_s);
        QCOMPARE(keek({u"source"_s, u"off"_s}).exitCode, 0);
        QTRY_COMPARE(state()["renderer"_L1].toString(), u"markdown"_s);
        QCOMPARE(keek({u"show"_s, m_fileA}).exitCode, 0);
        QTRY_COMPARE(state()["status"_L1].toString(), u"ready"_s);
        QVERIFY(state()["source"_L1].isNull());
        const Result unsupported = keek({u"source"_s});
        QCOMPARE(unsupported.exitCode, 3);
        QVERIFY(unsupported.err.contains("no source view"_L1));
    }

    void screenshotWritesAnImage()
    {
        const QString file = m_dir.filePath(u"popup.png"_s);
        QCOMPARE(keek({u"screenshot"_s, file}).exitCode, 0);

        const QImage image(file);
        QVERIFY(!image.isNull());
        const QJsonObject current = state();
        QCOMPARE(image.width(), current["width"_L1].toInt());
        QCOMPARE(image.height(), current["height"_L1].toInt());
    }

    void noCommandOpensTheWindow()
    {
        QCOMPARE(keek({}).exitCode, 0);
        QTRY_COMPARE(state()["window"_L1].toBool(), true);

        const QString file = m_dir.filePath(u"window.png"_s);
        QCOMPARE(keek({u"screenshot"_s, u"--window"_s, file}).exitCode, 0);
        QVERIFY(!QImage(file).isNull());
    }

    void hideThenScreenshotFails()
    {
        QCOMPARE(keek({u"hide"_s}).exitCode, 0);
        QCOMPARE(state()["visible"_L1].toBool(), false);

        const Result result = keek({u"screenshot"_s, m_dir.filePath(u"hidden.png"_s)});
        QCOMPARE(result.exitCode, 3);
        QVERIFY(result.err.contains("not visible"_L1));
        QVERIFY(!state()["lastError"_L1].isNull());
    }

    void nextFailsWhenHidden()
    {
        const Result result = keek({u"next"_s});
        QCOMPARE(result.exitCode, 3);
        QVERIFY(result.err.contains("not visible"_L1));
    }

    void pinFailsWhenHidden()
    {
        const Result result = keek({u"pin"_s});
        QCOMPARE(result.exitCode, 3);
        QVERIFY(result.err.contains("not visible"_L1));
    }

    void sourceFailsWhenHidden()
    {
        const Result result = keek({u"source"_s});
        QCOMPARE(result.exitCode, 3);
        QVERIFY(result.err.contains("not visible"_L1));
    }

    void zoomFailsWhenHidden()
    {
        const Result result = keek({u"zoom"_s, u"in"_s});
        QCOMPARE(result.exitCode, 3);
        QVERIFY(result.err.contains("not visible"_L1));
    }

    void searchFailsWhenHidden()
    {
        const Result result = keek({u"search"_s, u"cat"_s});
        QCOMPARE(result.exitCode, 3);
        QVERIFY(result.err.contains("not visible"_L1));
    }

    void secondDaemonRefusesToStart()
    {
        QProcess second;
        second.start(m_keekd, QStringList{});
        QVERIFY(second.waitForFinished(10000));
        QCOMPARE(second.exitCode(), 1);
        QVERIFY(second.readAllStandardError().contains("already running"));
        QCOMPARE(keek({u"state"_s}).exitCode, 0);
    }

    void quitStopsTheDaemon()
    {
        QCOMPARE(keek({u"quit"_s}).exitCode, 0);
        QTRY_COMPARE_WITH_TIMEOUT(m_daemon.state(), QProcess::NotRunning, 5000);
        QCOMPARE(m_daemon.exitStatus(), QProcess::NormalExit);
        QCOMPARE(m_daemon.exitCode(), 0);
        QCOMPARE(keek({u"state"_s}).exitCode, 2);
    }

    void cleanupTestCase()
    {
        if (m_daemon.state() != QProcess::NotRunning) {
            m_daemon.kill();
            m_daemon.waitForFinished();
        }
    }
};

QTEST_GUILESS_MAIN(CliTest)

#include "tst_cli.moc"
