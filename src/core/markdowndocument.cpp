#include "markdowndocument.h"

#include "markdownhtml.h"
#include "syntaxrepository.h"

#include <KSyntaxHighlighting/AbstractHighlighter>
#include <KSyntaxHighlighting/Format>
#include <KSyntaxHighlighting/State>

#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontInfo>
#include <QImageReader>
#include <QMimeDatabase>
#include <QQuickItem>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextList>
#include <QTextTable>

#include <functional>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
constexpr int codeBlockProperty = QTextFormat::UserProperty + 1;
constexpr int maxImageWidth = 4096;
constexpr QChar wordJoiner(0x2060);
constexpr int htmlQuoteIndent = 40;
constexpr qreal listIndent = 28;
constexpr qreal tableMargin = 12;
constexpr qreal alignedImageMaxPercent = 99;

bool needsImageSpacer(const QTextBlock &block)
{
    return (block.blockFormat().alignment() & (Qt::AlignHCenter | Qt::AlignRight)) || block.textDirection() == Qt::RightToLeft;
}

class LocalDocument : public QTextDocument
{
public:
    LocalDocument(QObject *parent, qreal pixelRatio)
        : QTextDocument(parent)
        , m_pixelRatio(pixelRatio)
    {
    }

protected:
    QVariant loadResource(int type, const QUrl &name) override
    {
        const QString path = type == ImageResource ? localImagePath(name) : QString();
        if (path.isEmpty()) {
            return {};
        }
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const bool vector = reader.supportsOption(QImageIOHandler::ScaledSize) && path.endsWith(".svg"_L1, Qt::CaseInsensitive);
        QSize size = reader.size();
        if (vector && size.isValid()) {
            size *= m_pixelRatio;
        }
        if (size.width() > maxImageWidth) {
            size.scale(maxImageWidth, size.height(), Qt::KeepAspectRatio);
        }
        if (size.isValid() && size != reader.size()) {
            reader.setScaledSize(size);
        }
        QImage image = reader.read();
        if (vector) {
            image.setDevicePixelRatio(m_pixelRatio);
        }
        return image;
    }

private:
    qreal m_pixelRatio = 1;
};

class CodeColourer : public KSyntaxHighlighting::AbstractHighlighter
{
public:
    explicit CodeColourer(QTextDocument *document)
        : m_cursor(document)
    {
    }

    void colour(const QTextBlock &block)
    {
        m_start = block.position();
        m_state = highlightLine(block.text(), m_state);
    }

    void reset()
    {
        m_state = {};
    }

protected:
    void applyFormat(int offset, int length, const KSyntaxHighlighting::Format &format) override
    {
        if (length <= 0 || format.isDefaultTextStyle(theme())) {
            return;
        }
        QTextCharFormat charFormat;
        if (format.hasTextColor(theme())) {
            charFormat.setForeground(format.textColor(theme()));
        }
        if (format.isBold(theme())) {
            charFormat.setFontWeight(QFont::Bold);
        }
        if (format.isItalic(theme())) {
            charFormat.setFontItalic(true);
        }
        m_cursor.setPosition(m_start + offset);
        m_cursor.setPosition(m_start + offset + length, QTextCursor::KeepAnchor);
        m_cursor.mergeCharFormat(charFormat);
    }

private:
    QTextCursor m_cursor;
    KSyntaxHighlighting::State m_state;
    int m_start = 0;
};

std::pair<int, QString> codeBlock(const QTextBlock &block)
{
    const QString value = block.blockFormat().stringProperty(QTextFormat::BlockCodeLanguage);
    return {value.section(u':', 0, 0).toInt(), value.section(u':', 1)};
}

int listDepth(const QTextBlock &block)
{
    const QTextList *list = block.isValid() ? block.textList() : nullptr;
    return list ? list->format().indent() : 0;
}

bool isCode(const QTextCharFormat &format)
{
    return format.fontFixedPitch() || format.fontFamilies().toStringList().contains("monospace"_L1);
}

