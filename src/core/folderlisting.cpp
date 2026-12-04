#include "folderlisting.h"

#include "dolphinviewsettings.h"

#include <QCollator>
#include <QDir>
#include <QMimeDatabase>

#include <algorithm>

namespace
{
struct Entry {
    QFileInfo info;
    QString name;
    bool folder = false;
    bool hidden = false;
    qint64 number = 0;
    QString type;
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
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System;
    if (includeHidden) {
        filters |= QDir::Hidden;
    }
    return QDir(folder).entryList(filters, QDir::NoSort).size();
}

qint64 numberFor(const QFileInfo &info, const ListingOrder &order)
{
    switch (order.role) {
    case ListingOrder::Role::Size:
        if (info.isDir()) {
            return order.folderSizeIsCount ? countEntries(info.absoluteFilePath(), order.hiddenShown) : 0;
        }
        return info.size();
    case ListingOrder::Role::Modified:
        return seconds(info.lastModified());
    case ListingOrder::Role::Created:
        return seconds(info.birthTime());
    case ListingOrder::Role::Accessed:
        return seconds(info.lastRead());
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

int compareEntries(const Entry &a, const Entry &b, const ListingOrder &order)
{
    int result = order.role == ListingOrder::Role::Type ? QString::compare(a.type, b.type) : compareNumbers(a.number, b.number);
    if (result == 0) {
        result = compareNames(a.name, b.name, order.names);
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

int compareNames(const QString &a, const QString &b, ListingOrder::Names names)
{
    if (names != ListingOrder::Names::Natural) {
        const Qt::CaseSensitivity sensitivity = names == ListingOrder::Names::CaseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
        const int result = QString::compare(a, b, sensitivity);
        return result != 0 || sensitivity == Qt::CaseSensitive ? result : QString::compare(a, b, Qt::CaseSensitive);
    }

    static const QCollator collator = naturalCollator();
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
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System;
    if (includeHidden) {
        filters |= QDir::Hidden;
    }
    const QFileInfoList infos = QDir(folder).entryInfoList(filters, QDir::NoSort);

    const QMimeDatabase mimeDatabase;
    std::vector<Entry> entries;
    entries.reserve(infos.size());
    for (const QFileInfo &info : infos) {
        Entry entry{info, info.fileName(), info.isDir(), info.isHidden(), numberFor(info, order), {}};
        if (order.role == ListingOrder::Role::Type) {
            entry.type = mimeDatabase.mimeTypeForFile(info).comment();
        }
        entries.push_back(std::move(entry));
    }
    std::stable_sort(entries.begin(), entries.end(), [&order](const Entry &a, const Entry &b) {
        return lessThan(a, b, order);
    });

    QFileInfoList sorted;
    sorted.reserve(entries.size());
    for (const Entry &entry : entries) {
        sorted.append(entry.info);
    }
    return sorted;
}

QStringList browsableSiblings(const QString &path, const ListingOrder &order)
{
    const QFileInfo file(path);
    if (!file.exists() || file.isRoot()) {
        return {path};
    }

    const QFileInfoList entries = sortedEntries(file.absolutePath(), order, order.hiddenShown || file.isHidden());
    QStringList paths;
    paths.reserve(entries.size());
    for (const QFileInfo &entry : entries) {
        paths.append(entry.absoluteFilePath());
    }
    if (!paths.contains(path)) {
        return {path};
    }
    return paths;
}

QStringList browsableSiblings(const QString &path)
{
    return browsableSiblings(path, dolphinListingOrder(QFileInfo(path).absolutePath()));
}
