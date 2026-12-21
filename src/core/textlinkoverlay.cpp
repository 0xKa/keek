#include "textlinkoverlay.h"

#include "textlinks.h"

#include <QPainter>

#include <algorithm>
#include <cmath>

namespace
{
constexpr qreal underlineThickness = 1.25;
constexpr qreal underlineOffset = 2.0;
}

TextLinkOverlay::TextLinkOverlay(QQuickItem *parent)
    : TextOverlay(parent)
{
}

QColor TextLinkOverlay::color() const
{
    return m_color;
}

void TextLinkOverlay::setColor(const QColor &color)
{
    if (m_color == color) {
        return;
    }
    m_color = color;
    Q_EMIT colorChanged();
    polish();
}

qreal TextLinkOverlay::leftEdge() const
{
    return m_leftEdge;
}

void TextLinkOverlay::setLeftEdge(qreal edge)
{
    if (qFuzzyCompare(m_leftEdge + 1.0, edge + 1.0)) {
        return;
    }
    m_leftEdge = edge;
    Q_EMIT leftEdgeChanged();
    polish();
}

bool TextLinkOverlay::isActive() const
{
    return m_url.isValid();
}

QUrl TextLinkOverlay::hoveredUrl() const
{
    return m_url;
}

const QList<QRectF> &TextLinkOverlay::lines() const
{
    return m_lines;
}

void TextLinkOverlay::updateHover(qreal x, qreal y, bool controlHeld)
{
    setHit(controlHeld ? findLinkAt(x, y) : std::nullopt);
}

void TextLinkOverlay::clearHover()
{
    setHit(std::nullopt);
}

QUrl TextLinkOverlay::urlAt(qreal x, qreal y) const
{
    const std::optional<Hit> hit = findLinkAt(x, y);
    return hit ? hit->url : QUrl();
}

std::optional<TextLinkOverlay::Hit> TextLinkOverlay::findLinkAt(qreal x, qreal y) const
{
    if (x < m_leftEdge || y < 0 || y > height()) {
        return std::nullopt;
    }
    std::optional<Hit> hit;
    forVisibleLines([&](const VisibleLine &visible) {
        const qreal top = visible.origin.y() + visible.line.y();
        const qreal bottom = top + visible.line.height();
        if (y < top || y > bottom) {
            return true;
        }
        const qreal localX = x - visible.origin.x();
        const QRectF textRect = visible.line.naturalTextRect();
        if (localX < textRect.left() || localX > textRect.right()) {
            return true;
        }
        const int cursor = visible.line.xToCursor(localX, QTextLine::CursorOnCharacter);
        const int lineEnd = visible.line.textStart() + visible.line.textLength();
        if (cursor < visible.line.textStart() || cursor >= lineEnd) {
            return true;
        }
        if (const std::optional<TextLink> link = textLinkAt(visible.block.text(), cursor)) {
            const int blockStart = visible.block.position();
            hit = Hit{visible.piece, blockStart + link->start, blockStart + link->end, link->url};
            return false;
        }
        return true;
    });
    return hit;
}

void TextLinkOverlay::setHit(const std::optional<Hit> &hit)
{
    const int piece = hit ? hit->piece : -1;
    const int start = hit ? hit->start : 0;
    const int end = hit ? hit->end : 0;
    const QUrl url = hit ? hit->url : QUrl();
    if (m_piece == piece && m_start == start && m_end == end && m_url == url) {
        return;
    }
    const bool urlChanged = m_url != url;
    m_piece = piece;
    m_start = start;
    m_end = end;
    m_url = url;
    if (urlChanged) {
        Q_EMIT hoveredUrlChanged();
    }
    polish();
}

bool TextLinkOverlay::collect()
{
    m_lines.clear();
    if (m_piece < 0 || m_start >= m_end || !m_url.isValid()) {
        return false;
    }
    forVisibleLines([this](const VisibleLine &visible) {
        if (visible.piece != m_piece) {
            return true;
        }
        const int blockStart = visible.block.position();
        const int lineStart = blockStart + visible.line.textStart();
        const int lineEnd = lineStart + visible.line.textLength();
        if (m_end <= lineStart || m_start >= lineEnd) {
            return true;
        }
        const qreal from = visible.line.cursorToX(std::max(m_start, lineStart) - blockStart);
        const qreal to = visible.line.cursorToX(std::min(m_end, lineEnd) - blockStart);
        const qreal left = std::max(m_leftEdge, visible.origin.x() + std::min(from, to));
        const qreal right = visible.origin.x() + std::max(from, to);
        if (right <= left) {
            return true;
        }
        const qreal y = visible.origin.y() + visible.line.y() + std::min(visible.line.ascent() + underlineOffset, visible.line.height() - underlineThickness);
        m_lines.append(QRectF(left, y, right - left, underlineThickness));
        return true;
    });
    return !m_lines.isEmpty();
}

void TextLinkOverlay::draw(QPainter &painter)
{
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_color);
    for (const QRectF &line : std::as_const(m_lines)) {
        painter.drawRect(line);
    }
}