QString slugOf(const QString &heading)
{
    QString slug;
    for (const QChar character : heading.trimmed().toLower()) {
        if (character.isLetterOrNumber() || character.isMark() || character == u'-' || character == u'_') {
            slug += character;
        } else if (character.isSpace()) {
            slug += u'-';
        }
    }
    return slug;
}

void forTables(const QTextFrame *frame, const std::function<void(QTextTable *)> &visit)
{
    const QList<QTextFrame *> children = frame->childFrames();
    for (QTextFrame *child : children) {
        if (auto *table = qobject_cast<QTextTable *>(child)) {
            visit(table);
        }
        forTables(child, visit);
    }
}
}

MarkdownDocument::MarkdownDocument(QObject *parent)
    : QObject(parent)
{
}

void MarkdownDocument::classBegin()
{
    m_complete = false;
}

void MarkdownDocument::componentComplete()
{
    m_complete = true;
    apply();
}

TextFile *MarkdownDocument::textFile() const
{
    return m_file;
}

void MarkdownDocument::setTextFile(TextFile *textFile)
{
    if (m_file == textFile) {
        return;
    }
    if (m_file) {
        m_file->disconnect(this);
    }
    m_file = textFile;
    if (m_file) {
        connect(m_file, &TextFile::contentChanged, this, &MarkdownDocument::apply);
    }
    Q_EMIT textFileChanged();
    apply();
}

QQuickTextDocument *MarkdownDocument::document() const
{
    return m_document;
}

void MarkdownDocument::setDocument(QQuickTextDocument *document)
{
    if (m_document == document) {
        return;
    }
    m_document = document;
    Q_EMIT documentChanged();
    apply();
}

template<typename Value>
void MarkdownDocument::setField(Value MarkdownDocument::*field, Value value, void (MarkdownDocument::*signal)())
{
    if (this->*field == value) {
        return;
    }
    this->*field = value;
    Q_EMIT(this->*signal)();
    apply();
}

bool MarkdownDocument::isDark() const
{
    return m_dark;
}

void MarkdownDocument::setDark(bool dark)
{
    setField(&MarkdownDocument::m_dark, dark, &MarkdownDocument::darkChanged);
}

QColor MarkdownDocument::codeColor() const
{
    return m_codeColor;
}

void MarkdownDocument::setCodeColor(const QColor &color)
{
    setField(&MarkdownDocument::m_codeColor, color, &MarkdownDocument::codeColorChanged);
}

QColor MarkdownDocument::borderColor() const
{
    return m_borderColor;
}

void MarkdownDocument::setBorderColor(const QColor &color)
{
    setField(&MarkdownDocument::m_borderColor, color, &MarkdownDocument::borderColorChanged);
}

QColor MarkdownDocument::linkColor() const
{
    return m_linkColor;
}

void MarkdownDocument::setLinkColor(const QColor &color)
{
    setField(&MarkdownDocument::m_linkColor, color, &MarkdownDocument::linkColorChanged);
}

qreal MarkdownDocument::quoteIndent() const
{
    return m_quoteIndent;
}

void MarkdownDocument::setQuoteIndent(qreal indent)
{
    setField(&MarkdownDocument::m_quoteIndent, indent, &MarkdownDocument::quoteIndentChanged);
}

qreal MarkdownDocument::codePadding() const
{
    return m_codePadding;
}

void MarkdownDocument::setCodePadding(qreal padding)
{
    setField(&MarkdownDocument::m_codePadding, padding, &MarkdownDocument::codePaddingChanged);
}

qreal MarkdownDocument::pixelRatio() const
{
    return m_pixelRatio;
}

void MarkdownDocument::setPixelRatio(qreal ratio)
{
    setField(&MarkdownDocument::m_pixelRatio, ratio, &MarkdownDocument::pixelRatioChanged);
}

