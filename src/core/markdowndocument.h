#pragma once

#include "textfile.h"

#include <QColor>
#include <QHash>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQmlParserStatus>
#include <QQuickTextDocument>
#include <QtQmlIntegration/qqmlintegration.h>

class QTextBlock;
class QTextDocument;

class MarkdownDocument : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_ELEMENT
    Q_PROPERTY(TextFile *textFile READ textFile WRITE setTextFile NOTIFY textFileChanged FINAL)
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged FINAL)
    Q_PROPERTY(bool dark READ isDark WRITE setDark NOTIFY darkChanged FINAL)
    Q_PROPERTY(QColor codeColor READ codeColor WRITE setCodeColor NOTIFY codeColorChanged FINAL)
    Q_PROPERTY(QColor borderColor READ borderColor WRITE setBorderColor NOTIFY borderColorChanged FINAL)
    Q_PROPERTY(QColor linkColor READ linkColor WRITE setLinkColor NOTIFY linkColorChanged FINAL)
    Q_PROPERTY(qreal quoteIndent READ quoteIndent WRITE setQuoteIndent NOTIFY quoteIndentChanged FINAL)
    Q_PROPERTY(qreal codePadding READ codePadding WRITE setCodePadding NOTIFY codePaddingChanged FINAL)
    Q_PROPERTY(qreal pixelRatio READ pixelRatio WRITE setPixelRatio NOTIFY pixelRatioChanged FINAL)
    Q_PROPERTY(int length READ length NOTIFY textChanged FINAL)

public:
    static constexpr qint64 maxBytes = 256 * 1024;

    explicit MarkdownDocument(QObject *parent = nullptr);

    void classBegin() override;
    void componentComplete() override;

    TextFile *textFile() const;
    void setTextFile(TextFile *textFile);
    QQuickTextDocument *document() const;
    void setDocument(QQuickTextDocument *document);
    bool isDark() const;
    void setDark(bool dark);
    QColor codeColor() const;
    void setCodeColor(const QColor &color);
    QColor borderColor() const;
    void setBorderColor(const QColor &color);
    QColor linkColor() const;
    void setLinkColor(const QColor &color);
    qreal quoteIndent() const;
    void setQuoteIndent(qreal indent);
    qreal codePadding() const;
    void setCodePadding(qreal padding);
    qreal pixelRatio() const;
    void setPixelRatio(qreal ratio);

    int length() const;
    QString text() const;
    Q_INVOKABLE QString textBetween(int start, int end) const;
    Q_INVOKABLE QPoint lineAt(int position) const;
    Q_INVOKABLE int headingPosition(const QString &name) const;
    Q_INVOKABLE bool isActionableLink(const QString &href) const;
    Q_INVOKABLE QUrl externalUrl(const QString &href) const;
    Q_INVOKABLE QString localMarkdownPath(const QString &href) const;
    Q_INVOKABLE QString linkFragment(const QString &href) const;

    static int codeBlockOf(const QTextBlock &block);
    static int quoteLevelOf(const QTextBlock &block);

Q_SIGNALS:
    void textFileChanged();
    void documentChanged();
    void darkChanged();
    void codeColorChanged();
    void borderColorChanged();
    void linkColorChanged();
    void quoteIndentChanged();
    void codePaddingChanged();
    void pixelRatioChanged();
    void textChanged();
    void applied();

private:
    void apply();
    static void alignImages(QTextDocument *document);
    void formatBlocks(QTextDocument *document) const;
    void highlightCode(QTextDocument *document) const;
    void formatTables(QTextDocument *document) const;
    void readText(const QTextDocument *document);
    void readHeadings(const QTextDocument *document);

    template<typename Value>
    void setField(Value MarkdownDocument::*field, Value value, void (MarkdownDocument::*signal)());

    QPointer<TextFile> m_file;
    QPointer<QQuickTextDocument> m_document;
    QPointer<QTextDocument> m_content;
    bool m_complete = true;
    bool m_dark = false;
    QColor m_codeColor;
    QColor m_borderColor;
    QColor m_linkColor;
    qreal m_quoteIndent = 0;
    qreal m_codePadding = 0;
    qreal m_pixelRatio = 1;
    QString m_text;
    QHash<QString, int> m_headings;
    mutable QString m_cachedHref;
    mutable bool m_cachedActionable = false;
};
