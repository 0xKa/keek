#include "linenumbergutter.h"

#include <QAbstractTextDocumentLayout>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QQuickWindow>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextLine>

#include <algorithm>
#include <cmath>

namespace
{
void drawWrapArrow(QPainter &painter, qreal rightEdge, qreal baseline, const QFontMetricsF &metrics, const QColor &color)
{
    const qreal digitWidth = metrics.horizontalAdvance(u'0');
    const qreal xHeight = metrics.xHeight();
    const qreal arrowWidth = std::min(rightEdge, digitWidth * 0.85);
    const qreal arrowHeight = xHeight * 0.72;
    const qreal right = rightEdge - 0.5;
    const qreal left = std::max(0.5, right - arrowWidth);
    const qreal midY = baseline - xHeight * 0.48;
    const qreal topY = midY - arrowHeight * 0.5;
    const qreal shaftY = midY + arrowHeight * 0.25;
    const qreal radius = (shaftY - topY) * 0.5;
    const qreal head = std::max(2.0, arrowHeight * 0.42);
    const qreal tipX = right - 0.5;

    QPainterPath path;
    path.moveTo(left + radius + 0.8, topY);
    path.arcTo(QRectF(left, topY, radius * 2.0, radius * 2.0), 90.0, 180.0);
    path.lineTo(tipX, shaftY);
    path.moveTo(tipX - head, shaftY - head * 0.75);
    path.lineTo(tipX, shaftY);
    path.lineTo(tipX - head, shaftY + head * 0.75);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(color, std::max(1.0, metrics.lineWidth()), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);
    painter.restore();
}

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

LineNumberGutter::LineNumberGutter(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    connect(this, &QQuickItem::visibleChanged, this, &QQuickItem::polish);
}

LineNumberGutter::~LineNumberGutter()
{
    for (Piece &piece : m_pieces) {
        clearPieceConnections(piece);
    }
}

QFont LineNumberGutter::font() const
{
    return m_font;
}

void LineNumberGutter::setFont(const QFont &font)
{
    if (m_font == font) {
        return;
    }
    m_font = font;
    Q_EMIT fontChanged();
    polish();
}

QColor LineNumberGutter::textColor() const
{
    return m_textColor;
}

void LineNumberGutter::setTextColor(const QColor &color)
{
    if (m_textColor == color) {
        return;
    }
    m_textColor = color;
    Q_EMIT textColorChanged();
    polish();
}

QColor LineNumberGutter::highlightColor() const
{
    return m_highlightColor;
}

void LineNumberGutter::setHighlightColor(const QColor &color)
{
    if (m_highlightColor == color) {
        return;
    }
    m_highlightColor = color;
    Q_EMIT highlightColorChanged();
    polish();
}

qreal LineNumberGutter::numberOpacity() const
{
    return m_numberOpacity;
}

void LineNumberGutter::setNumberOpacity(qreal opacity)
{
    if (qFuzzyCompare(m_numberOpacity + 1.0, opacity + 1.0)) {
        return;
    }
    m_numberOpacity = opacity;
    Q_EMIT numberOpacityChanged();
    polish();
}

qreal LineNumberGutter::arrowOpacity() const
{
    return m_arrowOpacity;
}

void LineNumberGutter::setArrowOpacity(qreal opacity)
{
    if (qFuzzyCompare(m_arrowOpacity + 1.0, opacity + 1.0)) {
        return;
    }
    m_arrowOpacity = opacity;
    Q_EMIT arrowOpacityChanged();
    polish();
}

int LineNumberGutter::totalLineCount() const
{
    return m_totalLineCount;
}

void LineNumberGutter::setTotalLineCount(int count)
{
    if (m_totalLineCount == count) {
        return;
    }
    m_totalLineCount = count;
    Q_EMIT totalLineCountChanged();
    polish();
}

int LineNumberGutter::startPiece() const
{
    return m_startPiece;
}

void LineNumberGutter::setStartPiece(int piece)
{
    if (m_startPiece == piece) {
        return;
    }
    m_startPiece = piece;
    Q_EMIT selectionChanged();
    polish();
}

int LineNumberGutter::startPosition() const
{
    return m_startPosition;
}

void LineNumberGutter::setStartPosition(int position)
{
    if (m_startPosition == position) {
        return;
    }
    m_startPosition = position;
    Q_EMIT selectionChanged();
    polish();
}

int LineNumberGutter::endPiece() const
{
    return m_endPiece;
}

void LineNumberGutter::setEndPiece(int piece)
{
    if (m_endPiece == piece) {
        return;
    }
    m_endPiece = piece;
    Q_EMIT selectionChanged();
    polish();
}

int LineNumberGutter::endPosition() const
{
    return m_endPosition;
}

void LineNumberGutter::setEndPosition(int position)
{
    if (m_endPosition == position) {
        return;
    }
    m_endPosition = position;
    Q_EMIT selectionChanged();
    polish();
}

bool LineNumberGutter::hasSelection() const
{
    return m_hasSelection;
}

void LineNumberGutter::setHasSelection(bool hasSelection)
{
    if (m_hasSelection == hasSelection) {
        return;
    }
    m_hasSelection = hasSelection;
    Q_EMIT selectionChanged();
    polish();
}

bool LineNumberGutter::isAllSelected() const
{
    return m_allSelected;
}

void LineNumberGutter::setAllSelected(bool allSelected)
{
    if (m_allSelected == allSelected) {
        return;
    }
    m_allSelected = allSelected;
    Q_EMIT selectionChanged();
    polish();
}

qreal LineNumberGutter::scrollY() const
{
    return m_scrollY;
}

void LineNumberGutter::setScrollY(qreal y)
{
    if (qFuzzyCompare(m_scrollY + 1.0, y + 1.0)) {
        return;
    }
    m_scrollY = y;
    Q_EMIT scrollYChanged();
    polish();
}

void LineNumberGutter::clearPieceConnections(Piece &piece)
{
    for (const QMetaObject::Connection &connection : std::as_const(piece.connections)) {
        disconnect(connection);
    }
    piece.connections.clear();
}

void LineNumberGutter::registerPiece(int pieceIndex, QQuickItem *edit, QQuickTextDocument *document, int firstLineNumber)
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

void LineNumberGutter::unregisterPiece(int pieceIndex, QQuickItem *edit)
{
    auto it = m_pieces.find(pieceIndex);
    if (it == m_pieces.end() || (edit && it.value().edit != edit)) {
        return;
    }
    clearPieceConnections(it.value());
    m_pieces.erase(it);
    polish();
}

void LineNumberGutter::invalidate()
{
    polish();
}

const QList<LineNumberGutter::Row> &LineNumberGutter::rows() const
{
    return m_rows;
}

void LineNumberGutter::paint(QPainter *painter)
{
    if (m_image.isNull()) {
        return;
    }
    painter->drawImage(QPointF(0, 0), m_image);
}

void LineNumberGutter::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        polish();
    }
}

