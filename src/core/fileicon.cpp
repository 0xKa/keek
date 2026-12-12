#include "fileicon.h"

#include <QGuiApplication>
#include <QHash>
#include <QIcon>
#include <QPainter>
#include <QQuickWindow>
#include <QStringList>

#include <cmath>

using namespace Qt::StringLiterals;

namespace
{
constexpr qsizetype iconCacheCapacity = 64;

QImage renderedIcon(const QString &name, QSize size, qreal ratio)
{
    static QHash<QString, QImage> cache;
    static QStringList order;

    const QString key = u"%1|%2|%3x%4@%5"_s.arg(QIcon::themeName(), name).arg(size.width()).arg(size.height()).arg(static_cast<int>(std::lround(ratio * 100)));
    if (const auto it = cache.constFind(key); it != cache.constEnd()) {
        return it.value();
    }
    const QIcon icon = QIcon::fromTheme(name, QIcon::fromTheme(u"unknown"_s));
    const QImage image = icon.pixmap(size, ratio).toImage();
    if (order.size() >= iconCacheCapacity) {
        cache.remove(order.takeFirst());
    }
    order.append(key);
    cache.insert(key, image);
    return image;
}
}

FileIcon::FileIcon(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
}

QString FileIcon::name() const
{
    return m_name;
}

void FileIcon::setName(const QString &name)
{
    if (m_name == name) {
        return;
    }
    m_name = name;
    Q_EMIT nameChanged();
    polish();
}

void FileIcon::paint(QPainter *painter)
{
    if (m_image.isNull()) {
        return;
    }
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(boundingRect(), m_image);
}

void FileIcon::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        polish();
    }
}

void FileIcon::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        polish();
    }
}

void FileIcon::updatePolish()
{
    render();
}

void FileIcon::render()
{
    const QSize size = boundingRect().size().toSize();
    if (size.isEmpty() || m_name.isEmpty()) {
        m_image = QImage();
    } else {
        const qreal ratio = window() ? window()->effectiveDevicePixelRatio() : qApp->devicePixelRatio();
        m_image = renderedIcon(m_name, size, ratio);
    }
    update();
}
