#include "fileicon.h"

#include <QGuiApplication>
#include <QIcon>
#include <QPainter>
#include <QQuickWindow>

using namespace Qt::StringLiterals;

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
    render();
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
        render();
    }
}

void FileIcon::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        render();
    }
}

void FileIcon::render()
{
    const QSize size = boundingRect().size().toSize();
    if (size.isEmpty()) {
        m_image = QImage();
    } else {
        const qreal ratio = window() ? window()->effectiveDevicePixelRatio() : qApp->devicePixelRatio();
        const QIcon icon = QIcon::fromTheme(m_name, QIcon::fromTheme(u"unknown"_s));
        m_image = icon.pixmap(size, ratio).toImage();
    }
    update();
}