int MarkdownDocument::length() const
{
    return int(m_text.size());
}

QString MarkdownDocument::text() const
{
    return m_text;
}

QString MarkdownDocument::textBetween(int start, int end) const
{
    const int from = qBound(0, start, length());
    const int to = qBound(from, end, length());
    return m_text.sliced(from, to - from).remove(QChar::ObjectReplacementCharacter).remove(wordJoiner);
}

QPoint MarkdownDocument::lineAt(int position) const
{
    const auto endsLine = [](QChar character) {
        return character == u'\n' || character == u'\t';
    };
    int start = qBound(0, position, length());
    while (start > 0 && !endsLine(m_text.at(start - 1))) {
        --start;
    }
    int end = qBound(0, position, length());
    while (end < length() && !endsLine(m_text.at(end))) {
        ++end;
    }
    return {start, std::min(end + 1, length())};
}

int MarkdownDocument::headingPosition(const QString &name) const
{
    const auto found = m_headings.constFind(name);
    return found != m_headings.constEnd() ? found.value() : m_headings.value(name.toLower(), -1);
}

QUrl MarkdownDocument::externalUrl(const QString &href) const
{
    if (href.isEmpty() || href.startsWith(u'#') || !m_file) {
        return {};
    }
    const QUrl url = m_file->source().resolved(QUrl(href));
    const QString scheme = url.scheme().toLower();
    if (url.isValid() && (scheme == "http"_L1 || scheme == "https"_L1 || scheme == "mailto"_L1)) {
        return url;
    }
    return {};
}

QString MarkdownDocument::localMarkdownPath(const QString &href) const
{
    if (href.isEmpty() || href.startsWith(u'#') || !m_file) {
        return {};
    }
    const QUrl url = m_file->source().resolved(QUrl(href));
    if (!url.isLocalFile()) {
        return {};
    }
    const QString path = QDir::cleanPath(url.toLocalFile());
    if (!QFileInfo(path).isFile()) {
        return {};
    }
    return QMimeDatabase().mimeTypeForFile(path).inherits(u"text/markdown"_s) ? path : QString();
}

QString MarkdownDocument::linkFragment(const QString &href) const
{
    if (href.isEmpty()) {
        return {};
    }
    if (href.startsWith(u'#')) {
        return QUrl::fromPercentEncoding(href.sliced(1).toUtf8());
    }
    const QUrl url(href);
    return url.hasFragment() ? QUrl::fromPercentEncoding(url.fragment(QUrl::FullyEncoded).toUtf8()) : QString();
}

bool MarkdownDocument::isActionableLink(const QString &href) const
{
    if (href.isEmpty()) {
        return false;
    }
    if (href == m_cachedHref) {
        return m_cachedActionable;
    }
    bool actionable = false;
    if (href.startsWith(u'#')) {
        actionable = headingPosition(linkFragment(href)) >= 0;
    } else if (externalUrl(href).isValid()) {
        actionable = true;
    } else {
        const QString path = localMarkdownPath(href);
        if (!path.isEmpty()) {
            const QString current = m_file ? QDir::cleanPath(m_file->source().toLocalFile()) : QString();
            const QString fragment = linkFragment(href);
            actionable = path != current || fragment.isEmpty() || headingPosition(fragment) >= 0;
        }
    }
    m_cachedHref = href;
    m_cachedActionable = actionable;
    return actionable;
}

int MarkdownDocument::codeBlockOf(const QTextBlock &block)
{
    return block.blockFormat().intProperty(codeBlockProperty);
}

int MarkdownDocument::quoteLevelOf(const QTextBlock &block)
{
    return block.blockFormat().intProperty(QTextFormat::BlockQuoteLevel);
}

