#pragma once

#include <QFutureWatcher>
#include <QMimeType>
#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

struct ArchiveEntry {
    QString name;
    bool folder = false;
};

struct ArchiveListing {
    bool opened = false;
    int fileCount = 0;
    int folderCount = 0;
    qint64 bytes = 0;
    QString root;
    QList<ArchiveEntry> entries;
};

bool isListableArchive(const QMimeType &type);
ArchiveListing listArchive(const QString &path);

class ArchiveInfo : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(int maximumEntries READ maximumEntries WRITE setMaximumEntries NOTIFY maximumEntriesChanged FINAL)
    Q_PROPERTY(bool loading READ isLoading NOTIFY listingChanged FINAL)
    Q_PROPERTY(bool failed READ hasFailed NOTIFY listingChanged FINAL)
    Q_PROPERTY(int fileCount READ fileCount NOTIFY listingChanged FINAL)
    Q_PROPERTY(int folderCount READ folderCount NOTIFY listingChanged FINAL)
    Q_PROPERTY(QString unpackedSize READ unpackedSize NOTIFY listingChanged FINAL)
    Q_PROPERTY(QString root READ root NOTIFY listingChanged FINAL)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY listingChanged FINAL)
    Q_PROPERTY(int moreEntries READ moreEntries NOTIFY listingChanged FINAL)

public:
    explicit ArchiveInfo(QObject *parent = nullptr);
    ~ArchiveInfo() override;

    QUrl source() const;
    void setSource(const QUrl &source);
    int maximumEntries() const;
    void setMaximumEntries(int count);

    bool isLoading() const;
    bool hasFailed() const;
    int fileCount() const;
    int folderCount() const;
    QString unpackedSize() const;
    QString root() const;
    QVariantList entries() const;
    int moreEntries() const;

Q_SIGNALS:
    void sourceChanged();
    void maximumEntriesChanged();
    void listingChanged();

private:
    void load();
    void stopLoading();
    void updateCachedListing();

    QUrl m_source;
    int m_maximumEntries = 8;
    bool m_loading = false;
    ArchiveListing m_listing;
    QString m_unpackedSize;
    QVariantList m_entries;
    QFutureWatcher<ArchiveListing> m_watcher;
};
