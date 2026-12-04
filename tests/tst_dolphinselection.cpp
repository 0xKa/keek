#include "dolphinselection.h"
#include "testenvironment.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>

#include <memory>
#include <vector>

using namespace Qt::StringLiterals;

class FakeDolphinWindow : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.dolphin.MainWindow")

public:
    explicit FakeDolphinWindow(QStringList shown)
        : m_shown(std::move(shown))
    {
    }

    QStringList asked;
    QStringList opened;
    bool splitView = true;

public Q_SLOTS:
    Q_SCRIPTABLE bool isItemVisibleInAnyView(const QString &urlOfItem)
    {
        asked.append(urlOfItem);
        return m_shown.contains(QUrl(urlOfItem).toLocalFile());
    }

    Q_SCRIPTABLE void openFiles(const QStringList &files, bool split)
    {
        opened.append(files);
        splitView = split;
    }

private:
    QStringList m_shown;
};

class DolphinSelectionTest : public QObject
{
    Q_OBJECT

private:
    struct Fake {
        QString name;
        std::unique_ptr<FakeDolphinWindow> window;
    };

    std::vector<Fake> m_fakes;

    FakeDolphinWindow *addDolphin(const QString &service, const QStringList &shown)
    {
        QDBusConnection connection = QDBusConnection::connectToBus(QDBusConnection::SessionBus, service);
        auto window = std::make_unique<FakeDolphinWindow>(shown);
        if (!connection.registerObject(u"/dolphin/Dolphin_1"_s, window.get(), QDBusConnection::ExportScriptableSlots) || !connection.registerService(service)) {
            return nullptr;
        }
        FakeDolphinWindow *raw = window.get();
        m_fakes.push_back({service, std::move(window)});
        return raw;
    }

    static bool select(const QString &file)
    {
        QObject context;
        DolphinSelection *selection = DolphinSelection::select(file, &context);
        QSignalSpy finished(selection, &DolphinSelection::finished);
        if (!finished.wait(5000)) {
            return false;
        }
        return finished.constFirst().constFirst().toBool();
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
        if (!qEnvironmentVariableIsSet("KEEK_TEST_PRIVATE_BUS")) {
            QSKIP("Needs a private session bus, so it never talks to a real Dolphin");
        }
    }

    void cleanup()
    {
        for (Fake &fake : m_fakes) {
            QDBusConnection connection(fake.name);
            connection.unregisterService(fake.name);
            connection.unregisterObject(u"/dolphin/Dolphin_1"_s);
            QDBusConnection::disconnectFromBus(fake.name);
        }
        m_fakes.clear();
    }

    void withoutDolphinNothingIsSelected()
    {
        QVERIFY(!select(u"/tmp/a.txt"_s));
    }

    void aWindowThatDoesNotShowTheFileIsLeftAlone()
    {
        FakeDolphinWindow *window = addDolphin(u"org.kde.dolphin-100"_s, {u"/elsewhere/b.txt"_s});
        QVERIFY(window);
        QVERIFY(!select(u"/tmp/a.txt"_s));
        QCOMPARE(window->asked, QStringList{u"file:///tmp/a.txt"_s});
        QVERIFY(window->opened.isEmpty());
    }

    void theWindowThatShowsTheFileSelectsIt()
    {
        FakeDolphinWindow *other = addDolphin(u"org.kde.dolphin-100"_s, {});
        FakeDolphinWindow *showing = addDolphin(u"org.kde.dolphin-200"_s, {u"/tmp/two words #1.txt"_s});
        QVERIFY(other && showing);

        QVERIFY(select(u"/tmp/two words #1.txt"_s));
        QTRY_COMPARE(showing->opened, QStringList{u"file:///tmp/two%20words%20%231.txt"_s});
        QVERIFY(!showing->splitView);
        QVERIFY(other->opened.isEmpty());
    }

    void otherServicesAreNotAsked()
    {
        FakeDolphinWindow *unique = addDolphin(u"org.kde.dolphin"_s, {u"/tmp/a.txt"_s});
        QVERIFY(unique);
        QVERIFY(!select(u"/tmp/a.txt"_s));
        QVERIFY(unique->asked.isEmpty());
    }
};

QTEST_GUILESS_MAIN(DolphinSelectionTest)

#include "tst_dolphinselection.moc"
