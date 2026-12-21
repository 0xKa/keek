#include "markdownhtml.h"

#include <QByteArray>
#include <QFileInfo>
#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocumentFragment>

#include <md4c-html.h>

#include <optional>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
struct Tag {
    QString name;
    bool closing = false;
    QList<std::pair<QString, QString>> attributes;
    qsizetype end = 0;

    QString value(QLatin1StringView wanted) const
    {
        for (const auto &[name, value] : attributes) {
            if (name == wanted) {
                return value;
            }
        }
        return {};
    }

    bool has(QLatin1StringView wanted) const
    {
        for (const auto &attribute : attributes) {
            if (attribute.first == wanted) {
                return true;
            }
        }
        return false;
    }
};

bool isNameCharacter(QChar character)
{
    return character.isLetterOrNumber() || character == u'-' || character == u':' || character == u'_';
}

qsizetype skipSpaces(QStringView html, qsizetype at)
{
    while (at < html.size() && html.at(at).isSpace()) {
        ++at;
    }
    return at;
}

std::optional<Tag> readTag(QStringView html, qsizetype at)
{
    Tag tag;
    qsizetype next = at + 1;
    if (next < html.size() && html.at(next) == u'/') {
        tag.closing = true;
        ++next;
    }
    qsizetype start = next;
    while (next < html.size() && isNameCharacter(html.at(next))) {
        ++next;
    }
    if (next == start || !html.at(start).isLetter()) {
        return {};
    }
    tag.name = html.sliced(start, next - start).toString().toLower();

    while (true) {
        next = skipSpaces(html, next);
        if (next >= html.size()) {
            return {};
        }
        if (html.at(next) == u'>') {
            tag.end = next + 1;
            return tag;
        }
        start = next;
        while (next < html.size() && isNameCharacter(html.at(next))) {
            ++next;
        }
        if (next == start) {
            ++next;
            continue;
        }
        const QString name = html.sliced(start, next - start).toString().toLower();
        const qsizetype equals = skipSpaces(html, next);
        if (equals >= html.size() || html.at(equals) != u'=') {
            tag.attributes.append({name, QString()});
            continue;
        }
        next = skipSpaces(html, equals + 1);
        if (next >= html.size()) {
            return {};
        }
        const QChar quote = html.at(next);
        if (quote == u'"' || quote == u'\'') {
            const qsizetype close = html.indexOf(quote, next + 1);
            if (close < 0) {
                return {};
            }
            tag.attributes.append({name, html.sliced(next + 1, close - next - 1).toString()});
            next = close + 1;
        } else {
            start = next;
            while (next < html.size() && !html.at(next).isSpace() && html.at(next) != u'>') {
                ++next;
            }
            tag.attributes.append({name, html.sliced(start, next - start).toString()});
        }
    }
}

const QSet<QString> &hiddenElements()
{
    static const QSet<QString> names = {u"style"_s, u"script"_s, u"title"_s, u"head"_s, u"iframe"_s, u"object"_s, u"svg"_s, u"template"_s};
    return names;
}

const QHash<QString, QString> &shownElements()
{
    static const QHash<QString, QString> names = [] {
        QHash<QString, QString> shown = {{u"kbd"_s, u"code"_s},
                                         {u"samp"_s, u"code"_s},
                                         {u"tt"_s, u"code"_s},
                                         {u"var"_s, u"i"_s},
                                         {u"del"_s, u"s"_s},
                                         {u"strike"_s, u"s"_s},
                                         {u"ins"_s, u"u"_s}};
        for (const QLatin1StringView name :
             {"p"_L1,     "h1"_L1,    "h2"_L1,    "h3"_L1,   "h4"_L1,     "h5"_L1,      "h6"_L1,    "ul"_L1,     "ol"_L1,        "li"_L1,
              "dl"_L1,    "dt"_L1,    "dd"_L1,    "a"_L1,    "em"_L1,     "i"_L1,       "b"_L1,     "strong"_L1, "s"_L1,         "u"_L1,
              "sub"_L1,   "sup"_L1,   "small"_L1, "br"_L1,   "hr"_L1,     "tr"_L1,      "th"_L1,    "td"_L1,     "div"_L1,       "span"_L1,
              "thead"_L1, "tbody"_L1, "tfoot"_L1, "code"_L1, "center"_L1, "caption"_L1, "table"_L1, "pre"_L1,    "blockquote"_L1}) {
            shown.insert(name, name);
        }
        return shown;
    }();
    return names;
}

QString attributesOf(const Tag &tag)
{
    static const QSet<QString> allowed = {u"align"_s, u"href"_s, u"name"_s, u"id"_s, u"colspan"_s, u"rowspan"_s, u"start"_s, u"width"_s, u"height"_s};
    QString text;
    for (const auto &[name, value] : tag.attributes) {
        if (allowed.contains(name) && !value.isEmpty()) {
            text += u' ' + name + u"=\""_s + QString(value).replace(u'"', "&quot;"_L1) + u'"';
        }
    }
    return text;
}

QString unescaped(const QString &value)
{
    return value.contains(u'&') ? QTextDocumentFragment::fromHtml(value).toPlainText() : value;
}

class HtmlCleaner
{
public:
    HtmlCleaner(QStringView html, const QUrl &base)
        : m_html(html)
        , m_base(base)
    {
        m_result.reserve(html.size());
    }

    QString clean()
    {
        qsizetype at = 0;
        while (at < m_html.size()) {
            const qsizetype next = m_html.indexOf(u'<', at);
            if (next < 0) {
                m_result += m_html.sliced(at);
                break;
            }
            m_result += m_html.sliced(at, next - at);
            at = afterMarkup(next);
        }
        return m_result;
    }

private:
    qsizetype after(QStringView text, qsizetype from) const
    {
        const qsizetype found = m_html.indexOf(text, from, Qt::CaseInsensitive);
        return found < 0 ? -1 : found + text.size();
    }

