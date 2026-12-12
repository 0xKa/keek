#pragma once

#include <QCollator>
#include <QFileInfoList>
#include <QString>
#include <QStringList>

struct ListingOrder {
    enum class Role {
        Name,
        Size,
        Modified,
        Created,
        Accessed,
        Type,
    };
    enum class Names {
        Natural,
        CaseInsensitive,
        CaseSensitive,
    };

    Role role = Role::Name;
    bool descending = false;
    bool foldersFirst = true;
    bool hiddenLast = false;
    bool hiddenShown = false;
    bool folderSizeIsCount = true;
    Names names = Names::Natural;
};

struct FolderEntry {
    QString path;
    QString name;
    bool folder = false;
};

struct FolderTopEntries {
    int fileCount = 0;
    int folderCount = 0;
    QList<FolderEntry> entries;
};

QCollator naturalCollator();
const QCollator &cachedNaturalCollator();
int compareNames(const QString &a, const QString &b, ListingOrder::Names names);
QFileInfoList sortedEntries(const QString &folder, const ListingOrder &order, bool includeHidden);
FolderTopEntries topFolderEntries(const QString &folder, const ListingOrder &order, bool includeHidden, int maximumEntries);
QStringList browsableSiblings(const QString &path, const ListingOrder &order);
QStringList browsableSiblings(const QString &path);
