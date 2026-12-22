#include "tableparser.h"

#include <QHash>

#include <algorithm>
#include <array>

namespace
{
constexpr std::array delimiters{QChar(u'\t'), QChar(u';'), QChar(u'|'), QChar(u',')};
constexpr qsizetype sampleLength = 64 * 1024;
constexpr qsizetype sampleRecords = 50;
constexpr qsizetype longestCutCell = 64 * 1024;
constexpr int firstPlausibleYear = 1800;
constexpr int lastPlausibleYear = 2200;

class Parser
{
public:
    Parser(QStringView text, QChar delimiter, bool cut, TableLimits limits, qsizetype maxRecords = -1)
        : m_text(text)
        , m_delimiter(delimiter)
        , m_cut(cut)
        , m_limits(limits)
        , m_maxRecords(maxRecords)
    {
    }

    TableContent parse()
    {
        while (m_position < m_text.size()) {
            if ((m_maxRecords >= 0 && m_content.records.size() >= m_maxRecords) || m_cells >= m_limits.cells) {
                m_content.truncated = true;
                break;
            }
            if (!readRecord()) {
                break;
            }
        }
        m_content.delimiter = m_delimiter;
        m_content.truncated = m_content.truncated || m_cut;
        return m_content;
    }

private:
    bool atLineEnd() const
    {
        return m_position < m_text.size() && (m_text.at(m_position) == u'\n' || m_text.at(m_position) == u'\r');
    }

    void skipLineEnd()
    {
        m_position += m_text.sliced(m_position).startsWith(u"\r\n") ? 2 : 1;
    }

    bool readRecord()
    {
        QStringList record;
        while (true) {
            QString cell;
            if (!readCell(cell)) {
                return false;
            }
            if (record.size() < m_limits.columns) {
                record.append(cell);
            } else {
                m_content.truncated = true;
            }
            if (m_position >= m_text.size()) {
                break;
            }
            if (atLineEnd()) {
                skipLineEnd();
                break;
            }
            ++m_position;
        }
        if (record.size() > 1 || !record.constFirst().trimmed().isEmpty()) {
            m_cells += record.size();
            m_content.records.append(record);
        }
        return true;
    }

    bool readCell(QString &cell)
    {
        if (!m_ignoreQuotes && m_position < m_text.size() && m_text.at(m_position) == u'"') {
            const qsizetype start = m_position;
            if (readQuoted(cell)) {
                cell += readPlain();
                return true;
            }
            if (m_cut && m_text.size() - start < longestCutCell) {
                return false;
            }
            m_ignoreQuotes = true;
            m_position = start;
            cell.clear();
        }
        cell = readPlain().toString();
        return true;
    }

    bool readQuoted(QString &cell)
    {
        ++m_position;
        while (true) {
            const qsizetype quote = m_text.indexOf(u'"', m_position);
            if (quote < 0) {
                return false;
            }
            cell += m_text.sliced(m_position, quote - m_position);
            m_position = quote + 1;
            if (m_position >= m_text.size() || m_text.at(m_position) != u'"') {
                return true;
            }
            cell += u'"';
            ++m_position;
        }
    }

    QStringView readPlain()
    {
        const qsizetype start = m_position;
        while (m_position < m_text.size() && m_text.at(m_position) != m_delimiter && !atLineEnd()) {
            ++m_position;
        }
        return m_text.sliced(start, m_position - start);
    }

    QStringView m_text;
    QChar m_delimiter;
    bool m_cut;
    TableLimits m_limits;
    qsizetype m_maxRecords;
    qsizetype m_position = 0;
    qsizetype m_cells = 0;
    bool m_ignoreQuotes = false;
    TableContent m_content;
};

QChar likelyDelimiter(QStringView text)
{
    const bool cut = text.size() > sampleLength;
    const QStringView sample = text.first(std::min(text.size(), sampleLength));
    QChar best = u',';
    double bestShare = 0;
    for (const QChar delimiter : delimiters) {
        const QList<QStringList> records = Parser(sample, delimiter, cut, {}, sampleRecords).parse().records;
        QHash<qsizetype, int> counts;
        int most = 0;
        for (const QStringList &record : records) {
            if (record.size() > 1) {
                most = std::max(most, ++counts[record.size()]);
            }
        }
        const double share = records.isEmpty() ? 0 : double(most) / double(records.size());
        if (share > bestShare) {
            best = delimiter;
            bestShare = share;
        }
    }
    return best;
}

bool isYear(QStringView text)
{
    bool ok = false;
    const int year = text.trimmed().toInt(&ok);
    return ok && text.trimmed().size() == 4 && year >= firstPlausibleYear && year <= lastPlausibleYear;
}
}

TableContent parseTable(QStringView text, bool textTruncated, TableLimits limits)
{
    if (text.size() >= 5 && text.startsWith(u"sep=", Qt::CaseInsensitive) && (text.size() == 5 || text.at(5) == u'\n' || text.at(5) == u'\r')) {
        const QChar delimiter = text.at(4);
        const qsizetype lineEnd = text.indexOf(u'\n');
        return Parser(lineEnd < 0 ? QStringView() : text.sliced(lineEnd + 1), delimiter, textTruncated, limits).parse();
    }
    return Parser(text, likelyDelimiter(text), textTruncated, limits).parse();
}

bool isNumber(QStringView text)
{
    text = text.trimmed();
    if (text.startsWith(u'+') || text.startsWith(u'-') || text.startsWith(QChar(0x2212))) {
        text = text.sliced(1);
    }
    while (!text.isEmpty() && text.front().category() == QChar::Symbol_Currency) {
        text = text.sliced(1).trimmed();
    }
    while (!text.isEmpty() && (text.back().category() == QChar::Symbol_Currency || text.back() == u'%')) {
        text = text.chopped(1).trimmed();
    }
    if (text.isEmpty() || !(text.front().isDigit() || text.front() == u'.' || text.front() == u',') || !text.back().isDigit()) {
        return false;
    }
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar character = text.at(i);
        const bool separator = character == u'.' || character == u',' || character == u'\'' || character.isSpace();
        const bool exponent = i > 0 && (character == u'e' || character == u'E') && text.at(i - 1).isDigit() && text.count(character) == 1;
        const bool exponentSign = i > 0 && (character == u'-' || character == u'+') && (text.at(i - 1) == u'e' || text.at(i - 1) == u'E');
        if (!character.isDigit() && !separator && !exponent && !exponentSign) {
            return false;
        }
    }
    return true;
}

bool startsWithHeader(const QList<QStringList> &records)
{
    return records.size() > 1 && std::none_of(records.constFirst().cbegin(), records.constFirst().cend(), [](const QString &cell) {
               return isNumber(cell) && !isYear(cell);
           });
}
