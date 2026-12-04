#include "dolphinviewsettings.h"

#include <KConfig>
#include <KConfigGroup>

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>

#include <memory>

#include <sys/xattr.h>

using namespace Qt::StringLiterals;

namespace
{
constexpr char attributeName[] = "user.kde.fm.viewproperties#1";

QString propertiesDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/dolphin/view_properties/"_s;
}

QByteArray readAttribute(const QString &path)
{
    const QByteArray encodedPath = QFile::encodeName(path);
    const ssize_t size = getxattr(encodedPath.constData(), attributeName, nullptr, 0);
    if (size <= 0) {
        return {};
    }
    QByteArray value(size, Qt::Uninitialized);
    const ssize_t read = getxattr(encodedPath.constData(), attributeName, value.data(), value.size());
    if (read <= 0) {
        return {};
    }
    value.truncate(read);
    return value;
}

std::unique_ptr<KConfig> storedProperties(const QString &storage)
{
    const QString file = storage + u"/.directory"_s;
    if (QFileInfo::exists(file)) {
        auto config = std::make_unique<KConfig>(file, KConfig::SimpleConfig);
        if (config->hasGroup(u"Dolphin"_s) || config->hasGroup(u"Settings"_s)) {
            return config;
        }
    }
    const QByteArray value = readAttribute(storage);
    if (value.isEmpty()) {
        return nullptr;
    }
    auto buffer = std::make_shared<QBuffer>();
    buffer->setData(value);
    if (!buffer->open(QIODevice::ReadOnly)) {
        return nullptr;
    }
    return std::make_unique<KConfig>(buffer, KConfig::SimpleConfig);
}

QString canonical(const QString &path)
{
    const QString resolved = QFileInfo(path).canonicalFilePath();
    return resolved.isEmpty() ? QDir::cleanPath(path) : resolved;
}

QString folderStorage(const QString &folder)
{
    const QString path = canonical(folder);
    bool elsewhere = !path.startsWith(QDir::homePath());
    if (!elsewhere) {
        const QFileInfo directory(path);
        const QFileInfo file(path + u"/.directory"_s);
        elsewhere = !directory.isWritable() || (directory.size() > 0 && file.exists() && !(file.isReadable() && file.isWritable()));
    }
    if (!elsewhere) {
        return path;
    }
    QString hash = QString::fromLatin1(QCryptographicHash::hash(QUrl::fromLocalFile(path).toEncoded(), QCryptographicHash::Sha1).toBase64());
    hash.replace(u'/', u'-');
    return propertiesDirectory() + u"local/"_s + hash;
}

ListingOrder::Role roleFor(const QString &name)
{
    if (name == "size"_L1) {
        return ListingOrder::Role::Size;
    }
    if (name == "modificationtime"_L1 || name == "date"_L1) {
        return ListingOrder::Role::Modified;
    }
    if (name == "creationtime"_L1) {
        return ListingOrder::Role::Created;
    }
    if (name == "accesstime"_L1) {
        return ListingOrder::Role::Accessed;
    }
    if (name == "type"_L1) {
        return ListingOrder::Role::Type;
    }
    return ListingOrder::Role::Name;
}

ListingOrder::Names namesFor(const QString &choice)
{
    if (choice.compare("CaseInsensitiveSorting"_L1, Qt::CaseInsensitive) == 0 || choice == "1"_L1) {
        return ListingOrder::Names::CaseInsensitive;
    }
    if (choice.compare("CaseSensitiveSorting"_L1, Qt::CaseInsensitive) == 0 || choice == "2"_L1) {
        return ListingOrder::Names::CaseSensitive;
    }
    return ListingOrder::Names::Natural;
}

void readProperties(const KConfig *properties, ListingOrder &order)
{
    if (!properties) {
        return;
    }
    const KConfigGroup dolphin = properties->group(u"Dolphin"_s);
    order.role = roleFor(dolphin.readEntry("SortRole", u"text"_s));
    order.descending = dolphin.readEntry("SortOrder", 0) == Qt::DescendingOrder;
    order.foldersFirst = dolphin.readEntry("SortFoldersFirst", true);
    order.hiddenLast = dolphin.readEntry("SortHiddenLast", false);
    order.hiddenShown = properties->group(u"Settings"_s).readEntry("HiddenFilesShown", false);
}

void applyDownloadsStyle(ListingOrder &order)
{
    order.role = ListingOrder::Role::Modified;
    order.descending = true;
    order.foldersFirst = false;
}
}

ListingOrder dolphinListingOrder(const QString &folder)
{
    const KConfig dolphinrc(u"dolphinrc"_s, KConfig::SimpleConfig);
    const KConfigGroup general = dolphinrc.group(u"General"_s);
    const bool global = general.readEntry("GlobalViewProps", true);
    const QString downloadsFolder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    const bool downloads = !downloadsFolder.isEmpty() && QDir::cleanPath(folder) == QDir::cleanPath(downloadsFolder);

    std::unique_ptr<KConfig> properties;
    bool stored = false;
    if (!global || downloads) {
        properties = storedProperties(folderStorage(folder));
        stored = properties != nullptr;
    }
    if (!properties) {
        properties = storedProperties(propertiesDirectory() + u"global"_s);
    }

    ListingOrder order;
    order.names = namesFor(general.readEntry("SortingChoice", QString()));
    order.folderSizeIsCount =
        dolphinrc.group(u"ContentDisplay"_s).readEntry("DirectorySizeMode", u"ContentCount"_s).compare("ContentCount"_L1, Qt::CaseInsensitive) == 0;
    readProperties(properties.get(), order);

    if (downloads) {
        const QDateTime changed = properties ? properties->group(u"Dolphin"_s).readEntry("Timestamp", QDateTime()) : QDateTime();
        const QDateTime validSince = general.readEntry("ViewPropsTimestamp", QDateTime());
        if (!stored || (validSince.isValid() && changed < validSince)) {
            applyDownloadsStyle(order);
        }
    }
    return order;
}