    qsizetype afterMarkup(qsizetype at)
    {
        const QStringView rest = m_html.sliced(at);
        if (rest.startsWith("<!--"_L1)) {
            const qsizetype end = after(u"-->", at + 4);
            return end < 0 ? m_html.size() : end;
        }
        if (rest.startsWith("<!"_L1) || rest.startsWith("<?"_L1)) {
            const qsizetype end = after(u">", at);
            return end < 0 ? m_html.size() : end;
        }
        const std::optional<Tag> tag = readTag(m_html, at);
        if (!tag) {
            m_result += "&lt;"_L1;
            return at + 1;
        }
        if (hiddenElements().contains(tag->name)) {
            return tag->closing || m_unclosed.contains(tag->name) ? tag->end : afterHidden(*tag);
        }
        return write(*tag);
    }

    qsizetype afterHidden(const Tag &tag)
    {
        const qsizetype name = after(QString(u"</"_s + tag.name), tag.end);
        const qsizetype end = name < 0 ? -1 : after(u">", name);
        if (end < 0) {
            m_unclosed.insert(tag.name);
            return tag.end;
        }
        return end;
    }

    qsizetype write(const Tag &tag)
    {
        if (tag.name == "img"_L1) {
            writeImage(tag);
            return tag.end;
        }
        if (tag.name == "summary"_L1) {
            m_result += tag.closing ? "</b></p>"_L1 : "<p><b>"_L1;
            return tag.end;
        }
        const auto shown = shownElements().constFind(tag.name);
        if (shown == shownElements().constEnd()) {
            return tag.end;
        }
        if (tag.closing) {
            m_result += u"</"_s + shown.value() + u'>';
            return tag.end;
        }
        if (tag.name == "pre"_L1) {
            return writeCode(tag);
        }
        if (tag.name == "table"_L1) {
            m_result += u"<table border=\"1\" cellspacing=\"0\" cellpadding=\"6\""_s + attributesOf(tag) + u'>';
            return tag.end;
        }
        if (tag.name == "li"_L1 && tag.value("class"_L1) == "task-list-item"_L1) {
            const std::optional<Tag> box = readTag(m_html, tag.end);
            const bool checked = box && box->name == "input"_L1 && box->has("checked"_L1);
            m_result += checked ? "<li class=\"checked\">"_L1 : "<li class=\"unchecked\">"_L1;
            return tag.end;
        }
        m_result += u'<' + shown.value() + attributesOf(tag) + u'>';
        return tag.end;
    }

    qsizetype writeCode(const Tag &tag)
    {
        qsizetype end = tag.end;
        QString language;
        if (m_html.sliced(end).startsWith("<code"_L1)) {
            if (const std::optional<Tag> code = readTag(m_html, end)) {
                end = code->end;
                language = code->value("class"_L1);
                if (language.startsWith("language-"_L1)) {
                    language.remove(0, 9);
                }
            }
        }
        language.replace(u'"', QString());
        m_result += u"<pre class=\"language-%1:%2\">"_s.arg(QString::number(++m_codeBlocks), language);
        return end;
    }

    void writeImage(const Tag &tag)
    {
        const QUrl url = m_base.resolved(QUrl(unescaped(tag.value("src"_L1))));
        if (localImagePath(url).isEmpty()) {
            m_result += tag.value("alt"_L1).toHtmlEscaped().replace("&amp;"_L1, "&"_L1);
            return;
        }
        m_result += u"<img src=\""_s + url.toString(QUrl::FullyEncoded).toHtmlEscaped() + u'"';
        for (const QLatin1StringView side : {"width"_L1, "height"_L1}) {
            const QString size = tag.value(side);
            bool isNumber = false;
            const int pixels = size.endsWith("px"_L1) ? size.chopped(2).toInt(&isNumber) : size.toInt(&isNumber);
            if (isNumber && pixels > 0) {
                m_result += u" %1=\"%2\""_s.arg(side).arg(pixels);
            }
        }
        m_result += u'>';
    }

    QStringView m_html;
    QUrl m_base;
    QString m_result;
    QSet<QString> m_unclosed;
    int m_codeBlocks = 0;
};
}

QString withoutFrontMatter(const QString &markdown)
{
    static const QRegularExpression frontMatter(uR"(\A---[ \t]*\r?\n(?:[ \t]*\r?\n|#[^\n]*\n)*[\w-]+[ \t]*:.*?\n(?:---|\.\.\.)[ \t]*(?:\r?\n|\z))"_s,
                                                QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = frontMatter.match(markdown);
    return match.hasMatch() ? markdown.sliced(match.capturedEnd()) : markdown;
}

QString markdownToHtml(const QString &markdown, const QUrl &base)
{
    const QByteArray source = withoutFrontMatter(markdown).toUtf8();
    QByteArray html;
    html.reserve(source.size() * 2);
    const auto append = [](const MD_CHAR *text, MD_SIZE size, void *target) {
        static_cast<QByteArray *>(target)->append(text, qsizetype(size));
    };
    md_html(source.constData(), MD_SIZE(source.size()), append, &html, MD_DIALECT_GITHUB, 0);
    return HtmlCleaner(QString::fromUtf8(html), base).clean();
}

QString localImagePath(const QUrl &image)
{
    if (!image.isLocalFile()) {
        return {};
    }
    const QString path = image.toLocalFile();
    return QFileInfo(path).isFile() ? path : QString();
}
