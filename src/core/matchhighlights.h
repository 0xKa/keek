#pragma once

#include "searchresults.h"
#include "textoverlay.h"

#include <QColor>
#include <QList>
#include <QPointer>
#include <QRectF>

class MatchHighlights : public TextOverlay
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(SearchResults *search READ search WRITE setSearch NOTIFY searchChanged FINAL)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(qreal cornerRadius READ cornerRadius WRITE setCornerRadius NOTIFY cornerRadiusChanged FINAL)

public:
    explicit MatchHighlights(QQuickItem *parent = nullptr);

    SearchResults *search() const;
    void setSearch(SearchResults *search);

    QColor color() const;
    void setColor(const QColor &color);

    qreal cornerRadius() const;
    void setCornerRadius(qreal radius);

    const QList<QRectF> &boxes() const;

Q_SIGNALS:
    void searchChanged();
    void colorChanged();
    void cornerRadiusChanged();

protected:
    bool collect() override;
    void draw(QPainter &painter) override;

private:
    QPointer<SearchResults> m_search;
    QColor m_color;
    qreal m_cornerRadius = 0;
    QList<QRectF> m_boxes;
};
