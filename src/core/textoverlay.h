#pragma once

#include <QImage>
#include <QList>
#include <QMap>
#include <QMetaObject>
#include <QPointF>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QQuickTextDocument>
#include <QTextBlock>
#include <QTextLine>
#include <QtQmlIntegration/qqmlintegration.h>

#include <functional>

class TextOverlay : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Use LineNumberGutter, MatchHighlights, MarkdownDecoration or TextLinkOverlay")
    Q_PROPERTY(qreal scrollX READ scrollX WRITE setScrollX NOTIFY scrollXChanged FINAL)
    Q_PROPERTY(qreal scrollY READ scrollY WRITE setScrollY NOTIFY scrollYChanged FINAL)

public:
    explicit TextOverlay(QQuickItem *parent = nullptr);
    ~TextOverlay() override;

    qreal scrollX() const;
    void setScrollX(qreal x);

    qreal scrollY() const;
    void setScrollY(qreal y);

    Q_INVOKABLE void registerPiece(int piece, QQuickItem *edit, QQuickTextDocument *document, int firstLineNumber);
    Q_INVOKABLE void unregisterPiece(int piece, QQuickItem *edit = nullptr);
    Q_INVOKABLE void invalidate();

    void paint(QPainter *painter) override;

Q_SIGNALS:
    void scrollXChanged();
    void scrollYChanged();

protected:
    struct VisibleLine {
        int piece = 0;
        int firstLineNumber = 1;
        QTextBlock block;
        QTextLine line;
        int row = 0;
        QPointF origin;
        QRectF blockRect;
    };

    virtual bool collect() = 0;
    virtual void draw(QPainter &painter) = 0;

    void forVisibleLines(const std::function<bool(const VisibleLine &)> &visit) const;

    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    void updatePolish() override;

private:
    struct Piece {
        QPointer<QQuickItem> edit;
        QPointer<QQuickTextDocument> document;
        int firstLineNumber = 1;
        QList<QMetaObject::Connection> connections;
    };

    void clearPieceConnections(Piece &piece);

    qreal m_scrollX = 0;
    qreal m_scrollY = 0;
    QMap<int, Piece> m_pieces;
    QImage m_image;
};
