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
    QList<ArchiveEntry> entries;
    const QStringList names = directory->entries();
    for (const QString &name : names) {
        if (!isHidden(name)) {
            entries.append({name, directory->entry(name)->isDirectory()});
        }
    }
    const QCollator collator = naturalCollator();
    std::sort(entries.begin(), entries.end(), [&collator](const ArchiveEntry &a, const ArchiveEntry &b) {
        if (a.folder != b.folder) {
            return a.folder;
        }
        const int order = collator.compare(a.name, b.name);
        return order != 0 ? order < 0 : a.name < b.name;
    });
    return entries;
}

QString entryIconName(const ArchiveEntry &entry)
{
    if (entry.folder) {
        return u"folder"_s;
    }
    const QMimeType type = QMimeDatabase().mimeTypeForFile(entry.name, QMimeDatabase::MatchExtension);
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
    connect(&m_watcher, &QFutureWatcher<ArchiveListing>::finished, this, [this] {
        if (m_watcher.isCanceled() || m_watcher.future().resultCount() == 0) {
            return;
        }
        m_listing = m_watcher.result();
        m_loading = false;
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
    return KFormat().formatByteSize(static_cast<double>(m_listing.bytes));
}

QString ArchiveInfo::root() const
{
    return m_listing.root;
}

QVariantList ArchiveInfo::entries() const
{
    QVariantList entries;
    const qsizetype count = std::min<qsizetype>(m_listing.entries.size(), std::max(0, m_maximumEntries));
    for (qsizetype i = 0; i < count; ++i) {
        const ArchiveEntry &entry = m_listing.entries.at(i);
        entries.append(QVariantMap{{u"name"_s, entry.name}, {u"iconName"_s, entryIconName(entry)}, {u"folder"_s, entry.folder}});
    }
    return entries;
}

int ArchiveInfo::moreEntries() const
{
    return static_cast<int>(std::max<qsizetype>(0, m_listing.entries.size() - std::max(0, m_maximumEntries)));
}

void ArchiveInfo::load()
{
    stopLoading();
    m_listing = {};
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
