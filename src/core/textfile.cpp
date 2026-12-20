#include "textfile.h"

#include "texthighlighter.h"

#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QHash>
#include <QStringDecoder>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

using namespace Qt::StringLiterals;

namespace
{
QString decode(const QByteArray &data, std::optional<QStringConverter::Encoding> detected)
{
    if (detected) {
        return QStringDecoder(*detected).decode(data);
    }

    QStringDecoder utf8(QStringConverter::Utf8);
    const QString text = utf8.decode(data);
    if (utf8.hasError()) {
        return QString::fromLatin1(data);
    }
    return text;
}

int longestLine(QStringView text, int tabWidth)
{
    int longest = 0;
    int column = 0;
    for (const QChar character : text) {
        if (character == u'\n') {
            longest = std::max(longest, column);
            column = 0;
        } else if (character == u'\t') {
            column += tabWidth - column % tabWidth;
        } else if (!character.isLowSurrogate()) {
            ++column;
        }
    }
    return std::max(longest, column);
}

qreal widestLine(QStringView text, const QFont &font, int tabWidth)
{
    if (text.isEmpty()) {
        return 0;
    }
    const QFontMetricsF metrics(font);
    const qreal tabStop = metrics.averageCharWidth() * tabWidth;
    std::array<qreal, 128> ascii{};
    for (int ch = 32; ch < 127; ++ch) {
        ascii[static_cast<size_t>(ch)] = metrics.horizontalAdvance(QChar(ch));
    }
    QHash<char32_t, qreal> nonAscii;
    qreal widest = 0;
    qreal width = 0;
    const qsizetype size = text.size();
    for (qsizetype i = 0; i < size; ++i) {
        const QChar c = text.at(i);
        const ushort u = c.unicode();
        if (u == '\n') {
            widest = std::max(widest, width);
            width = 0;
        } else if (u == '\r') {
            continue;
        } else if (u == '\t') {
            width = (std::floor(width / tabStop + 1e-6) + 1.0) * tabStop;
        } else if (u >= 32 && u < 127) {
            width += ascii[u];
        } else {
            char32_t codePoint = u;
            if (c.isHighSurrogate() && i + 1 < size && text.at(i + 1).isLowSurrogate()) {
                codePoint = QChar::surrogateToUcs4(c, text.at(i + 1));
                ++i;
            }
            auto it = nonAscii.constFind(codePoint);
            if (it == nonAscii.constEnd()) {
                it = nonAscii.insert(codePoint, metrics.horizontalAdvance(QString::fromUcs4(&codePoint, 1)));
            }
            width += it.value();
        }
    }
    return std::ceil(std::max(widest, width));
}

bool isLineBreak(QChar character)
{
    return character == u'\n' || character == u'\r' || character == QChar::ParagraphSeparator;
}

int positionAt(QStringView text, qsizetype offset)
{
    return int(offset - text.first(offset).count(u"\r\n"));
}

qsizetype offsetAt(QStringView text, int position)
{
    qsizetype offset = 0;
    for (int step = 0; step < position && offset < text.size(); ++step) {
        offset += text.sliced(offset).startsWith(u"\r\n") ? 2 : 1;
    }
    return offset;
}
}

TextFile::TextFile(QObject *parent)
    : QObject(parent)
{
}

QUrl TextFile::source() const
{
    return m_source;
}

void TextFile::setSource(const QUrl &source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    Q_EMIT sourceChanged();
    load();
}

QString TextFile::fileName() const
{
    return QFileInfo(m_source.toLocalFile()).fileName();
}

bool TextFile::isCodeFile() const
{
    return TextHighlighter::hasDefinitionForFileName(fileName());
}

QString TextFile::text() const
{
    return m_text;
}

bool TextFile::isReady() const
{
    return m_ready;
}

bool TextFile::isTruncated() const
{
    return m_truncated;
}

bool TextFile::isTooLargeToCopy() const
{
    return m_tooLargeToCopy;
}