void MarkdownDocument::apply()
{
    if (!m_complete || !m_document || !m_file || !m_file->isReady()) {
        return;
    }
    auto *edit = qobject_cast<QQuickItem *>(m_document->parent());
    auto *content = new LocalDocument(edit, m_pixelRatio);
    content->setUndoRedoEnabled(false);
    content->setDocumentMargin(0);
    content->setIndentWidth(listIndent);
    content->setDefaultFont(m_document->textDocument()->defaultFont());

    const QUrl source = m_file->source();
    content->setHtml(markdownToHtml(m_file->text(), source));
    alignImages(content);
    formatBlocks(content);
    highlightCode(content);
    formatTables(content);
    const QString previousText = std::exchange(m_text, QString());
    readText(content);
    readHeadings(content);
    m_cachedHref.clear();
    m_cachedActionable = false;

    m_document->setTextDocument(content);
    delete m_content;
    m_content = content;
    if (m_text != previousText) {
        Q_EMIT textChanged();
    }
    Q_EMIT applied();
}

void MarkdownDocument::alignImages(QTextDocument *document)
{
    QTextCharFormat narrow;
    narrow.setProperty(QTextFormat::FontPixelSize, 1);
    QTextCursor cursor(document);
    cursor.beginEditBlock();
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        if (!needsImageSpacer(block)) {
            continue;
        }
        const QString text = block.text();
        for (qsizetype at = text.lastIndexOf(QChar::ObjectReplacementCharacter); at >= 0;
             at = at > 0 ? text.lastIndexOf(QChar::ObjectReplacementCharacter, at - 1) : -1) {
            cursor.setPosition(block.position() + int(at));
            cursor.insertText(QString(QChar(QChar::Nbsp)), narrow);
        }
    }
    cursor.endEditBlock();
}

void MarkdownDocument::formatBlocks(QTextDocument *document) const
{
    const QString fixedFamily = QFontInfo(QFontDatabase::systemFont(QFontDatabase::FixedFont)).family();
    QTextCursor cursor(document);
    cursor.beginEditBlock();
    int previousCode = 0;
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        const int code = codeBlock(block).first;
        QTextBlockFormat format = block.blockFormat();
        const int quote = int(format.leftMargin()) / htmlQuoteIndent;
        const bool rightToLeft = block.text().isRightToLeft();
        const int depth = listDepth(block);
        const bool opensInnerList = depth > 1 && listDepth(block.previous()) < depth;
        const bool beforeInnerList = depth > 0 && listDepth(block.next()) > depth;
        const bool opensFile = block.blockNumber() == 0;
        cursor.setPosition(block.position());
        if (code > 0 || quote > 0 || rightToLeft || opensInnerList || beforeInnerList || opensFile) {
            if (rightToLeft) {
                format.setLayoutDirection(Qt::RightToLeft);
            }
            if (opensInnerList || opensFile) {
                format.setTopMargin(0);
            }
            if (beforeInnerList) {
                format.setBottomMargin(0);
            }
            format.setProperty(QTextFormat::BlockQuoteLevel, quote);
            if (quote > 0) {
                format.setLeftMargin(rightToLeft ? 0 : quote * m_quoteIndent);
                format.setRightMargin(rightToLeft ? quote * m_quoteIndent : 0);
            }
            if (code > 0) {
                format.setProperty(codeBlockProperty, code);
                format.setNonBreakableLines(false);
                format.setLayoutDirection(Qt::LeftToRight);
                format.setLeftMargin(format.leftMargin() + m_codePadding);
                format.setRightMargin(format.rightMargin() + m_codePadding);
                const bool first = code != previousCode;
                const bool last = codeBlock(block.next()).first != code;
                format.setTopMargin(!first ? 0 : opensFile ? m_codePadding : m_codePadding * 2);
                format.setBottomMargin(last ? m_codePadding * 2 : 0);
            }
            cursor.setBlockFormat(format);
        }
        previousCode = code;

        struct Change {
            int start;
            int length;
            QTextCharFormat format;
        };
        QList<Change> changes;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            const QTextCharFormat current = fragment.charFormat();
            QTextCharFormat format;
            if (current.isImageFormat()) {
                QTextImageFormat image = current.toImageFormat();
                image.setMaximumWidth(QTextLength(QTextLength::PercentageLength, needsImageSpacer(block) ? alignedImageMaxPercent : 100));
                format = image;
            } else {
                if (isCode(current)) {
                    format.setFontFamilies({fixedFamily});
                    if (code == 0) {
                        format.setBackground(m_codeColor);
                    }
                }
                if (current.isAnchor() && !current.anchorHref().isEmpty()) {
                    format.setForeground(m_linkColor);
                }
            }
            if (format.propertyCount() > 0) {
                changes.append({fragment.position(), fragment.length(), format});
            }
        }
        for (const Change &change : std::as_const(changes)) {
            cursor.setPosition(change.start);
            cursor.setPosition(change.start + change.length, QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(change.format);
        }
    }
    cursor.endEditBlock();
}

