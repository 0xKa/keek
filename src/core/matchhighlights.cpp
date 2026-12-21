#include "matchhighlights.h"

#include <QPainter>

#include <algorithm>

MatchHighlights::MatchHighlights(QQuickItem *parent)
    : TextOverlay(parent)
{
}

SearchResults *MatchHighlights::search() const
{
    return m_search;
}

void MatchHighlights::setSearch(SearchResults *search)
{
    if (m_search == search) {
        return;
    }
    if (m_search) {
        m_search->disconnect(this);
    }
    m_search = search;
    if (m_search) {
        connect(m_search, &SearchResults::matchesChanged, this, &QQuickItem::polish);
    }
    Q_EMIT searchChanged();
    polish();
}

QColor MatchHighlights::color() const
{
    return m_color;
}

void MatchHighlights::setColor(const QColor &color)
{
    if (m_color == color) {
        return;
    }
    m_color = color;
    Q_EMIT colorChanged();
    polish();
}

qreal MatchHighlights::cornerRadius() const
{
    return m_cornerRadius;
}

void MatchHighlights::setCornerRadius(qreal radius)
{
    if (qFuzzyCompare(m_cornerRadius + 1.0, radius + 1.0)) {
        return;
    }
    m_cornerRadius = radius;
    Q_EMIT cornerRadiusChanged();
    polish();
}

const QList<QRectF> &MatchHighlights::boxes() const
{
    return m_boxes;
}

bool MatchHighlights::collect()
{
    m_boxes.clear();
    if (!m_search || m_search->count() == 0) {
        return false;
    }

    const QList<SearchMatch> &matches = m_search->matches();
    forVisibleLines([this, &matches](const VisibleLine &visible) {
        const int blockStart = visible.block.position();
        const int lineStart = blockStart + visible.line.textStart();
        const int lineEnd = lineStart + visible.line.textLength();
        for (qsizetype i = m_search->firstEndingAfter(visible.piece, lineStart); i < matches.size(); ++i) {
            const SearchMatch &match = matches.at(i);
            if (match.piece != visible.piece || match.start >= lineEnd) {
                break;
            }
            const qreal from = visible.line.cursorToX(std::max(match.start, lineStart) - blockStart);
            const qreal to = visible.line.cursorToX(std::min(match.end, lineEnd) - blockStart);
            const QRectF box(std::min(from, to), visible.line.y(), std::abs(to - from), visible.line.height());
            m_boxes.append(box.translated(visible.origin));
        }
        return true;
    });
    return !m_boxes.isEmpty();
}

void MatchHighlights::draw(QPainter &painter)
{
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_color);
    for (const QRectF &box : std::as_const(m_boxes)) {
        painter.drawRoundedRect(box, m_cornerRadius, m_cornerRadius);
    }
}
