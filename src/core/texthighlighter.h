#pragma once

#include "textfile.h"

#include <KSyntaxHighlighting/SyntaxHighlighter>

#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QQuickTextDocument>
#include <QtQmlIntegration/qqmlintegration.h>

class TextHighlighter : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged FINAL)
    Q_PROPERTY(TextFile *textFile READ textFile WRITE setTextFile NOTIFY textFileChanged FINAL)
    Q_PROPERTY(bool dark READ isDark WRITE setDark NOTIFY darkChanged FINAL)
    Q_PROPERTY(qreal viewportBottom READ viewportBottom WRITE setViewportBottom NOTIFY viewportBottomChanged FINAL)

public:
    explicit TextHighlighter(QObject *parent = nullptr);

    void classBegin() override;
    void componentComplete() override;

    QQuickTextDocument *document() const;
    void setDocument(QQuickTextDocument *document);

    TextFile *textFile() const;
    void setTextFile(TextFile *textFile);

    bool isDark() const;
    void setDark(bool dark);

    qreal viewportBottom() const;
    void setViewportBottom(qreal bottom);

Q_SIGNALS:
    void documentChanged();
    void textFileChanged();
    void darkChanged();
    void viewportBottomChanged();

private:
    void apply();
    void highlightToViewport();
    void highlightUpTo(QTextDocument *document, int endBlock);

    QPointer<QQuickTextDocument> m_document;
    QPointer<TextFile> m_file;
    QMetaObject::Connection m_fileConnection;
    bool m_dark = false;
    bool m_complete = true;
    bool m_hasDefinition = false;
    int m_highlightedBlocks = 0;
    qreal m_viewportBottom = 0;
    KSyntaxHighlighting::SyntaxHighlighter m_highlighter;
};
