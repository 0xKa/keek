#include "archiveinfo.h"

#include "folderlisting.h"

#include <K7Zip>
#include <KArchiveDirectory>
#include <KArchiveFile>
#include <KFormat>
#include <KTar>
#include <KZip>

#include <QIcon>
#include <QMimeDatabase>
#include <QtConcurrentRun>

#include <algorithm>
#include <memory>
#include <vector>

using namespace Qt::StringLiterals;

namespace
{
const QStringList zipTypes = {u"application/zip"_s};
const QStringList sevenZipTypes = {u"application/x-7z-compressed"_s};
const QStringList tarTypes = {
    u"application/x-tar"_s,
    u"application/x-compressed-tar"_s,
    u"application/x-bzip2-compressed-tar"_s,
    u"application/x-xz-compressed-tar"_s,
    u"application/x-lzma-compressed-tar"_s,
    u"application/x-zstd-compressed-tar"_s,
};

std::unique_ptr<KArchive> openArchive(const QString &path)
{
    const QString type = QMimeDatabase().mimeTypeForFile(path).name();
    std::unique_ptr<KArchive> archive;
    if (zipTypes.contains(type)) {
        archive = std::make_unique<KZip>(path);
    } else if (sevenZipTypes.contains(type)) {
        archive = std::make_unique<K7Zip>(path);
    } else if (tarTypes.contains(type)) {
        archive = std::make_unique<KTar>(path, type);
    }
    if (!archive || !archive->open(QIODevice::ReadOnly)) {
        return nullptr;
    }
    return archive;
}

bool isHidden(const QString &name)
{
    return name.startsWith(u'.');
}

void countEntries(const KArchiveDirectory *directory, bool hidden, ArchiveListing &listing)
{
    const QStringList names = directory->entries();
    for (const QString &name : names) {
        const KArchiveEntry *entry = directory->entry(name);
        const bool entryHidden = hidden || isHidden(name);
        if (entry->isDirectory()) {
            listing.folderCount += entryHidden ? 0 : 1;
            countEntries(static_cast<const KArchiveDirectory *>(entry), entryHidden, listing);
        } else {
            listing.fileCount += entryHidden ? 0 : 1;
            listing.bytes += static_cast<const KArchiveFile *>(entry)->size();
        }
    }
}

QList<ArchiveEntry> visibleEntries(const KArchiveDirectory *directory)
{
    struct SortableEntry {
        ArchiveEntry entry;
        QCollatorSortKey key;
    };

    const QCollator &collator = cachedNaturalCollator();
    const QStringList names = directory->entries();
    std::vector<SortableEntry> sortable;
    sortable.reserve(static_cast<size_t>(names.size()));
    for (const QString &name : names) {
        if (!isHidden(name)) {
            sortable.push_back({{name, directory->entry(name)->isDirectory()}, collator.sortKey(name)});
        }
    }
    std::sort(sortable.begin(), sortable.end(), [](const SortableEntry &a, const SortableEntry &b) {
        if (a.entry.folder != b.entry.folder) {
            return a.entry.folder;
        }
        const int order = a.key.compare(b.key);
        return order != 0 ? order < 0 : a.entry.name < b.entry.name;
    });

    QList<ArchiveEntry> entries;
    entries.reserve(static_cast<qsizetype>(sortable.size()));
    for (SortableEntry &item : sortable) {
        entries.append(std::move(item.entry));
    }
    return entries;
}

QString entryIconName(const ArchiveEntry &entry, const QMimeDatabase &mimeDatabase)
{
    if (entry.folder) {
        return u"folder"_s;
    }
    const QMimeType type = mimeDatabase.mimeTypeForFile(entry.name, QMimeDatabase::MatchExtension);
    return QIcon::hasThemeIcon(type.iconName()) ? type.iconName() : type.genericIconName();
}
}

bool isListableArchive(const QMimeType &type)
{
    const QString name = type.name();
    return zipTypes.contains(name) || sevenZipTypes.contains(name) || tarTypes.contains(name);
}

ArchiveListing listArchive(const QString &path)
{
    ArchiveListing listing;
    const std::unique_ptr<KArchive> archive = openArchive(path);
    if (!archive) {
        return listing;
    }
    listing.opened = true;

    const KArchiveDirectory *top = archive->directory();
    countEntries(top, false, listing);
    listing.entries = visibleEntries(top);
    if (listing.entries.size() == 1 && listing.entries.constFirst().folder) {
        listing.root = listing.entries.constFirst().name;
        listing.entries = visibleEntries(static_cast<const KArchiveDirectory *>(top->entry(listing.root)));
    }
    return listing;
}

ArchiveInfo::ArchiveInfo(QObject *parent)
    : QObject(parent)
{
    updateCachedListing();
    connect(&m_watcher, &QFutureWatcher<ArchiveListing>::finished, this, [this] {
        if (m_watcher.isCanceled() || m_watcher.future().resultCount() == 0) {
            return;
        }
        m_listing = m_watcher.result();
        m_loading = false;
        updateCachedListing();
        Q_EMIT listingChanged();
    });
}

ArchiveInfo::~ArchiveInfo()
{
    stopLoading();
}

QUrl ArchiveInfo::source() const
{
    return m_source;
}

void ArchiveInfo::setSource(const QUrl &source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    Q_EMIT sourceChanged();
    load();
}

int ArchiveInfo::maximumEntries() const
{
    return m_maximumEntries;
}

void ArchiveInfo::setMaximumEntries(int count)
{
    if (m_maximumEntries == count) {
        return;
    }
    m_maximumEntries = count;
    updateCachedListing();
    Q_EMIT maximumEntriesChanged();
    Q_EMIT listingChanged();
}

bool ArchiveInfo::isLoading() const
{
    return m_loading;
}

bool ArchiveInfo::hasFailed() const
{
    return !m_loading && !m_source.isEmpty() && !m_listing.opened;
}

int ArchiveInfo::fileCount() const
{
    return m_listing.fileCount;
}

int ArchiveInfo::folderCount() const
{
    return m_listing.folderCount;
}

QString ArchiveInfo::unpackedSize() const
{
    return m_unpackedSize;
}

QString ArchiveInfo::root() const
{
    return m_listing.root;
}

QVariantList ArchiveInfo::entries() const
{
    return m_entries;
}

int ArchiveInfo::moreEntries() const
{
    return static_cast<int>(std::max<qsizetype>(0, m_listing.entries.size() - std::max(0, m_maximumEntries)));
}

void ArchiveInfo::updateCachedListing()
{
    m_unpackedSize = KFormat().formatByteSize(static_cast<double>(m_listing.bytes));
    m_entries.clear();
    const qsizetype count = std::min<qsizetype>(m_listing.entries.size(), std::max(0, m_maximumEntries));
    if (count == 0) {
        return;
    }
    const QMimeDatabase mimeDatabase;
    m_entries.reserve(count);
    for (qsizetype i = 0; i < count; ++i) {
        const ArchiveEntry &entry = m_listing.entries.at(i);
        m_entries.append(QVariantMap{{u"name"_s, entry.name}, {u"iconName"_s, entryIconName(entry, mimeDatabase)}, {u"folder"_s, entry.folder}});
    }
}

void ArchiveInfo::load()
{
    stopLoading();
    m_listing = {};
    updateCachedListing();
    const QString path = m_source.toLocalFile();
    m_loading = !path.isEmpty();
    if (m_loading) {
        m_watcher.setFuture(QtConcurrent::run(listArchive, path));
    }
    Q_EMIT listingChanged();
}

void ArchiveInfo::stopLoading()
{
    m_watcher.cancel();
    m_watcher.setFuture({});
}
