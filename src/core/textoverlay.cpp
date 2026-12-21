#include "textoverlay.h"

#include <QAbstractTextDocumentLayout>
#include <QGuiApplication>
#include <QPainter>
#include <QQuickWindow>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextTable>

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
int firstVisibleLine(const QTextLayout *layout, qreal blockTop, qreal visibleTop)
{
    int low = 0;
    int high = layout->lineCount();
    while (low < high) {
        const int mid = low + (high - low) / 2;
        const QTextLine line = layout->lineAt(mid);
        if (blockTop + line.y() + line.height() < visibleTop) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}
}

TextOverlay::TextOverlay(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    connect(this, &QQuickItem::visibleChanged, this, &QQuickItem::polish);
}

TextOverlay::~TextOverlay()
{
    for (Piece &piece : m_pieces) {
        clearPieceConnections(piece);
    }
}

qreal TextOverlay::scrollX() const
{
    return m_scrollX;
}

void TextOverlay::setScrollX(qreal x)
{
    if (qFuzzyCompare(m_scrollX + 1.0, x + 1.0)) {
        return;
    }
    m_scrollX = x;
    Q_EMIT scrollXChanged();
    polish();
}

qreal TextOverlay::scrollY() const
{
    return m_scrollY;
}

void TextOverlay::setScrollY(qreal y)
{
    if (qFuzzyCompare(m_scrollY + 1.0, y + 1.0)) {
        return;
    }
    m_scrollY = y;
    Q_EMIT scrollYChanged();
    polish();
}

void TextOverlay::clearPieceConnections(Piece &piece)
{
    for (const QMetaObject::Connection &connection : std::as_const(piece.connections)) {
        disconnect(connection);
    }
    piece.connections.clear();
}

void TextOverlay::registerPiece(int pieceIndex, QQuickItem *edit, QQuickTextDocument *document, int firstLineNumber)
{
    if (!edit || !document) {
        unregisterPiece(pieceIndex);
        return;
    }
    if (auto it = m_pieces.find(pieceIndex); it != m_pieces.end()) {
        clearPieceConnections(it.value());
    }

    Piece piece;
    piece.edit = edit;
    piece.document = document;
    piece.firstLineNumber = firstLineNumber;
    piece.connections.append(connect(edit, &QObject::destroyed, this, [this, pieceIndex, edit] {
        unregisterPiece(pieceIndex, edit);
    }));
    piece.connections.append(connect(edit, &QQuickItem::yChanged, this, &QQuickItem::polish));
    piece.connections.append(connect(edit, &QQuickItem::widthChanged, this, &QQuickItem::polish));
    piece.connections.append(connect(edit, &QQuickItem::heightChanged, this, &QQuickItem::polish));
    piece.connections.append(connect(edit, &QQuickItem::visibleChanged, this, &QQuickItem::polish));
    if (QQuickItem *parentItem = edit->parentItem()) {
        piece.connections.append(connect(parentItem, &QQuickItem::yChanged, this, &QQuickItem::polish));
        piece.connections.append(connect(parentItem, &QQuickItem::heightChanged, this, &QQuickItem::polish));
    }
    if (QTextDocument *textDoc = document->textDocument()) {
        if (QAbstractTextDocumentLayout *layout = textDoc->documentLayout()) {
            piece.connections.append(connect(layout, &QAbstractTextDocumentLayout::documentSizeChanged, this, &QQuickItem::polish));
            piece.connections.append(connect(layout, &QAbstractTextDocumentLayout::update, this, &QQuickItem::polish));
        }
    }

    m_pieces.insert(pieceIndex, std::move(piece));
    polish();
}

void TextOverlay::unregisterPiece(int pieceIndex, QQuickItem *edit)
{
    auto it = m_pieces.find(pieceIndex);
    if (it == m_pieces.end() || (edit && it.value().edit != edit)) {
        return;
    }
    clearPieceConnections(it.value());
    m_pieces.erase(it);
    polish();
}

void TextOverlay::invalidate()
{
    polish();
}

void TextOverlay::paint(QPainter *painter)
{
    if (m_image.isNull()) {
        return;
    }
    painter->drawImage(QPointF(0, 0), m_image);
}

void TextOverlay::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        polish();
    }
}

void TextOverlay::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        polish();
    }
}

void TextOverlay::updatePolish()
{
    if (!isVisible() || width() <= 0 || height() <= 0 || !collect()) {
        m_image = QImage();
        update();
        return;
    }

    const qreal ratio = window() ? window()->effectiveDevicePixelRatio() : qApp->devicePixelRatio();
    const QSize pixelSize(std::max(1, static_cast<int>(std::ceil(width() * ratio))), std::max(1, static_cast<int>(std::ceil(height() * ratio))));
    QImage image(pixelSize, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(ratio);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    draw(painter);
    painter.end();

    m_image = image;
    update();
}

void TextOverlay::forVisibleLines(const std::function<bool(const VisibleLine &)> &visit) const
{
    const qreal viewHeight = height();
    for (auto it = m_pieces.cbegin(); it != m_pieces.cend(); ++it) {
        const Piece &piece = it.value();
        if (!piece.edit || !piece.document || !piece.edit->isVisible()) {
            continue;
        }
        const QTextDocument *document = piece.document->textDocument();
        const QAbstractTextDocumentLayout *documentLayout = document ? document->documentLayout() : nullptr;
        if (!documentLayout) {
            continue;
        }

        const QPointF origin = piece.edit->mapToItem(this, QPointF(0, 0));
        if (origin.y() + piece.edit->height() < 0 || origin.y() > viewHeight) {
            continue;
        }
        const qreal visibleTop = -origin.y();
        const qreal visibleBottom = viewHeight - origin.y();

        bool wanted = true;
        for (QTextBlock block = document->begin(); wanted && block.isValid(); block = block.next()) {
            const QRectF blockRect = documentLayout->blockBoundingRect(block);
            if (blockRect.bottom() < visibleTop) {
                continue;
            }
            if (blockRect.top() > visibleBottom) {
                if (QTextCursor(block).currentTable()) {
                    continue;
                }
                break;
            }
            const QTextLayout *layout = block.layout();
            if (!layout) {
                continue;
            }

            const QPointF blockOrigin(origin.x() + blockRect.x(), origin.y() + blockRect.top());
            for (int row = firstVisibleLine(layout, blockRect.top(), visibleTop); wanted && row < layout->lineCount(); ++row) {
                const QTextLine line = layout->lineAt(row);
                if (blockRect.top() + line.y() > visibleBottom) {
                    break;
                }
                wanted = visit({it.key(), piece.firstLineNumber, block, line, row, blockOrigin, blockRect.translated(origin)});
            }
        }
    }
}
