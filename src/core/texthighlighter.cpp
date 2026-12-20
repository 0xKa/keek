#include "texthighlighter.h"

#include <KSyntaxHighlighting/AbstractHighlighter>
#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Format>
#include <KSyntaxHighlighting/Repository>
#include <KSyntaxHighlighting/State>
#include <KSyntaxHighlighting/Theme>

#include <QCoreApplication>
#include <QHash>
#include <QQuickItem>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextBlockUserData>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>

#include <vector>

namespace
{
Q_GLOBAL_STATIC(KSyntaxHighlighting::Repository, repository)

class BlockStateData : public QTextBlockUserData
{
public:
    KSyntaxHighlighting::State state;
};

class StateScanner : public KSyntaxHighlighting::AbstractHighlighter
{
public:
    using KSyntaxHighlighting::AbstractHighlighter::highlightLine;

protected:
    void applyFormat(int, int, const KSyntaxHighlighting::Format &) override
    {
    }
};

struct ChunkStateCache {
    QPointer<TextFile> file;
    quint64 revision = 0;
    QString definitionName;
    std::vector<KSyntaxHighlighting::State> startStates;
};

KSyntaxHighlighting::State chunkStartState(TextFile *file, const KSyntaxHighlighting::Definition &definition, int chunkIndex)
{
    if (chunkIndex <= 0 || !file || !definition.isValid()) {
        return {};
    }

    static ChunkStateCache cache;
    const QString defName = definition.name();
    if (cache.file != file || cache.revision != file->revision() || cache.definitionName != defName) {
        cache.file = file;
        cache.revision = file->revision();
        cache.definitionName = defName;
        cache.startStates.clear();
        cache.startStates.emplace_back();
    }

    if (static_cast<size_t>(chunkIndex) >= cache.startStates.size()) {
        StateScanner scanner;
        scanner.setDefinition(definition);
        KSyntaxHighlighting::State state = cache.startStates.back();
        for (int idx = static_cast<int>(cache.startStates.size()) - 1; idx < chunkIndex; ++idx) {
            const QStringView chunk = file->chunkView(idx);
            qsizetype pos = 0;
            while (pos <= chunk.size()) {
                const qsizetype end = chunk.indexOf(u'\n', pos);
                const QString line = (end < 0 ? chunk.sliced(pos) : chunk.sliced(pos, end - pos)).toString();
                state = scanner.highlightLine(line, state);
                if (end < 0) {
                    break;
                }
                pos = end + 1;
            }
            cache.startStates.push_back(state);
        }
    }
    return cache.startStates[static_cast<size_t>(chunkIndex)];
}

void setLineDirections(QTextDocument *document, QStringView text)
{
    if (!TextHighlighter::hasRightToLeftScript(text)) {
        return;
    }

    QTextBlockFormat rtlFormat;
    rtlFormat.setLayoutDirection(Qt::RightToLeft);
    QTextBlockFormat ltrFormat;
    ltrFormat.setLayoutDirection(Qt::LeftToRight);
    QTextCursor cursor(document);
    cursor.beginEditBlock();
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        cursor.setPosition(block.position());
        cursor.mergeBlockFormat(block.text().isRightToLeft() ? rtlFormat : ltrFormat);
    }
    cursor.endEditBlock();
}

void drawOnlyVisibleLines(const QQuickTextDocument *document)
{
    if (auto *edit = qobject_cast<QQuickItem *>(document->parent())) {
        edit->setFlag(QQuickItem::ItemObservesViewport);
    }
}
}

class ChunkSyntaxHighlighter : public QSyntaxHighlighter, public KSyntaxHighlighting::AbstractHighlighter
{
public:
    explicit ChunkSyntaxHighlighter(QObject *parent = nullptr)
        : QSyntaxHighlighter(parent)
    {
    }

    void setInitialState(const KSyntaxHighlighting::State &state)
    {
        m_initialState = state;
    }

    void resetFormatCache()
    {
        m_formatCache.clear();
    }

protected:
    void highlightBlock(const QString &text) override
    {
        KSyntaxHighlighting::State state;
        if (currentBlock().position() == 0) {
            state = m_initialState;
        } else if (const auto *previous = static_cast<const BlockStateData *>(currentBlock().previous().userData())) {
            state = previous->state;
        }

        state = highlightLine(text, state);

        auto *data = static_cast<BlockStateData *>(currentBlockUserData());
        if (!data) {
            data = new BlockStateData;
            setCurrentBlockUserData(data);
        }
        data->state = state;
    }