void MarkdownDocument::highlightCode(QTextDocument *document) const
{
    CodeColourer colourer(document);
    colourer.setTheme(syntaxTheme(m_dark));
    QTextCursor cursor(document);
    cursor.beginEditBlock();
    int current = 0;
    bool known = false;
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        const auto [code, language] = codeBlock(block);
        if (code == 0) {
            continue;
        }
        if (code != current) {
            current = code;
            const KSyntaxHighlighting::Definition definition = definitionForLanguage(language);
            known = definition.isValid();
            colourer.setDefinition(definition);
            colourer.reset();
        }
        if (known) {
            colourer.colour(block);
        }
    }
    cursor.endEditBlock();
}

void MarkdownDocument::formatTables(QTextDocument *document) const
{
    forTables(document->rootFrame(), [this](QTextTable *table) {
        QTextTableFormat format = table->format();
        format.setBorderCollapse(true);
        format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
        format.setBorderBrush(m_borderColor);
        const QTextBlock before = table->document()->findBlock(std::max(0, table->firstPosition() - 2));
        format.setTopMargin(tableMargin + (codeBlockOf(before) > 0 ? m_codePadding : 0));
        table->setFormat(format);
    });
}

void MarkdownDocument::readText(const QTextDocument *document)
{
    m_text = document->toRawText();
    for (qsizetype at = 0; at < m_text.size(); ++at) {
        QChar &character = m_text[at];
        if (character == QChar::Nbsp) {
            const bool beforeImage = at + 1 < m_text.size() && m_text.at(at + 1) == QChar::ObjectReplacementCharacter;
            character = beforeImage ? wordJoiner : QChar(u' ');
        } else if (character == QChar::ParagraphSeparator || character == QChar::LineSeparator || character == QChar(0xfdd0) || character == QChar(0xfdd1)) {
            character = u'\n';
        }
    }
    forTables(document->rootFrame(), [this](const QTextTable *table) {
        for (int row = 0; row < table->rows(); ++row) {
            for (int column = 1; column < table->columns(); ++column) {
                const QTextTableCell cell = table->cellAt(row, column);
                const int separator = cell.firstPosition() - 1;
                if (cell.row() == row && cell.column() == column && separator >= 0 && separator < m_text.size()) {
                    m_text[separator] = u'\t';
                }
            }
        }
    });
}

void MarkdownDocument::readHeadings(const QTextDocument *document)
{
    m_headings.clear();
    QHash<QString, int> used;
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QStringList names = it.fragment().charFormat().anchorNames();
            for (const QString &name : names) {
                if (!m_headings.contains(name)) {
                    m_headings.insert(name, it.fragment().position());
                }
            }
        }
        if (block.blockFormat().headingLevel() == 0) {
            continue;
        }
        const QString slug = slugOf(block.text());
        const int repeated = used[slug]++;
        const QString name = repeated > 0 ? slug + u'-' + QString::number(repeated) : slug;
        if (!m_headings.contains(name)) {
            m_headings.insert(name, block.position());
        }
    }
}
