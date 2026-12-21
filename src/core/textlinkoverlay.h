#pragma once

#include "textoverlay.h"

#include <QColor>
#include <QList>
#include <QRectF>
#include <QUrl>

#include <optional>

class TextLinkOverlay : public TextOverlay
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(qreal leftEdge READ leftEdge WRITE setLeftEdge NOTIFY leftEdgeChanged FINAL)
    Q_PROPERTY(bool active READ isActive NOTIFY hoveredUrlChanged FINAL)
    Q_PROPERTY(QUrl hoveredUrl READ hoveredUrl NOTIFY hoveredUrlChanged FINAL)

public:
    explicit TextLinkOverlay(QQuickItem *parent = nullptr);

    QColor color() const;
    void setColor(const QColor &color);

    qreal leftEdge() const;
    void setLeftEdge(qreal edge);

    bool isActive() const;
    QUrl hoveredUrl() const;
    const QList<QRectF> &lines() const;

    Q_INVOKABLE void updateHover(qreal x, qreal y, bool controlHeld);
    Q_INVOKABLE void clearHover();
    Q_INVOKABLE QUrl urlAt(qreal x, qreal y) const;

Q_SIGNALS:
    void colorChanged();
    void leftEdgeChanged();
    void hoveredUrlChanged();

protected:
    bool collect() override;
    void draw(QPainter &painter) override;

private:
    struct Hit {
        int piece = -1;
        int start = 0;
        int end = 0;
        QUrl url;
    };

    std::optional<Hit> findLinkAt(qreal x, qreal y) const;
    void setHit(const std::optional<Hit> &hit);

    QColor m_color;
    qreal m_leftEdge = 0;
    int m_piece = -1;
    int m_start = 0;
    int m_end = 0;
    QUrl m_url;
    QList<QRectF> m_lines;
};
