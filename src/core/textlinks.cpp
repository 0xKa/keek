#include "textlinks.h"

#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace
{
bool isUrlStop(QChar character)
{
    if (character.isSpace() || character.unicode() < 0x20 || character.unicode() == 0x7f) {
        return true;
    }
    switch (character.unicode()) {
    case '<':
    case '>':
    case '"':
    case '\'':
    case '`':
        return true;
    default:
        return false;
    }
}

bool isUnmatchedClosing(QStringView text, QChar closing)
{
    QChar opening;
    switch (closing.unicode()) {
    case ')':
        opening = u'(';
        break;
    case ']':
        opening = u'[';
        break;
    case '}':
        opening = u'{';
        break;
    default:
        return false;
    }
    int depth = 0;
    for (const QChar character : text) {
        if (character == opening) {
            ++depth;
        } else if (character == closing) {
            --depth;
        }
    }
    return depth < 0;
}

bool isTrailingPunctuation(QChar character)
{
    switch (character.unicode()) {
    case '.':
    case ',':
    case ';':
    case ':':
    case '!':
    case '?':
        return true;
    default:
        return false;
    }
}

qsizetype trimmedEnd(QStringView line, qsizetype start, qsizetype end)
{
    while (end > start) {
        const QChar last = line.at(end - 1);
        if (isTrailingPunctuation(last) || isUnmatchedClosing(line.sliced(start, end - start), last)) {
            --end;
        } else {
            break;
        }
    }
    return end;
}

bool isValidLink(const QUrl &url)
{
    if (!url.isValid()) {
        return false;
    }
    const QString scheme = url.scheme().toLower();
    if (scheme == "http"_L1 || scheme == "https"_L1) {
        return !url.host().isEmpty();
    }
    if (scheme == "mailto"_L1) {
        const QString address = url.path();
        const qsizetype at = address.indexOf(u'@');
        return at > 0 && at + 1 < address.size() && !address.contains(u' ');
    }
    return false;
}
}

std::optional<TextLink> textLinkAt(QStringView line, int offset)
{
    if (offset < 0 || offset >= line.size()) {
        return {};
    }
    static const QRegularExpression schemePattern(uR"((?:^|(?<![\p{L}\p{N}_]))(?:https?://|mailto:))"_s, QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatchIterator it = schemePattern.globalMatchView(line);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const qsizetype start = match.capturedStart();
        if (start > offset) {
            break;
        }
        qsizetype end = match.capturedEnd();
        while (end < line.size() && !isUrlStop(line.at(end))) {
            ++end;
        }
        end = trimmedEnd(line, start, end);
        if (offset < start || offset >= end) {
            continue;
        }
        const QUrl url(line.sliced(start, end - start).toString(), QUrl::StrictMode);
        if (isValidLink(url)) {
            return TextLink{int(start), int(end), url};
        }
    }
    return {};
}
