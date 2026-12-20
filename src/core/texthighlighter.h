#pragma once

#include "textfile.h"

#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QQuickTextDocument>
#include <QtQmlIntegration/qqmlintegration.h>

#include <memory>

class ChunkSyntaxHighlighter;

class TextHighlighter : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged FINAL)
    Q_PROPERTY(TextFile *textFile READ textFile WRITE setTextFile NOTIFY textFileChanged FINAL)
    Q_PROPERTY(bool dark READ isDark WRITE setDark NOTIFY darkChanged FINAL)
    Q_PROPERTY(int chunkIndex READ chunkIndex WRITE setChunkIndex NOTIFY chunkIndexChanged FINAL)

public:
    explicit TextHighlighter(QObject *parent = nullptr);
    ~TextHighlighter() override;

    void classBegin() override;
    void componentComplete() override;

    QQuickTextDocument *document() const;
    void setDocument(QQuickTextDocument *document);

    TextFile *textFile() const;
    void setTextFile(TextFile *textFile);

    bool isDark() const;
    void setDark(bool dark);

    int chunkIndex() const;
    void setChunkIndex(int chunkIndex);

    static bool hasDefinitionForFileName(const QString &fileName);
    static bool hasRightToLeftScript(QStringView text);

Q_SIGNALS:
    void documentChanged();
    void textFileChanged();
    void darkChanged();
    void chunkIndexChanged();
    void applied();

private:
    void apply();

    QPointer<QQuickTextDocument> m_document;
    QPointer<TextFile> m_file;
    QMetaObject::Connection m_fileConnection;
    bool m_dark = false;
    bool m_complete = true;
    int m_chunkIndex = -1;
    std::unique_ptr<ChunkSyntaxHighlighter> m_highlighter;
};
