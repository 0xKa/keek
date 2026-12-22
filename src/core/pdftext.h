#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

#include <memory>

class QPdfDocument;
class QPdfSelection;

QList<QRectF> joinedBoxes(const QPdfSelection &selection);

class PdfText : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(QString password READ password WRITE setPassword NOTIFY passwordChanged FINAL)

public:
    explicit PdfText(QObject *parent = nullptr);
    ~PdfText() override;

    QUrl source() const;
    void setSource(const QUrl &source);

    QString password() const;
    void setPassword(const QString &password);

    Q_INVOKABLE int pageCount();
    Q_INVOKABLE int length(int page);
    Q_INVOKABLE int indexAt(int page, QPointF point);
    Q_INVOKABLE QPoint wordAt(int page, int index);
    Q_INVOKABLE QPoint lineAt(int page, int index);
    Q_INVOKABLE QString text(int page, int from, int to);
    Q_INVOKABLE QList<QRectF> bounds(int page, int from, int to);
    Q_INVOKABLE QUrl linkUrlAt(int page, QPointF point);
    Q_INVOKABLE int linkPageAt(int page, QPointF point);
    Q_INVOKABLE QPointF linkLocationAt(int page, QPointF point);
    Q_INVOKABLE QList<QRectF> linkBoundsAt(int page, QPointF point);

Q_SIGNALS:
    void sourceChanged();
    void passwordChanged();

private:
    struct Line {
        int start = 0;
        int end = 0;
        int next = 0;
        QRectF box;
        QHash<int, QRectF> characters;
        int direction = 0;
    };

    struct Link {
        QList<QRectF> boxes;
        QUrl url;
        int targetPage = -1;
        QPointF targetLocation;
    };

    struct Page {
        QString text;
        QList<Line> lines;
        QList<Link> links;
        bool measured = false;
        bool linksLoaded = false;
    };

    QPdfDocument *document();
    void closeDocument();
    Page *page(int index);
    Page *measuredPage(int index);
    const Link *linkAt(int index, QPointF point);
    QRectF characterBox(int pageIndex, Line &line, int index);
    int visibleCharacterNear(int pageIndex, Line &line, int index, int low, int high);
    bool isRightToLeft(int pageIndex, Line &line);

    QUrl m_source;
    QString m_password;
    std::unique_ptr<QPdfDocument> m_document;
    bool m_loaded = false;
    QHash<int, Page> m_pages;
};
