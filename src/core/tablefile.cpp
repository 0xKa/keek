#include "tablefile.h"

#include "textfile.h"
#include "textreader.h"

#include <QFileInfo>
#include <QFontMetricsF>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace
{
constexpr int alignmentSample = 200;
constexpr double numberShare = 0.8;
constexpr int widthSample = 500;
constexpr int measuredCells = 20000;
constexpr int fewestMeasuredRows = 10;
constexpr qsizetype measuredLength = 200;
constexpr qreal roundingRoom = 2;

QString onOneLine(QString text)
{
    if (text.contains(u'\n') || text.contains(u'\r')) {
        text.replace(u"\r\n"_s, u" "_s).replace(u'\n', u' ').replace(u'\r', u' ');
    }
    return text;
}

QString columnLetters(int column)
{
    QString letters;
    for (int rest = column + 1; rest > 0; rest = (rest - 1) / 26) {
        letters.prepend(QChar(u'A' + (rest - 1) % 26));
    }
    return letters;
}

QString quotedForPasting(QString cell)
{
    if (!cell.contains(u'\t') && !cell.contains(u'\n') && !cell.contains(u'\r') && !cell.startsWith(u'"')) {
        return cell;
    }
    return u'"' + cell.replace(u'"', u"\"\""_s) + u'"';
}
}

TableFile::TableFile(QObject *parent)
    : QObject(parent)
{
}

QUrl TableFile::source() const
{
    return m_source;
}

void TableFile::setSource(const QUrl &source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    Q_EMIT sourceChanged();
    load();
}

bool TableFile::isReady() const
{
    return m_ready;
}

bool TableFile::isTruncated() const
{
    return m_truncated;
}

bool TableFile::isTooLargeToCopy() const
{
    return m_tooLargeToCopy;
}

int TableFile::copyLimitMebibytes() const
{
    return int(TextFile::maxCopyBytes / (1024 * 1024));
}

QString TableFile::error() const
{
    return m_error;
}

int TableFile::recordCount() const
{
    return int(m_records.size());
}

int TableFile::rows() const
{
    return recordCount() - firstRow();
}

int TableFile::columns() const
{
    return m_columns;
}

int TableFile::firstRow() const
{
    return m_hasHeader ? 1 : 0;
}

QFont TableFile::font() const
{
    return m_font;
}

void TableFile::setFont(const QFont &font)
{
    if (m_font == font) {
        return;
    }
    m_font = font;
    Q_EMIT fontChanged();
    measure();
}

qreal TableFile::scale() const
{
    return m_scale;
}

void TableFile::setScale(qreal scale)
{
    if (scale <= 0 || qFuzzyCompare(m_scale, scale)) {
        return;
    }
    m_scale = scale;
    Q_EMIT scaleChanged();
    placeColumns();
}

qreal TableFile::padding() const
{
    return m_padding;
}

void TableFile::setPadding(qreal padding)
{
    if (qFuzzyCompare(m_padding + 1, padding + 1)) {
        return;
    }
    m_padding = padding;
    Q_EMIT paddingChanged();
    placeColumns();
}

qreal TableFile::maximumCellWidth() const
{
    return m_maximumCellWidth;
}

void TableFile::setMaximumCellWidth(qreal width)
{
    if (qFuzzyCompare(m_maximumCellWidth, width)) {
        return;
    }
    m_maximumCellWidth = width;
    Q_EMIT maximumCellWidthChanged();
    placeColumns();
}

qreal TableFile::totalWidth() const
{
    return m_columnStarts.constLast();
}

const QList<QStringList> &TableFile::records() const
{
    return m_records;
}

qreal TableFile::columnWidth(int column) const
{
    return column >= 0 && column < m_columns ? m_columnStarts.at(column + 1) - m_columnStarts.at(column) : 0;
}

qreal TableFile::columnStart(int column) const
{
    return m_columnStarts.at(std::clamp(column, 0, m_columns));
}

int TableFile::columnAt(qreal x) const
{
    const auto after = std::upper_bound(m_columnStarts.cbegin(), m_columnStarts.cend(), x);
    return std::clamp(int(after - m_columnStarts.cbegin()) - 1, 0, std::max(0, m_columns - 1));
}

