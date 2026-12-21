#include "markdowndecoration.h"

#include "markdowndocument.h"

#include <QPainter>

#include <algorithm>
#include <utility>

MarkdownDecoration::MarkdownDecoration(QQuickItem *parent)
    : TextOverlay(parent)
{
    connect(this, &MarkdownDecoration::styleChanged, this, &QQuickItem::polish);
}

QColor MarkdownDecoration::codeColor() const
{
    return m_codeColor;
}

void MarkdownDecoration::setCodeColor(const QColor &color)
{
    if (m_codeColor == color) {
        return;
    }
    m_codeColor = color;
    Q_EMIT codeColorChanged();
    polish();
}

QColor MarkdownDecoration::barColor() const
{
    return m_barColor;
}

void MarkdownDecoration::setBarColor(const QColor &color)
{
    if (m_barColor == color) {
        return;
    }
    m_barColor = color;
    Q_EMIT barColorChanged();
    polish();
}

const QList<QRectF> &MarkdownDecoration::codeBoxes() const
{
    return m_codeBoxes;
}

const QList<QRectF> &MarkdownDecoration::quoteBars() const
{
    return m_quoteBars;
}

bool MarkdownDecoration::collect()
{
    m_codeBoxes.clear();
    m_quoteBars.clear();

    int openCode = 0;
    int openQuote = 0;
    int lastBlock = -1;
    forVisibleLines([&](const VisibleLine &visible) {
        const int blockNumber = visible.block.blockNumber();
        const int code = MarkdownDocument::codeBlockOf(visible.block);
        const int quote = MarkdownDocument::quoteLevelOf(visible.block);
        const QRectF line = visible.line.rect().translated(visible.origin);
        const bool follows = blockNumber - lastBlock <= 1;

        if (code > 0) {
            const QTextBlock previous = visible.block.previous();
            const bool first = visible.row == 0 && MarkdownDocument::codeBlockOf(previous) != code;
            const bool last =
                visible.line.lineNumber() == visible.block.layout()->lineCount() - 1 && MarkdownDocument::codeBlockOf(visible.block.next()) != code;
            const qreal hidden = m_cornerRadius * 2;
            const qreal top = first ? line.top() - m_codePadding : line.top() - (openCode == code ? 0 : hidden);
            const qreal bottom = last ? line.bottom() + m_codePadding : line.bottom() + hidden;
            const QRectF box(QPointF(line.left() - m_codePadding, top), QPointF(line.right() + m_codePadding, bottom));
            if (openCode == code && !m_codeBoxes.isEmpty()) {
                m_codeBoxes.last() = m_codeBoxes.constLast().united(box);
                if (last) {
                    m_codeBoxes.last().setBottom(bottom);
                }
            } else {
                m_codeBoxes.append(box);
            }
        }

        if (quote > 0) {
            const bool rightToLeft = visible.block.textDirection() == Qt::RightToLeft;
            const qreal extra = code > 0 ? m_codePadding : 0;
            for (int level = 0; level < quote; ++level) {
                const qreal x =
                    rightToLeft ? visible.blockRect.right() + (quote - level) * m_quoteIndent - m_barWidth : visible.blockRect.left() + level * m_quoteIndent;
                const QRectF bar(x, line.top() - extra, m_barWidth, line.height() + extra * 2);
                const bool joined = level < openQuote && follows;
                const auto open = std::find_if(m_quoteBars.rbegin(), m_quoteBars.rend(), [x](const QRectF &drawn) {
                    return qFuzzyCompare(drawn.x() + 1, x + 1);
                });
                if (joined && open != m_quoteBars.rend()) {
                    *open = open->united(bar);
                } else {
                    m_quoteBars.append(bar);
                }
            }
        }

        openCode = code;
        openQuote = quote;
        lastBlock = blockNumber;
        return true;
    });
    return !m_codeBoxes.isEmpty() || !m_quoteBars.isEmpty();
}

void MarkdownDecoration::draw(QPainter &painter)
{
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_codeColor);
    for (const QRectF &box : std::as_const(m_codeBoxes)) {
        painter.drawRoundedRect(box, m_cornerRadius, m_cornerRadius);
    }
    painter.setBrush(m_barColor);
    for (const QRectF &bar : std::as_const(m_quoteBars)) {
        painter.drawRoundedRect(bar, m_barWidth / 2, m_barWidth / 2);
    }
}
