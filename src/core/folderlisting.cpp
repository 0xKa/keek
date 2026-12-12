#include "folderlisting.h"

#include "dolphinviewsettings.h"

#include <QCollator>
#include <QDir>
#include <QDirListing>
#include <QMimeDatabase>
#include <QTimeZone>

#include <algorithm>
#include <optional>
#include <vector>

namespace
{
struct Entry {
    QString path;
    QString name;
    bool folder = false;
    bool hidden = false;
    qint64 number = 0;
    QString type;
    qsizetype separator = -1;
    std::optional<QCollatorSortKey> baseKey;
};

qsizetype extensionSeparator(QStringView text)
{
    for (qsizetype i = text.size() - 1; i > 0; --i) {
        if (text.at(i).isSpace()) {
            return -1;
        }
        if (text.at(i) != u'.') {
            continue;
        }
        if (text.at(i - 1).isDigit() && i + 1 < text.size() && text.at(i + 1).isDigit()) {
            continue;
        }
        return i;
    }
    return -1;
}

qint64 seconds(const QDateTime &time)
{
    return time.isValid() ? time.toSecsSinceEpoch() : -1;
}

qint64 countEntries(const QString &folder, bool includeHidden)
{
    using Flag = QDirListing::IteratorFlag;
    QDirListing::IteratorFlags flags = Flag::IncludeBrokenSymlinks;
    if (includeHidden) {
        flags |= Flag::IncludeHidden;
    }
    qint64 count = 0;
    for (const QDirListing::DirEntry &entry : QDirListing(folder, flags)) {
        Q_UNUSED(entry);
        ++count;
    }
    return count;
}

qint64 numberFor(const QDirListing::DirEntry &entry, bool isFolder, const ListingOrder &order)
{
    switch (order.role) {
    case ListingOrder::Role::Size:
        if (isFolder) {
            return order.folderSizeIsCount ? countEntries(entry.filePath(), order.hiddenShown) : 0;
        }
        return entry.size();
    case ListingOrder::Role::Modified:
        return seconds(entry.lastModified(QTimeZone::UTC));
    case ListingOrder::Role::Created:
        return seconds(entry.birthTime(QTimeZone::UTC));
    case ListingOrder::Role::Accessed:
        return seconds(entry.lastRead(QTimeZone::UTC));
    case ListingOrder::Role::Name:
    case ListingOrder::Role::Type:
        return 0;
    }
    return 0;
}

int compareNumbers(qint64 a, qint64 b)
{
    return a < b ? -1 : a > b ? 1 : 0;
}

int compareEntryNames(const Entry &a, const Entry &b, ListingOrder::Names names)
{
    if (a.baseKey && b.baseKey) {
        const int result = a.baseKey->compare(*b.baseKey);
        if (result != 0 || (a.separator < 0 && b.separator < 0)) {
            return result;
        }
        const QStringView extA = a.separator < 0 ? QStringView() : QStringView(a.name).mid(a.separator);
        const QStringView extB = b.separator < 0 ? QStringView() : QStringView(b.name).mid(b.separator);
        return cachedNaturalCollator().compare(extA, extB);
    }
    return compareNames(a.name, b.name, names);
}

int compareEntries(const Entry &a, const Entry &b, const ListingOrder &order)
{
    int result = order.role == ListingOrder::Role::Type ? QString::compare(a.type, b.type) : compareNumbers(a.number, b.number);
    if (result == 0) {
        result = compareEntryNames(a, b, order.names);
    }
    if (result == 0) {
        result = QString::compare(a.name, b.name, Qt::CaseSensitive);
    }
    return result;
}

bool lessThan(const Entry &a, const Entry &b, const ListingOrder &order)
{
    if (order.hiddenLast && a.hidden != b.hidden) {
        return !a.hidden;
    }
    const bool foldersFirst = order.foldersFirst || (order.role == ListingOrder::Role::Size && order.folderSizeIsCount);
    if (foldersFirst && a.folder != b.folder) {
        return a.folder;
    }
    const int result = compareEntries(a, b, order);
    return order.descending ? result > 0 : result < 0;
}

std::vector<Entry> readEntries(const QString &folder, const ListingOrder &order, bool includeHidden, int *fileCount = nullptr, int *folderCount = nullptr)
{
    using Flag = QDirListing::IteratorFlag;
    QDirListing::IteratorFlags flags = Flag::IncludeBrokenSymlinks;
    if (includeHidden) {
        flags |= Flag::IncludeHidden;
    }

    const bool precomputeKeys = order.role == ListingOrder::Role::Name && order.names == ListingOrder::Names::Natural;
    const QCollator *collator = precomputeKeys ? &cachedNaturalCollator() : nullptr;
    std::optional<QMimeDatabase> mimeDatabase;
    if (order.role == ListingOrder::Role::Type) {
        mimeDatabase.emplace();
    }

    std::vector<Entry> entries;
    for (const QDirListing::DirEntry &dirEntry : QDirListing(folder, flags)) {
        const bool isFolder = dirEntry.isDir();
        if (fileCount && folderCount) {
            if (isFolder) {
                ++(*folderCount);
            } else {
                ++(*fileCount);
            }
        }
        Entry entry;
        entry.path = dirEntry.filePath();
        entry.name = dirEntry.fileName();
        entry.folder = isFolder;
        entry.hidden = dirEntry.isHidden();
        entry.number = numberFor(dirEntry, isFolder, order);
        if (mimeDatabase) {
            entry.type = mimeDatabase->mimeTypeForFile(dirEntry.fileInfo()).comment();
        }
        if (collator) {
            entry.separator = extensionSeparator(entry.name);
            entry.baseKey = collator->sortKey(entry.separator < 0 ? entry.name : entry.name.left(entry.separator));
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}
}

QCollator naturalCollator()
{
    QLocale locale;
    if (locale.language() == QLocale::C) {
        locale = QLocale(QLocale::English);
    }
    QCollator collator(locale);
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    return collator;
}

const QCollator &cachedNaturalCollator()
{
    thread_local const QCollator collator = naturalCollator();
    return collator;
}

int compareNames(const QString &a, const QString &b, ListingOrder::Names names)
{
    if (names != ListingOrder::Names::Natural) {
        const Qt::CaseSensitivity sensitivity = names == ListingOrder::Names::CaseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
        const int result = QString::compare(a, b, sensitivity);
        return result != 0 || sensitivity == Qt::CaseSensitive ? result : QString::compare(a, b, Qt::CaseSensitive);
    }

    const QCollator &collator = cachedNaturalCollator();
    const qsizetype separatorA = extensionSeparator(a);
    const qsizetype separatorB = extensionSeparator(b);
    const qsizetype baseA = separatorA < 0 ? a.size() : separatorA;
    const qsizetype baseB = separatorB < 0 ? b.size() : separatorB;
    const int result = collator.compare(QStringView(a).left(baseA), QStringView(b).left(baseB));
    if (result != 0 || (separatorA < 0 && separatorB < 0)) {
        return result;
    }
    return collator.compare(QStringView(a).mid(baseA), QStringView(b).mid(baseB));
}

QFileInfoList sortedEntries(const QString &folder, const ListingOrder &order, bool includeHidden)
{
    std::vector<Entry> entries = readEntries(folder, order, includeHidden);
    std::sort(entries.begin(), entries.end(), [&order](const Entry &a, const Entry &b) {
        return lessThan(a, b, order);
    });

    QFileInfoList sorted;
    sorted.reserve(entries.size());
    for (const Entry &entry : entries) {
        sorted.append(QFileInfo(entry.path));
    }
    return sorted;
}

FolderTopEntries topFolderEntries(const QString &folder, const ListingOrder &order, bool includeHidden, int maximumEntries)
{
    FolderTopEntries result;
    std::vector<Entry> entries = readEntries(folder, order, includeHidden, &result.fileCount, &result.folderCount);
    const size_t limit = std::min(entries.size(), static_cast<size_t>(std::max(0, maximumEntries)));
    std::partial_sort(entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(limit), entries.end(), [&order](const Entry &a, const Entry &b) {
        return lessThan(a, b, order);
    });

    result.entries.reserve(static_cast<qsizetype>(limit));
    for (size_t i = 0; i < limit; ++i) {
        result.entries.append({std::move(entries[i].path), std::move(entries[i].name), entries[i].folder});
    }
    return result;
}

QStringList browsableSiblings(const QString &path, const ListingOrder &order)
{
    const QFileInfo file(path);
    if (!file.exists() || file.isRoot()) {
        return {path};
    }

    std::vector<Entry> entries = readEntries(file.absolutePath(), order, order.hiddenShown || file.isHidden());
    std::sort(entries.begin(), entries.end(), [&order](const Entry &a, const Entry &b) {
        return lessThan(a, b, order);
    });

    QStringList paths;
    paths.reserve(static_cast<qsizetype>(entries.size()));
    bool found = false;
    for (Entry &entry : entries) {
        if (!found && entry.path == path) {
            found = true;
        }
        paths.append(std::move(entry.path));
    }
    if (!found) {
        return {path};
    }
    return paths;
}

QStringList browsableSiblings(const QString &path)
{
    return browsableSiblings(path, dolphinListingOrder(QFileInfo(path).absolutePath()));
}
