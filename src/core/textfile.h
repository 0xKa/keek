#pragma once

#include <QFont>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

#include <utility>

class TextFile : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(QString fileName READ fileName NOTIFY sourceChanged FINAL)
    Q_PROPERTY(bool codeFile READ isCodeFile NOTIFY sourceChanged FINAL)
    Q_PROPERTY(QString text READ text NOTIFY contentChanged FINAL)
    Q_PROPERTY(bool ready READ isReady NOTIFY contentChanged FINAL)
    Q_PROPERTY(bool truncated READ isTruncated NOTIFY contentChanged FINAL)
    Q_PROPERTY(bool tooLargeToCopy READ isTooLargeToCopy NOTIFY contentChanged FINAL)
    Q_PROPERTY(int copyLimitMebibytes READ copyLimitMebibytes CONSTANT FINAL)
    Q_PROPERTY(QString error READ error NOTIFY contentChanged FINAL)
    Q_PROPERTY(int tabWidth READ tabWidth WRITE setTabWidth NOTIFY tabWidthChanged FINAL)
    Q_PROPERTY(int columns READ columns NOTIFY columnsChanged FINAL)
    Q_PROPERTY(qreal maxLineWidth READ maxLineWidth NOTIFY columnsChanged FINAL)
    Q_PROPERTY(bool hasRightToLeft READ hasRightToLeft NOTIFY contentChanged FINAL)
    Q_PROPERTY(int lineCount READ lineCount NOTIFY contentChanged FINAL)
    Q_PROPERTY(bool chunked READ isChunked NOTIFY contentChanged FINAL)
    Q_PROPERTY(int chunkCount READ chunkCount NOTIFY contentChanged FINAL)
    Q_PROPERTY(int chunkSize READ chunkSize CONSTANT FINAL)
    Q_PROPERTY(int pieceCount READ pieceCount NOTIFY contentChanged FINAL)
    Q_PROPERTY(qreal fontScale READ fontScale WRITE setFontScale NOTIFY fontChanged FINAL)
    Q_PROPERTY(QFont font READ font NOTIFY fontChanged FINAL)

public:
    static constexpr qint64 maxBytes = 512 * 1024;
    static constexpr qint64 maxCopyBytes = 10 * 1024 * 1024;
    static constexpr int chunkThresholdLines = 500;
    static constexpr int linesPerChunk = 100;

    explicit TextFile(QObject *parent = nullptr);

    QUrl source() const;
    void setSource(const QUrl &source);

    QString fileName() const;
    bool isCodeFile() const;
    QString text() const;
    bool isReady() const;
    bool isTruncated() const;
    bool isTooLargeToCopy() const;
    int copyLimitMebibytes() const;
    QString error() const;
    qreal fontScale() const;
    void setFontScale(qreal scale);
    QFont font() const;

    int tabWidth() const;
    void setTabWidth(int tabWidth);
    int columns() const;
    qreal maxLineWidth() const;
    bool hasRightToLeft() const;
    int lineCount() const;
    bool isChunked() const;
    int chunkCount() const;
    int chunkSize() const;
    quint64 revision() const;
    Q_INVOKABLE QString chunkText(int index) const;
    QStringView chunkView(int index) const;
    int pieceCount() const;
    Q_INVOKABLE int pieceLength(int piece) const;
    Q_INVOKABLE QString textBetween(int startPiece, int startPosition, int endPiece, int endPosition) const;
    Q_INVOKABLE QPoint lineAt(int piece, int position) const;
    Q_INVOKABLE QString wholeText() const;

Q_SIGNALS:
    void sourceChanged();
    void contentChanged();
    void tabWidthChanged();
    void columnsChanged();
    void fontChanged();

private:
    void load();
    void measure();
    void indexChunks();
    QStringView pieceView(int piece) const;
    qsizetype pieceStart(int piece) const;

    QUrl m_source;
    QString m_text;
    QString m_error;
    bool m_ready = false;
    bool m_truncated = false;
    bool m_tooLargeToCopy = false;
    int m_tabWidth = 4;
    qreal m_fontScale = 1;
    int m_columns = 0;
    qreal m_maxLineWidth = 0;
    bool m_hasRightToLeft = false;
    int m_lineCount = 0;
    quint64 m_revision = 0;
    QList<std::pair<qsizetype, qsizetype>> m_chunks;
};
