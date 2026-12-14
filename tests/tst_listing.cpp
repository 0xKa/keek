#include "dolphinviewsettings.h"
#include "folderlisting.h"
#include "testenvironment.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <chrono>
#include <filesystem>

#include <sys/xattr.h>

Q_DECLARE_METATYPE(ListingOrder)

using namespace Qt::StringLiterals;

namespace
{
bool writeFile(const QString &path, const QByteArray &content = {})
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

bool setModified(const QString &path, qint64 secondsSinceEpoch)
{
    const std::chrono::sys_seconds time{std::chrono::seconds(secondsSinceEpoch)};
    std::error_code error;
    std::filesystem::last_write_time(path.toStdString(), std::chrono::clock_cast<std::chrono::file_clock>(time), error);
    return !error;
}

bool setAttribute(const QString &path, const QByteArray &value)
{
    return setxattr(QFile::encodeName(path).constData(), "user.kde.fm.viewproperties#1", value.constData(), value.size(), 0) == 0;
}

QStringList names(const QStringList &paths)
{
    QStringList result;
    for (const QString &path : paths) {
        result.append(QFileInfo(path).fileName());
    }
    return result;
}

QStringList names(const QFileInfoList &entries)
{
    QStringList result;
    for (const QFileInfo &entry : entries) {
        result.append(entry.fileName());
    }
    return result;
}
}

class ListingTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QTemporaryDir m_roles;
    QTemporaryDir m_home;

    QString path(const QString &name) const
    {
        return m_dir.filePath(name);
    }

    QString role(const QString &name) const
    {
        return m_roles.filePath(name);
    }

    QString homePath(const QString &name) const
    {
        return m_home.filePath(name);
    }

    QString globalProperties() const
    {
        return homePath(u"data/dolphin/view_properties/global"_s);
    }

    void writeDolphinrc(const QByteArray &content)
    {
        QVERIFY(writeFile(homePath(u"config/dolphinrc"_s), content));
    }

    void clearDolphinSettings()
    {
        QFile::remove(homePath(u"config/dolphinrc"_s));
        QVERIFY(QDir(homePath(u"data/dolphin"_s)).removeRecursively());
        QVERIFY(QDir().mkpath(globalProperties()));
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
        QVERIFY(m_dir.isValid());
        for (const QString &name : {u"file10.txt"_s, u"file2.txt"_s, u"File3.txt"_s, u"zeta"_s, u".hidden"_s}) {
            QVERIFY(writeFile(path(name)));
        }
        QVERIFY(QDir(m_dir.path()).mkdir(u"b-folder"_s));
        QVERIFY(QDir(m_dir.path()).mkdir(u"A-folder"_s));

        QVERIFY(m_roles.isValid());
        QVERIFY(writeFile(role(u"big.txt"_s), QByteArray(300, 'x')));
        QVERIFY(writeFile(role(u"small.png"_s), QByteArray(10, 'x')));
        QVERIFY(writeFile(role(u"middle.pdf"_s), QByteArray(100, 'x')));
        QVERIFY(writeFile(role(u".dot.txt"_s), QByteArray(1, 'x')));
        QVERIFY(QDir(m_roles.path()).mkpath(u"many/a"_s));
        QVERIFY(QDir(m_roles.path()).mkpath(u"many/b"_s));
        QVERIFY(QDir(m_roles.path()).mkpath(u"few/a"_s));
        QVERIFY(setModified(role(u"big.txt"_s), 3000));
        QVERIFY(setModified(role(u"small.png"_s), 1000));
        QVERIFY(setModified(role(u"middle.pdf"_s), 2000));
        QVERIFY(setModified(role(u"many"_s), 4000));
        QVERIFY(setModified(role(u"few"_s), 4000));

        QVERIFY(m_home.isValid());
        QVERIFY(QDir().mkpath(homePath(u"config"_s)));
        QVERIFY(QDir().mkpath(globalProperties()));
        QVERIFY(QDir().mkpath(homePath(u"Downloads"_s)));
        QVERIFY(QDir().mkpath(homePath(u"project"_s)));
        qputenv("HOME", QFile::encodeName(m_home.path()));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(homePath(u"config"_s)));
        qputenv("XDG_DATA_HOME", QFile::encodeName(homePath(u"data"_s)));
        QVERIFY(writeFile(homePath(u"config/user-dirs.dirs"_s), "XDG_DOWNLOAD_DIR=\"$HOME/Downloads\"\n"));
        QCOMPARE(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation), homePath(u"Downloads"_s));

        if (!setAttribute(globalProperties(), "[Dolphin]\n")) {
            QSKIP("Extended attributes are not supported on this file system");
        }
        clearDolphinSettings();
    }

    void init()
    {
        clearDolphinSettings();
    }

    void foldersFirstThenNaturalOrder()
    {
        const QStringList expected = {u"A-folder"_s, u"b-folder"_s, u"file2.txt"_s, u"File3.txt"_s, u"file10.txt"_s, u"zeta"_s};
        QCOMPARE(names(browsableSiblings(path(u"file2.txt"_s))), expected);
        QCOMPARE(names(browsableSiblings(path(u"A-folder"_s))), expected);
    }

    void hiddenFilesOnlyFromAHiddenFile()
    {
        const QStringList siblings = names(browsableSiblings(path(u".hidden"_s)));
        QCOMPARE(siblings.size(), 7);
        QVERIFY(siblings.contains(u".hidden"_s));
        QVERIFY(!names(browsableSiblings(path(u"zeta"_s))).contains(u".hidden"_s));
    }

    void aMissingFileStandsAlone()
    {
        const QString missing = path(u"missing.txt"_s);
        QCOMPARE(browsableSiblings(missing), QStringList{missing});
    }

    void theRootStandsAlone()
    {
        QCOMPARE(browsableSiblings(u"/"_s), QStringList{u"/"_s});
    }

    void sortedEntriesListsAFolder()
    {
        const QFileInfoList entries = sortedEntries(m_dir.path(), ListingOrder(), false);
        QCOMPARE(entries.size(), 6);
        QVERIFY(entries.constFirst().isDir());
        QCOMPARE(entries.constLast().fileName(), u"zeta"_s);
    }

    void brokenLinksAreListed()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath(u"real.txt"_s)));
        QVERIFY(QFile::link(dir.filePath(u"missing-target"_s), dir.filePath(u"dangling"_s)));
        QCOMPARE(names(sortedEntries(dir.path(), ListingOrder(), false)), (QStringList{u"dangling"_s, u"real.txt"_s}));
        QCOMPARE(topFolderEntries(dir.path(), ListingOrder(), false, 10).fileCount, 2);
    }

    void namesCompareTheBaseNameBeforeTheExtension()
    {
        QVERIFY(compareNames(u"a.txt"_s, u"a_b.txt"_s, ListingOrder::Names::Natural) < 0);
        QVERIFY(compareNames(u"photo.jpg"_s, u"photo.png"_s, ListingOrder::Names::Natural) < 0);
        QVERIFY(compareNames(u"file2.txt"_s, u"file10.txt"_s, ListingOrder::Names::Natural) < 0);
    }

    void namesCanIgnoreNumbersOrCase()
    {
        QVERIFY(compareNames(u"file10"_s, u"file2"_s, ListingOrder::Names::CaseInsensitive) < 0);
        QVERIFY(compareNames(u"b"_s, u"A"_s, ListingOrder::Names::CaseInsensitive) > 0);
        QVERIFY(compareNames(u"b"_s, u"A"_s, ListingOrder::Names::CaseSensitive) > 0);
        QVERIFY(compareNames(u"a"_s, u"B"_s, ListingOrder::Names::CaseSensitive) > 0);
    }

    void sortsByEachRole_data()
    {
        QTest::addColumn<ListingOrder>("order");
        QTest::addColumn<QStringList>("expected");

        ListingOrder size;
        size.role = ListingOrder::Role::Size;
        QTest::newRow("size") << size << QStringList{u"few"_s, u"many"_s, u"small.png"_s, u"middle.pdf"_s, u"big.txt"_s};

        ListingOrder sizeDescending = size;
        sizeDescending.descending = true;
        QTest::newRow("size, descending") << sizeDescending << QStringList{u"many"_s, u"few"_s, u"big.txt"_s, u"middle.pdf"_s, u"small.png"_s};

        ListingOrder sizeWithoutCounts = size;
        sizeWithoutCounts.foldersFirst = false;
        sizeWithoutCounts.folderSizeIsCount = false;
        QTest::newRow("size, folders not counted") << sizeWithoutCounts << QStringList{u"few"_s, u"many"_s, u"small.png"_s, u"middle.pdf"_s, u"big.txt"_s};

        ListingOrder modified;
        modified.role = ListingOrder::Role::Modified;
        modified.foldersFirst = false;
        QTest::newRow("modified, folders mixed in") << modified << QStringList{u"small.png"_s, u"middle.pdf"_s, u"big.txt"_s, u"few"_s, u"many"_s};

        ListingOrder type;
        type.role = ListingOrder::Role::Type;
        QTest::newRow("type") << type << QStringList{u"few"_s, u"many"_s, u"middle.pdf"_s, u"small.png"_s, u"big.txt"_s};

        ListingOrder nameDescending;
        nameDescending.descending = true;
        QTest::newRow("name, descending") << nameDescending << QStringList{u"many"_s, u"few"_s, u"small.png"_s, u"middle.pdf"_s, u"big.txt"_s};
    }

    void sortsByEachRole()
    {
        QFETCH(ListingOrder, order);
        QFETCH(QStringList, expected);
        QCOMPARE(names(sortedEntries(m_roles.path(), order, false)), expected);
    }

    void hiddenFilesCanGoLast()
    {
        ListingOrder order;
        order.foldersFirst = false;
        QCOMPARE(names(sortedEntries(m_roles.path(), order, true)).constFirst(), u".dot.txt"_s);
        order.hiddenLast = true;
        QCOMPARE(names(sortedEntries(m_roles.path(), order, true)).constLast(), u".dot.txt"_s);
    }

    void withoutDolphinSettingsTheDefaultsApply()
    {
        const ListingOrder order = dolphinListingOrder(homePath(u"project"_s));
        QCOMPARE(order.role, ListingOrder::Role::Name);
        QVERIFY(!order.descending);
        QVERIFY(order.foldersFirst);
        QVERIFY(!order.hiddenLast);
        QVERIFY(!order.hiddenShown);
        QCOMPARE(order.names, ListingOrder::Names::Natural);
        QVERIFY(order.folderSizeIsCount);
    }

    void readsTheSharedSettingsFromTheAttribute()
    {
        QVERIFY(setAttribute(
            globalProperties(),
            "[Dolphin]\nSortRole=type\nSortOrder=1\nSortFoldersFirst=false\nSortHiddenLast=true\nVersion=4\n\n[Settings]\nHiddenFilesShown=true\n"));
        const ListingOrder order = dolphinListingOrder(homePath(u"project"_s));
        QCOMPARE(order.role, ListingOrder::Role::Type);
        QVERIFY(order.descending);
        QVERIFY(!order.foldersFirst);
        QVERIFY(order.hiddenLast);
        QVERIFY(order.hiddenShown);
    }

    void aDirectoryFileWinsOverTheAttribute()
    {
        QVERIFY(setAttribute(globalProperties(), "[Dolphin]\nSortRole=type\n"));
        QVERIFY(writeFile(globalProperties() + u"/.directory"_s, "[Dolphin]\nSortRole=size\n"));
        QCOMPARE(dolphinListingOrder(homePath(u"project"_s)).role, ListingOrder::Role::Size);
    }

    void readsTheGeneralSettings()
    {
        writeDolphinrc("[General]\nSortingChoice=CaseSensitiveSorting\n\n[ContentDisplay]\nDirectorySizeMode=ContentSize\n");
        const ListingOrder order = dolphinListingOrder(homePath(u"project"_s));
        QCOMPARE(order.names, ListingOrder::Names::CaseSensitive);
        QVERIFY(!order.folderSizeIsCount);
    }

    void perFolderSettingsComeFromTheFolder()
    {
        writeDolphinrc("[General]\nGlobalViewProps=false\n");
        QVERIFY(setAttribute(globalProperties(), "[Dolphin]\nSortRole=type\n"));
        QVERIFY(setAttribute(homePath(u"project"_s), "[Dolphin]\nSortRole=modificationtime\n"));
        QCOMPARE(dolphinListingOrder(homePath(u"project"_s)).role, ListingOrder::Role::Modified);
        QCOMPARE(dolphinListingOrder(homePath(u"Downloads"_s)).role, ListingOrder::Role::Modified);
        QVERIFY(QDir().mkpath(homePath(u"other"_s)));
        QCOMPARE(dolphinListingOrder(homePath(u"other"_s)).role, ListingOrder::Role::Type);
        QVERIFY(removexattr(QFile::encodeName(homePath(u"project"_s)).constData(), "user.kde.fm.viewproperties#1") == 0);
    }

    void foldersOutsideHomeUseAHashedLocation()
    {
        writeDolphinrc("[General]\nGlobalViewProps=false\n");
        const QString canonical = QFileInfo(m_dir.path()).canonicalFilePath();
        QString hash = QString::fromLatin1(QCryptographicHash::hash(QUrl::fromLocalFile(canonical).toEncoded(), QCryptographicHash::Sha1).toBase64());
        hash.replace(u'/', u'-');
        const QString storage = homePath(u"data/dolphin/view_properties/local/"_s) + hash;
        QVERIFY(QDir().mkpath(storage));
        QVERIFY(setAttribute(storage, "[Dolphin]\nSortRole=accesstime\n"));
        QCOMPARE(dolphinListingOrder(m_dir.path()).role, ListingOrder::Role::Accessed);
    }

    void downloadsAreNewestFirstByDefault()
    {
        const ListingOrder order = dolphinListingOrder(homePath(u"Downloads"_s));
        QCOMPARE(order.role, ListingOrder::Role::Modified);
        QVERIFY(order.descending);
        QVERIFY(!order.foldersFirst);
        QCOMPARE(dolphinListingOrder(homePath(u"project"_s)).role, ListingOrder::Role::Name);
    }

    void downloadsKeepTheirOwnSettings()
    {
        QVERIFY(setAttribute(homePath(u"Downloads"_s), "[Dolphin]\nSortRole=size\nTimestamp=2026,6,1,0,0,0\n"));
        QCOMPARE(dolphinListingOrder(homePath(u"Downloads"_s)).role, ListingOrder::Role::Size);
        writeDolphinrc("[General]\nViewPropsTimestamp=2026,7,1,0,0,0\n");
        QCOMPARE(dolphinListingOrder(homePath(u"Downloads"_s)).role, ListingOrder::Role::Modified);
        QVERIFY(removexattr(QFile::encodeName(homePath(u"Downloads"_s)).constData(), "user.kde.fm.viewproperties#1") == 0);
    }

    void theListFollowsDolphin()
    {
        QVERIFY(setAttribute(globalProperties(), "[Dolphin]\nSortRole=size\nSortOrder=1\n\n[Settings]\nHiddenFilesShown=true\n"));
        QCOMPARE(names(browsableSiblings(role(u"big.txt"_s))),
                 (QStringList{u"many"_s, u"few"_s, u"big.txt"_s, u"middle.pdf"_s, u"small.png"_s, u".dot.txt"_s}));
    }
};

QTEST_GUILESS_MAIN(ListingTest)

#include "tst_listing.moc"
