#pragma once

#include <QColor>
#include <QFont>
#include <QImage>
#include <QList>
#include <QMap>
#include <QMetaObject>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QQuickTextDocument>
#include <QtQmlIntegration/qqmlintegration.h>

class LineNumberGutter : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY fontChanged FINAL)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY textColorChanged FINAL)
    Q_PROPERTY(QColor highlightColor READ highlightColor WRITE setHighlightColor NOTIFY highlightColorChanged FINAL)
    Q_PROPERTY(qreal numberOpacity READ numberOpacity WRITE setNumberOpacity NOTIFY numberOpacityChanged FINAL)
    Q_PROPERTY(qreal arrowOpacity READ arrowOpacity WRITE setArrowOpacity NOTIFY arrowOpacityChanged FINAL)
    Q_PROPERTY(int totalLineCount READ totalLineCount WRITE setTotalLineCount NOTIFY totalLineCountChanged FINAL)
    Q_PROPERTY(int startPiece READ startPiece WRITE setStartPiece NOTIFY selectionChanged FINAL)
    Q_PROPERTY(int startPosition READ startPosition WRITE setStartPosition NOTIFY selectionChanged FINAL)
    Q_PROPERTY(int endPiece READ endPiece WRITE setEndPiece NOTIFY selectionChanged FINAL)
    Q_PROPERTY(int endPosition READ endPosition WRITE setEndPosition NOTIFY selectionChanged FINAL)
    Q_PROPERTY(bool hasSelection READ hasSelection WRITE setHasSelection NOTIFY selectionChanged FINAL)
    Q_PROPERTY(bool allSelected READ isAllSelected WRITE setAllSelected NOTIFY selectionChanged FINAL)
    Q_PROPERTY(qreal scrollY READ scrollY WRITE setScrollY NOTIFY scrollYChanged FINAL)

public:
    struct Row {
        qreal y = 0;
        qreal baseline = 0;
        qreal height = 0;
        int lineNumber = 0;
        bool wrapped = false;
        bool selected = false;
    };

    explicit LineNumberGutter(QQuickItem *parent = nullptr);
    ~LineNumberGutter() override;

    QFont font() const;
    void setFont(const QFont &font);

    QColor textColor() const;
    void setTextColor(const QColor &color);

    QColor highlightColor() const;
    void setHighlightColor(const QColor &color);

    qreal numberOpacity() const;
    void setNumberOpacity(qreal opacity);

    qreal arrowOpacity() const;
    void setArrowOpacity(qreal opacity);

    int totalLineCount() const;
    void setTotalLineCount(int count);

    int startPiece() const;
    void setStartPiece(int piece);

    int startPosition() const;
    void setStartPosition(int position);

    int endPiece() const;
    void setEndPiece(int piece);

    int endPosition() const;
    void setEndPosition(int position);

    bool hasSelection() const;
    void setHasSelection(bool hasSelection);

    bool isAllSelected() const;
    void setAllSelected(bool allSelected);

    qreal scrollY() const;
    void setScrollY(qreal y);

    Q_INVOKABLE void registerPiece(int piece, QQuickItem *edit, QQuickTextDocument *document, int firstLineNumber);
    Q_INVOKABLE void unregisterPiece(int piece, QQuickItem *edit = nullptr);
    Q_INVOKABLE void invalidate();

    const QList<Row> &rows() const;

    void paint(QPainter *painter) override;

Q_SIGNALS:
    void fontChanged();
    void textColorChanged();
    void highlightColorChanged();
    void numberOpacityChanged();
    void arrowOpacityChanged();
    void totalLineCountChanged();
    void selectionChanged();
    void scrollYChanged();

protected:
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
    void collectRows();
    void render();

    QFont m_font;
    QColor m_textColor;
    QColor m_highlightColor;
    qreal m_numberOpacity = 0.42;
    qreal m_arrowOpacity = 0.3;
    int m_totalLineCount = 0;
    int m_startPiece = -1;
    int m_startPosition = 0;
    int m_endPiece = -1;
    int m_endPosition = 0;
    bool m_hasSelection = false;
    bool m_allSelected = false;
    qreal m_scrollY = 0;
    QMap<int, Piece> m_pieces;
    QList<Row> m_rows;
    QImage m_image;
};
