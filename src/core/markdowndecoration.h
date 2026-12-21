#pragma once

#include "textoverlay.h"

#include <QColor>
#include <QList>
#include <QRectF>

class MarkdownDecoration : public TextOverlay
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QColor codeColor READ codeColor WRITE setCodeColor NOTIFY codeColorChanged FINAL)
    Q_PROPERTY(QColor barColor READ barColor WRITE setBarColor NOTIFY barColorChanged FINAL)
    Q_PROPERTY(qreal cornerRadius MEMBER m_cornerRadius NOTIFY styleChanged FINAL)
    Q_PROPERTY(qreal codePadding MEMBER m_codePadding NOTIFY styleChanged FINAL)
    Q_PROPERTY(qreal quoteIndent MEMBER m_quoteIndent NOTIFY styleChanged FINAL)
    Q_PROPERTY(qreal barWidth MEMBER m_barWidth NOTIFY styleChanged FINAL)

public:
    explicit MarkdownDecoration(QQuickItem *parent = nullptr);

    QColor codeColor() const;
    void setCodeColor(const QColor &color);
    QColor barColor() const;
    void setBarColor(const QColor &color);

    const QList<QRectF> &codeBoxes() const;
    const QList<QRectF> &quoteBars() const;

Q_SIGNALS:
    void codeColorChanged();
    void barColorChanged();
    void styleChanged();

protected:
    bool collect() override;
    void draw(QPainter &painter) override;

private:
    QColor m_codeColor;
    QColor m_barColor;
    qreal m_cornerRadius = 0;
    qreal m_codePadding = 0;
    qreal m_quoteIndent = 0;
    qreal m_barWidth = 0;
    QList<QRectF> m_codeBoxes;
    QList<QRectF> m_quoteBars;
};