    void applyFormat(int offset, int length, const KSyntaxHighlighting::Format &format) override
    {
        if (length <= 0 || format.isDefaultTextStyle(theme())) {
            return;
        }
        const int id = format.id();
        auto it = m_formatCache.constFind(id);
        if (it == m_formatCache.constEnd()) {
            QTextCharFormat charFormat;
            const KSyntaxHighlighting::Theme currentTheme = theme();
            if (format.hasTextColor(currentTheme)) {
                charFormat.setForeground(format.textColor(currentTheme));
            }
            if (format.hasBackgroundColor(currentTheme)) {
                charFormat.setBackground(format.backgroundColor(currentTheme));
            }
            if (format.isBold(currentTheme)) {
                charFormat.setFontWeight(QFont::Bold);
            }
            if (format.isItalic(currentTheme)) {
                charFormat.setFontItalic(true);
            }
            if (format.isUnderline(currentTheme)) {
                charFormat.setFontUnderline(true);
            }
            if (format.isStrikeThrough(currentTheme)) {
                charFormat.setFontStrikeOut(true);
            }
            it = m_formatCache.insert(id, charFormat);
        }
        setFormat(offset, length, it.value());
    }

private:
    KSyntaxHighlighting::State m_initialState;
    QHash<int, QTextCharFormat> m_formatCache;
};

TextHighlighter::TextHighlighter(QObject *parent)
    : QObject(parent)
    , m_highlighter(std::make_unique<ChunkSyntaxHighlighter>())
{
}

TextHighlighter::~TextHighlighter() = default;

void TextHighlighter::classBegin()
{
    m_complete = false;
}

void TextHighlighter::componentComplete()
{
    m_complete = true;
    apply();
}

QQuickTextDocument *TextHighlighter::document() const
{
    return m_document;
}

void TextHighlighter::setDocument(QQuickTextDocument *document)
{
    if (m_document == document) {
        return;
    }
    m_document = document;
    if (m_document && m_chunkIndex < 0) {
        drawOnlyVisibleLines(m_document);
    }
    Q_EMIT documentChanged();
    apply();
}

TextFile *TextHighlighter::textFile() const
{
    return m_file;
}

void TextHighlighter::setTextFile(TextFile *textFile)
{
    if (m_file == textFile) {
        return;
    }
    disconnect(m_fileConnection);
    m_file = textFile;
    if (m_file) {
        m_fileConnection = connect(m_file, &TextFile::contentChanged, this, &TextHighlighter::apply);
    }
    Q_EMIT textFileChanged();
    apply();
}

bool TextHighlighter::isDark() const
{
    return m_dark;
}

void TextHighlighter::setDark(bool dark)
{
    if (m_dark == dark) {
        return;
    }
    m_dark = dark;
    Q_EMIT darkChanged();
    apply();
}

int TextHighlighter::chunkIndex() const
{
    return m_chunkIndex;
}

void TextHighlighter::setChunkIndex(int chunkIndex)
{
    if (m_chunkIndex == chunkIndex) {
        return;
    }
    m_chunkIndex = chunkIndex;
    Q_EMIT chunkIndexChanged();
    apply();
}

bool TextHighlighter::hasDefinitionForFileName(const QString &fileName)
{
    return repository->definitionForFileName(fileName).isValid();
}

bool TextHighlighter::hasRightToLeftScript(QStringView text)
{
    for (const QChar c : text) {
        if (c.unicode() >= 0x0590) {
            const QChar::Direction direction = c.direction();
            if (direction == QChar::DirR || direction == QChar::DirAL || direction == QChar::DirRLE || direction == QChar::DirRLO
                || direction == QChar::DirRLI) {
                return true;
            }
        }
    }
    return false;
}

void TextHighlighter::apply()
{
    if (!m_complete || !m_document || !m_file) {
        return;
    }
    QTextDocument *document = m_document->textDocument();
    document->setUndoRedoEnabled(false);
    if (m_chunkIndex >= 0) {
        document->setDocumentMargin(0);
    }

    QCoreApplication::removePostedEvents(m_highlighter.get(), QEvent::MetaCall);
    m_highlighter->setDocument(nullptr);

    const QSizeF pageSize = document->pageSize();
    document->setPageSize(QSizeF(0, 0));

    const QString text = m_chunkIndex >= 0 ? m_file->chunkText(m_chunkIndex) : m_file->text();
    document->setPlainText(text);
    setLineDirections(document, text);

    const KSyntaxHighlighting::Definition definition = repository->definitionForFileName(m_file->fileName());
    if (definition.isValid()) {
        m_highlighter->setDefinition(definition);
        m_highlighter->setTheme(repository->defaultTheme(m_dark ? KSyntaxHighlighting::Repository::DarkTheme : KSyntaxHighlighting::Repository::LightTheme));
        m_highlighter->resetFormatCache();
        m_highlighter->setInitialState(m_chunkIndex >= 0 ? chunkStartState(m_file, definition, m_chunkIndex) : KSyntaxHighlighting::State());
        m_highlighter->setDocument(document);
        m_highlighter->rehighlight();
    }

    document->setPageSize(pageSize);
    Q_EMIT applied();
}