int TextFile::copyLimitMebibytes() const
{
    return int(maxCopyBytes / (1024 * 1024));
}

QString TextFile::error() const
{
    return m_error;
}

qreal TextFile::fontScale() const
{
    return m_fontScale;
}

void TextFile::setFontScale(qreal scale)
{
    if (scale <= 0 || qFuzzyCompare(m_fontScale, scale)) {
        return;
    }
    m_fontScale = scale;
    Q_EMIT fontChanged();
    measure();
}

QFont TextFile::font() const
{
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    if (m_fontScale == 1) {
        return font;
    }
    if (font.pointSizeF() > 0) {
        font.setPointSizeF(font.pointSizeF() * m_fontScale);
    } else {
        font.setPixelSize(std::max(1, qRound(font.pixelSize() * m_fontScale)));
    }
    return font;
}

int TextFile::tabWidth() const
{
    return m_tabWidth;
}

void TextFile::setTabWidth(int tabWidth)
{
    tabWidth = std::max(1, tabWidth);
    if (m_tabWidth == tabWidth) {
        return;
    }
    m_tabWidth = tabWidth;
    Q_EMIT tabWidthChanged();
    measure();
}

int TextFile::columns() const
{
    return m_columns;
}

qreal TextFile::maxLineWidth() const
{
    return m_maxLineWidth;
}

bool TextFile::hasRightToLeft() const
{
    return m_hasRightToLeft;
}

int TextFile::lineCount() const
{
    return m_lineCount;
}

bool TextFile::isChunked() const
{
    return !m_chunks.isEmpty();
}

int TextFile::chunkCount() const
{
    return int(m_chunks.size());
}

int TextFile::chunkSize() const
{
    return linesPerChunk;
}

quint64 TextFile::revision() const
{
    return m_revision;
}

QStringView TextFile::chunkView(int index) const
{
    if (index < 0 || index >= m_chunks.size()) {
        return {};
    }
    const auto [start, length] = m_chunks.at(index);
    return QStringView(m_text).sliced(start, length);
}

QString TextFile::chunkText(int index) const
{
    return chunkView(index).toString();
}

int TextFile::pieceCount() const
{
    if (isChunked()) {
        return chunkCount();
    }
    return m_ready ? 1 : 0;
}

QStringView TextFile::pieceView(int piece) const
{
    if (isChunked()) {
        return chunkView(piece);
    }
    return piece == 0 ? QStringView(m_text) : QStringView();
}

qsizetype TextFile::pieceStart(int piece) const
{
    return isChunked() ? m_chunks.at(piece).first : 0;
}

int TextFile::pieceLength(int piece) const
{
    const QStringView text = pieceView(piece);
    return int(text.size() - text.count(u"\r\n"));
}

QString TextFile::textBetween(int startPiece, int startPosition, int endPiece, int endPosition) const
{
    const int pieces = pieceCount();
    if (startPiece < 0 || startPiece >= pieces || endPiece < 0 || endPiece >= pieces) {
        return {};
    }
    const qsizetype start = pieceStart(startPiece) + offsetAt(pieceView(startPiece), startPosition);
    const qsizetype end = pieceStart(endPiece) + offsetAt(pieceView(endPiece), endPosition);
    return end > start ? m_text.sliced(start, end - start) : QString();
}

QPoint TextFile::lineAt(int piece, int position) const
{
    if (piece < 0 || piece >= pieceCount()) {
        return {};
    }
    const QStringView text = pieceView(piece);
    const qsizetype offset = offsetAt(text, position);
    qsizetype start = offset;
    while (start > 0 && !isLineBreak(text.at(start - 1))) {
        --start;
    }
    qsizetype end = offset;
    while (end < text.size() && !isLineBreak(text.at(end))) {
        ++end;
    }
    if (end < text.size()) {
        end += text.sliced(end).startsWith(u"\r\n") ? 2 : 1;
    }
    return {positionAt(text, start), positionAt(text, end)};
}

