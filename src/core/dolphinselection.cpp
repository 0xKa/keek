#include "dolphinselection.h"

#include "logging.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace Qt::StringLiterals;

namespace
{
const QString windowPath = u"/dolphin/Dolphin_1"_s;
const QString windowInterface = u"org.kde.dolphin.MainWindow"_s;
const QString servicePrefix = u"org.kde.dolphin-"_s;
}

DolphinSelection *DolphinSelection::select(const QString &file, QObject *parent)
{
    auto *selection = new DolphinSelection(file, parent);
    selection->start();
    return selection;
}

DolphinSelection::DolphinSelection(const QString &file, QObject *parent)
    : QObject(parent)
    , m_url(QUrl::fromLocalFile(file))
{
}

void DolphinSelection::start()
{
    const QDBusMessage call = QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s, u"org.freedesktop.DBus"_s, u"ListNames"_s);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QStringList> reply = *watcher;
        const QStringList names = reply.isError() ? QStringList() : reply.value();
        for (const QString &name : names) {
            if (name.startsWith(servicePrefix)) {
                m_services.append(name);
            }
        }
        m_services.sort();
        askNext();
    });
}

void DolphinSelection::askNext()
{
    if (m_next >= m_services.size()) {
        qCInfo(lcKeek).noquote() << "no Dolphin window shows" << m_url.toLocalFile();
        finish(false);
        return;
    }
    const QString service = m_services.at(m_next++);
    QDBusMessage call = QDBusMessage::createMethodCall(service, windowPath, windowInterface, u"isItemVisibleInAnyView"_s);
    call << m_url.toString(QUrl::FullyEncoded);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, service] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        if (reply.isError() || !reply.value()) {
            askNext();
            return;
        }
        QDBusMessage open = QDBusMessage::createMethodCall(service, windowPath, windowInterface, u"openFiles"_s);
        open << QStringList{m_url.toString(QUrl::FullyEncoded)} << false;
        QDBusConnection::sessionBus().call(open, QDBus::NoBlock);
        qCInfo(lcKeek).noquote() << "select in Dolphin" << m_url.toLocalFile() << "via" << service;
        finish(true);
    });
}

void DolphinSelection::finish(bool selected)
{
    Q_EMIT finished(selected);
    deleteLater();
}
