#include "texthighlighter.h"

#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Repository>
#include <KSyntaxHighlighting/Theme>

#include <QAbstractTextDocumentLayout>
#include <QCoreApplication>
#include <QQuickItem>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include <algorithm>

namespace
{
constexpr int initialHighlightBlocks = 200;
constexpr int lookaheadBlocks = 80;
constexpr int highlightChunkBlocks = 200;

Q_GLOBAL_STATIC(KSyntaxHighlighting::Repository, repository)

bool hasRightToLeftScript(QStringView text)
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

void setLineDirections(QTextDocument *document, QStringView text)
{
    if (!hasRightToLeftScript(text)) {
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

TextHighlighter::TextHighlighter(QObject *parent)
    : QObject(parent)
{
}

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
    if (m_document) {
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

qreal TextHighlighter::viewportBottom() const
{
    return m_viewportBottom;
}

void TextHighlighter::setViewportBottom(qreal bottom)
{
    if (qFuzzyCompare(m_viewportBottom, bottom)) {
        return;
    }
    m_viewportBottom = bottom;
    Q_EMIT viewportBottomChanged();
    highlightToViewport();
}

void TextHighlighter::apply()
{
    if (!m_complete || !m_document || !m_file) {
        return;
    }
    QTextDocument *document = m_document->textDocument();
    document->setUndoRedoEnabled(false);

    QCoreApplication::removePostedEvents(&m_highlighter, QEvent::MetaCall);
    m_highlighter.setDocument(nullptr);
    m_hasDefinition = false;
    m_highlightedBlocks = 0;

    const QSizeF pageSize = document->pageSize();
    document->setPageSize(QSizeF(0, 0));

    const QString text = m_file->text();
    document->setPlainText(text);
    setLineDirections(document, text);

    const KSyntaxHighlighting::Definition definition = repository->definitionForFileName(m_file->fileName());
    if (definition.isValid()) {
        m_hasDefinition = true;
        m_highlighter.setDefinition(definition);
        m_highlighter.setTheme(repository->defaultTheme(m_dark ? KSyntaxHighlighting::Repository::DarkTheme : KSyntaxHighlighting::Repository::LightTheme));
        m_highlighter.setDocument(document);
        QCoreApplication::removePostedEvents(&m_highlighter, QEvent::MetaCall);
        highlightUpTo(document, initialHighlightBlocks);
    }

    document->setPageSize(pageSize);
    highlightToViewport();
}

void TextHighlighter::highlightToViewport()
{
    if (!m_complete || !m_hasDefinition || !m_document) {
        return;
    }
    QTextDocument *document = m_document->textDocument();
    const int totalBlocks = document->blockCount();
    if (m_highlightedBlocks >= totalBlocks || m_viewportBottom <= 0) {
        return;
    }

    int targetBlock = m_highlightedBlocks;
    if (const QAbstractTextDocumentLayout *layout = document->documentLayout()) {
        const int position = layout->hitTest(QPointF(0, m_viewportBottom), Qt::FuzzyHit);
        if (position >= 0) {
            const QTextBlock block = document->findBlock(position);
            if (block.isValid()) {
                targetBlock = block.blockNumber() + 1;
            }
        }
    }
    if (targetBlock + lookaheadBlocks <= m_highlightedBlocks) {
        return;
    }

    const int endBlock = std::min(totalBlocks, std::max(targetBlock + highlightChunkBlocks, m_highlightedBlocks + highlightChunkBlocks));
    const QSizeF pageSize = document->pageSize();
    document->setPageSize(QSizeF(0, 0));
    highlightUpTo(document, endBlock);
    document->setPageSize(pageSize);
}

void TextHighlighter::highlightUpTo(QTextDocument *document, int endBlock)
{
    const int limit = std::min(endBlock, document->blockCount());
    QTextBlock block = document->findBlockByNumber(m_highlightedBlocks);
    while (block.isValid() && m_highlightedBlocks < limit) {
        m_highlighter.rehighlightBlock(block);
        block = block.next();
        ++m_highlightedBlocks;
    }
}
