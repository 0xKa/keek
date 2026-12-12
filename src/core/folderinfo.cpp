#include "folderinfo.h"

#include "dolphinviewsettings.h"
#include "folderlisting.h"

#include <KFileItem>
#include <KFormat>

#include <QDirListing>
#include <QElapsedTimer>
#include <QPromise>
#include <QtConcurrentRun>

using namespace Qt::StringLiterals;

namespace
{
constexpr qint64 progressIntervalMs = 200;
constexpr quint32 checkMask = 127;

void countFolder(QPromise<FolderTotals> &promise, const QString &folder)
{
    using Flag = QDirListing::IteratorFlag;
    FolderTotals totals;
    QElapsedTimer sinceReport;
    sinceReport.start();
    quint32 seen = 0;

    for (const QDirListing::DirEntry &entry : QDirListing(folder, Flag::Recursive | Flag::IncludeHidden | Flag::ExcludeOther)) {
        if ((++seen & checkMask) == 0) {
            if (promise.isCanceled()) {
                return;
            }
            if (sinceReport.elapsed() >= progressIntervalMs) {
                promise.addResult(totals);
                sinceReport.restart();
            }
        }
        if (!entry.isSymLink() && entry.isFile()) {
            totals.bytes += entry.size();
        }
    }
    if (promise.isCanceled()) {
        return;
    }
    totals.complete = true;
    promise.addResult(totals);
}
}

FolderInfo::FolderInfo(QObject *parent)
    : QObject(parent)
{
    updateTotalSize();
    connect(&m_watcher, &QFutureWatcher<FolderTotals>::resultReadyAt, this, [this](int index) {
        m_totals = m_watcher.resultAt(index);
        updateTotalSize();
        Q_EMIT totalsChanged();
    });
}

FolderInfo::~FolderInfo()
{
    stopCounting();
}

void FolderInfo::classBegin()
{
    m_complete = false;
}

void FolderInfo::componentComplete()
{
    m_complete = true;
    load();
}

QUrl FolderInfo::source() const
{
    return m_source;
}

void FolderInfo::setSource(const QUrl &source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    if (m_complete) {
        load();
    }
}

int FolderInfo::maximumEntries() const
{
    return m_maximumEntries;
}

void FolderInfo::setMaximumEntries(int count)
{
    if (m_maximumEntries == count) {
        return;
    }
    m_maximumEntries = count;
    if (m_complete && !m_source.isEmpty()) {
        load();
    }
}

int FolderInfo::fileCount() const
{
    return m_fileCount;
}

int FolderInfo::folderCount() const
{
    return m_folderCount;
}

QVariantList FolderInfo::entries() const
{
    return m_entries;
}

QString FolderInfo::totalSize() const
{
    return m_totalSize;
}

bool FolderInfo::isCounting() const
{
    return !m_totals.complete;
}

void FolderInfo::updateTotalSize()
{
    m_totalSize = KFormat().formatByteSize(static_cast<double>(m_totals.bytes));
}

void FolderInfo::load()
{
    stopCounting();
    m_fileCount = 0;
    m_folderCount = 0;
    m_entries.clear();
    m_totals = {};

    const QString folder = m_source.toLocalFile();
    m_totals.complete = folder.isEmpty();
    updateTotalSize();

    if (!folder.isEmpty()) {
        const FolderTopEntries listing = topFolderEntries(folder, dolphinListingOrder(folder), false, m_maximumEntries);
        m_fileCount = listing.fileCount;
        m_folderCount = listing.folderCount;
        m_entries.reserve(listing.entries.size());
        for (const FolderEntry &entry : listing.entries) {
            const KFileItem item(QUrl::fromLocalFile(entry.path));
            m_entries.append(QVariantMap{{u"name"_s, entry.name}, {u"iconName"_s, item.iconName()}, {u"folder"_s, entry.folder}});
        }
        startCounting(folder);
    }

    Q_EMIT sourceChanged();
    Q_EMIT totalsChanged();
}

void FolderInfo::startCounting(const QString &folder)
{
    m_watcher.setFuture(QtConcurrent::run(countFolder, folder));
}

void FolderInfo::stopCounting()
{
    m_watcher.cancel();
    m_watcher.setFuture({});
}