void TextFile::measure()
{
    const int columns = longestLine(m_text, m_tabWidth);
    const qreal width = widestLine(m_text, font(), m_tabWidth);
    if (m_columns == columns && qFuzzyCompare(m_maxLineWidth + 1.0, width + 1.0)) {
        return;
    }
    m_columns = columns;
    m_maxLineWidth = width;
    Q_EMIT columnsChanged();
}

void TextFile::indexChunks()
{
    m_chunks.clear();
    m_lineCount = 0;
    if (m_text.isEmpty()) {
        return;
    }

    const qsizetype size = m_text.size();
    const QChar *chars = m_text.constData();
    int lines = 1;
    for (qsizetype i = 0; i < size; ++i) {
        if (chars[i] == u'\n') {
            ++lines;
        }
    }
    if (chars[size - 1] == u'\n') {
        --lines;
    }
    m_lineCount = lines;
    if (m_lineCount <= chunkThresholdLines) {
        return;
    }

    m_chunks.reserve((m_lineCount + linesPerChunk - 1) / linesPerChunk);
    qsizetype chunkStart = 0;
    int linesInChunk = 0;
    for (qsizetype i = 0; i < size; ++i) {
        if (chars[i] == u'\n') {
            ++linesInChunk;
            if (linesInChunk == linesPerChunk) {
                m_chunks.append({chunkStart, i - chunkStart});
                chunkStart = i + 1;
                linesInChunk = 0;
            }
        }
    }
    if (chunkStart < size) {
        qsizetype length = size - chunkStart;
        if (length > 0 && chars[chunkStart + length - 1] == u'\n') {
            --length;
        }
        m_chunks.append({chunkStart, length});
    }
}

void TextFile::load()
{
    ++m_revision;
    m_text.clear();
    m_error.clear();
    m_ready = false;
    m_truncated = false;
    m_tooLargeToCopy = false;
    m_hasRightToLeft = false;
    m_lineCount = 0;
    m_chunks.clear();

    if (m_source.isEmpty()) {
        measure();
        Q_EMIT contentChanged();
        return;
    }

    QFile file(m_source.toLocalFile());
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = tr("This file could not be read: %1.").arg(file.errorString());
        measure();
        Q_EMIT contentChanged();
        return;
    }

    m_tooLargeToCopy = file.size() > maxCopyBytes;
    QByteArray data = file.read(maxBytes + 1);
    if (data.size() > maxBytes) {
        m_truncated = true;
        data.truncate(maxBytes);
        const qsizetype lastLineEnd = data.lastIndexOf('\n');
        if (lastLineEnd > 0) {
            data.truncate(lastLineEnd + 1);
        }
    }

    const auto detected = QStringConverter::encodingForData(data);
    if (!detected && data.contains('\0')) {
        m_error = tr("This file holds binary data, not text.");
        m_truncated = false;
        m_tooLargeToCopy = false;
        measure();
        Q_EMIT contentChanged();
        return;
    }

    m_text = decode(data, detected);
    m_hasRightToLeft = TextHighlighter::hasRightToLeftScript(m_text);
    m_ready = true;
    indexChunks();
    measure();
    Q_EMIT contentChanged();
}

QString TextFile::wholeText() const
{
    if (!m_ready) {
        return {};
    }
    if (!m_truncated) {
        return m_text;
    }
    QFile file(m_source.toLocalFile());
    if (!file.open(QIODevice::ReadOnly)) {
        return m_text;
    }
    QByteArray data = file.read(maxCopyBytes + 1);
    if (data.size() > maxCopyBytes) {
        data.truncate(maxCopyBytes);
        const qsizetype lastLineEnd = data.lastIndexOf('\n');
        if (lastLineEnd > 0) {
            data.truncate(lastLineEnd + 1);
        }
    }
    return decode(data, QStringConverter::encodingForData(data));
}