void LineNumberGutter::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        polish();
    }
}

void LineNumberGutter::updatePolish()
{
    render();
}

void LineNumberGutter::collectRows()
{
    m_rows.clear();
    const qreal viewHeight = height();
    if (viewHeight <= 0 || m_totalLineCount <= 0) {
        return;
    }

    for (auto it = m_pieces.cbegin(); it != m_pieces.cend(); ++it) {
        const int pieceIndex = it.key();
        const Piece &piece = it.value();
        if (!piece.edit || !piece.document || !piece.edit->isVisible()) {
            continue;
        }
        QTextDocument *doc = piece.document->textDocument();
        if (!doc) {
            continue;
        }
        QAbstractTextDocumentLayout *docLayout = doc->documentLayout();
        if (!docLayout) {
            continue;
        }

        const qreal originY = piece.edit->mapToItem(this, QPointF(0, 0)).y();
        const qreal editHeight = piece.edit->height();
        if (originY + editHeight < 0 || originY > viewHeight) {
            continue;
        }

        bool pieceSelected = false;
        int selFrom = 0;
        int selTo = 0;
        if (m_hasSelection && pieceIndex >= m_startPiece && pieceIndex <= m_endPiece) {
            pieceSelected = true;
            selFrom = pieceIndex == m_startPiece ? m_startPosition : 0;
            const int docEnd = doc->characterCount();
            if (m_allSelected) {
                selTo = docEnd;
            } else if (pieceIndex == m_endPiece) {
                selTo = m_endPosition;
            } else {
                selTo = docEnd;
            }
        }

        const qreal visibleTop = -originY;
        const qreal visibleBottom = viewHeight - originY;

        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            const int lineNumber = piece.firstLineNumber + block.blockNumber();
            if (lineNumber > m_totalLineCount) {
                break;
            }

            const QRectF blockRect = docLayout->blockBoundingRect(block);
            if (blockRect.bottom() < visibleTop) {
                continue;
            }
            if (blockRect.top() > visibleBottom) {
                break;
            }

            const QTextLayout *layout = block.layout();
            if (!layout || layout->lineCount() == 0) {
                continue;
            }

            const qreal blockTop = blockRect.top();
            const int blockStart = block.position();
            const int blockEnd = blockStart + block.length();
            const bool selected = pieceSelected && selFrom < selTo && std::max(selFrom, blockStart) < std::min(selTo, blockEnd);

            const int visualLines = layout->lineCount();
            const int first = firstVisibleLine(layout, blockTop, visibleTop);
            for (int row = first; row < visualLines; ++row) {
                const QTextLine line = layout->lineAt(row);
                const qreal rowTop = blockTop + line.y();
                if (rowTop > visibleBottom) {
                    break;
                }
                m_rows.append({
                    originY + rowTop,
                    originY + rowTop + line.ascent(),
                    line.height(),
                    lineNumber,
                    row > 0,
                    selected,
                });
            }
        }
    }
}

void LineNumberGutter::render()
{
    if (!isVisible() || width() <= 0 || height() <= 0 || m_totalLineCount <= 0) {
        m_rows.clear();
        m_image = QImage();
        update();
        return;
    }

    collectRows();

    const qreal ratio = window() ? window()->effectiveDevicePixelRatio() : qApp->devicePixelRatio();
    const QSize pixelSize(std::max(1, static_cast<int>(std::ceil(width() * ratio))), std::max(1, static_cast<int>(std::ceil(height() * ratio))));
    QImage image(pixelSize, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(ratio);
    image.fill(Qt::transparent);

    if (!m_rows.isEmpty()) {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::TextAntialiasing);
        painter.setFont(m_font);

        const QFontMetricsF numberMetrics(m_font);

        QColor normalNumber = m_textColor;
        normalNumber.setAlphaF(normalNumber.alphaF() * m_numberOpacity);
        QColor normalArrow = m_textColor;
        normalArrow.setAlphaF(normalArrow.alphaF() * m_arrowOpacity);

        for (const Row &row : std::as_const(m_rows)) {
            if (!row.wrapped) {
                painter.setPen(row.selected ? m_highlightColor : normalNumber);
                const QString label = QString::number(row.lineNumber);
                painter.drawText(QPointF(width() - numberMetrics.horizontalAdvance(label), row.baseline), label);
            } else {
                drawWrapArrow(painter, width(), row.baseline, numberMetrics, row.selected ? m_highlightColor : normalArrow);
            }
        }
    }

    m_image = image;
    update();
}