QString TableFile::textBetween(int firstRecord, int firstColumn, int lastRecord, int lastColumn) const
{
    if (firstRecord < 0 || firstColumn < 0 || lastRecord >= recordCount() || firstRecord > lastRecord) {
        return {};
    }
    if (firstRecord == lastRecord && firstColumn == lastColumn) {
        return m_records.at(firstRecord).value(firstColumn);
    }
    QStringList lines;
    lines.reserve(lastRecord - firstRecord + 1);
    for (int record = firstRecord; record <= lastRecord; ++record) {
        QStringList cells;
        for (int column = firstColumn; column <= lastColumn; ++column) {
            cells.append(quotedForPasting(m_records.at(record).value(column)));
        }
        lines.append(cells.join(u'\t'));
    }
    return lines.join(u'\n');
}

QString TableFile::wholeText() const
{
    return m_ready ? readText(m_source.toLocalFile(), TextFile::maxCopyBytes).text : QString();
}

int TableFile::columnsWithin(qreal width) const
{
    int most = 0;
    int first = 0;
    for (int column = 0; column < m_columns; ++column) {
        while (m_columnStarts.at(column) - m_columnStarts.at(first + 1) >= width) {
            ++first;
        }
        most = std::max(most, column - first + 1);
    }
    return most;
}

QString TableFile::cellText(int record, int column) const
{
    if (column < 0 || column >= m_columns) {
        return {};
    }
    return record < 0 ? columnLetters(column) : onOneLine(m_records.value(record).value(column));
}

bool TableFile::isRightAligned(int record, int column) const
{
    return m_numberColumns.value(column) || (record >= 0 && m_records.value(record).value(column).isRightToLeft());
}

void TableFile::load()
{
    m_records.clear();
    m_error.clear();
    m_ready = false;
    m_truncated = false;
    m_tooLargeToCopy = false;
    m_hasHeader = false;
    m_columns = 0;

    if (!m_source.isEmpty()) {
        const QString path = m_source.toLocalFile();
        const TextContent content = readText(path, maxBytes);
        m_error = content.error;
        if (m_error.isEmpty()) {
            const TableContent table = parseTable(content.text, content.truncated);
            m_records = table.records;
            m_truncated = table.truncated;
            m_tooLargeToCopy = QFileInfo(path).size() > TextFile::maxCopyBytes;
            m_hasHeader = startsWithHeader(m_records);
            for (const QStringList &record : std::as_const(m_records)) {
                m_columns = std::max(m_columns, int(record.size()));
            }
            m_ready = true;
        }
    }

    findNumberColumns();
    measure();
    Q_EMIT contentChanged();
}

void TableFile::findNumberColumns()
{
    QList<int> filled(m_columns, 0);
    QList<int> numbers(m_columns, 0);
    const int end = std::min(recordCount(), firstRow() + alignmentSample);
    for (int record = firstRow(); record < end; ++record) {
        const QStringList &cells = m_records.at(record);
        for (int column = 0; column < cells.size(); ++column) {
            if (!cells.at(column).trimmed().isEmpty()) {
                ++filled[column];
                numbers[column] += isNumber(cells.at(column)) ? 1 : 0;
            }
        }
    }
    m_numberColumns.assign(m_columns, false);
    for (int column = 0; column < m_columns; ++column) {
        m_numberColumns[column] = numbers.at(column) > 0 && numbers.at(column) >= filled.at(column) * numberShare;
    }
}

void TableFile::measure()
{
    QFont bold = m_font;
    bold.setBold(true);
    const QFontMetricsF headerMetrics(bold);
    const QFontMetricsF metrics(m_font);
    m_textWidths.assign(m_columns, 0);
    for (int column = 0; column < m_columns; ++column) {
        m_textWidths[column] = headerMetrics.horizontalAdvance(cellText(firstRow() - 1, column).left(measuredLength));
    }
    const int sampled = m_columns > 0 ? std::clamp(measuredCells / m_columns, fewestMeasuredRows, widthSample) : 0;
    const int end = std::min(recordCount(), firstRow() + sampled);
    for (int record = firstRow(); record < end; ++record) {
        const QStringList &cells = m_records.at(record);
        for (int column = 0; column < cells.size(); ++column) {
            m_textWidths[column] = std::max(m_textWidths.at(column), metrics.horizontalAdvance(onOneLine(cells.at(column).left(measuredLength))));
        }
    }
    placeColumns();
}

void TableFile::placeColumns()
{
    m_columnStarts.assign(1, 0);
    m_columnStarts.reserve(m_columns + 1);
    for (const qreal textWidth : std::as_const(m_textWidths)) {
        const qreal width = std::ceil((std::min(textWidth, m_maximumCellWidth) + roundingRoom) * m_scale + m_padding * 2);
        m_columnStarts.append(m_columnStarts.constLast() + width);
    }
    Q_EMIT widthsChanged();
}
