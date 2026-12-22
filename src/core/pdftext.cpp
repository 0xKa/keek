#include "pdftext.h"

#include <QPdfDocument>
#include <QPdfLink>
#include <QPdfLinkModel>
#include <QPdfSelection>
#include <QPolygonF>

#include <algorithm>
#include <limits>

using namespace Qt::StringLiterals;

namespace
{
bool isAllowedPdfUrl(const QUrl &url)
{
    if (!url.isValid()) {
        return false;
    }
    const QString scheme = url.scheme().toLower();
    return scheme == "http"_L1 || scheme == "https"_L1 || scheme == "mailto"_L1;
}
constexpr qreal sameLineOverlap = 0.5;
constexpr qreal joinedGap = 0.5;

bool isWordCharacter(QChar character)
{
    return character.isLetterOrNumber() || character == u'_' || character.isMark();
}

qreal distanceOutside(qreal value, qreal low, qreal high)
{
    if (value < low) {
        return low - value;
    }
    if (value > high) {
        return value - high;
    }
    return 0;
}

bool continuesLine(const QRectF &before, const QRectF &box)
{
    const qreal height = std::min(before.height(), box.height());
    const qreal overlap = std::min(before.bottom(), box.bottom()) - std::max(before.top(), box.top());
    const qreal gap = std::max(before.left(), box.left()) - std::min(before.right(), box.right());
    return overlap > height * sameLineOverlap && gap < height * joinedGap;
}
}

QList<QRectF> joinedBoxes(const QPdfSelection &selection)
{
    QList<QRectF> boxes;
    const QList<QPolygonF> polygons = selection.bounds();
    for (const QPolygonF &polygon : polygons) {
        const QRectF box = polygon.boundingRect();
        if (!boxes.isEmpty() && continuesLine(boxes.constLast(), box)) {
            boxes.last() = boxes.constLast().united(box);
        } else {
            boxes.append(box);
        }
    }
    return boxes;
}

PdfText::PdfText(QObject *parent)
    : QObject(parent)
{
}

PdfText::~PdfText() = default;

QUrl PdfText::source() const
{
    return m_source;
}

void PdfText::setSource(const QUrl &source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    closeDocument();
    Q_EMIT sourceChanged();
}

QString PdfText::password() const
{
    return m_password;
}

void PdfText::setPassword(const QString &password)
{
    if (m_password == password) {
        return;
    }
    m_password = password;
    closeDocument();
    Q_EMIT passwordChanged();
}

void PdfText::closeDocument()
{
    m_document.reset();
    m_loaded = false;
    m_pages.clear();
}

QPdfDocument *PdfText::document()
{
    if (!m_loaded) {
        m_loaded = true;
        if (m_source.isLocalFile()) {
            auto document = std::make_unique<QPdfDocument>();
            document->setPassword(m_password);
            if (document->load(m_source.toLocalFile()) == QPdfDocument::Error::None) {
                m_document = std::move(document);
            }
        }
    }
    return m_document.get();
}

PdfText::Page *PdfText::page(int index)
{
    QPdfDocument *pdf = document();
    if (!pdf || index < 0 || index >= pdf->pageCount()) {
        return nullptr;
    }
    auto found = m_pages.find(index);
    if (found != m_pages.end()) {
        return &found.value();
    }

    Page page;
    page.text = pdf->getAllText(index).text();
    return &m_pages.insert(index, page).value();
}

PdfText::Page *PdfText::measuredPage(int index)
{
    Page *page = this->page(index);
    if (!page || page->measured) {
        return page;
    }
    page->measured = true;
    const qsizetype size = page->text.size();
    qsizetype start = 0;
    while (start <= size) {
        qsizetype end = start;
        while (end < size && page->text.at(end) != u'\r' && page->text.at(end) != u'\n') {
            ++end;
        }
        qsizetype next = end;
        if (next < size) {
            next += page->text.sliced(next).startsWith(u"\r\n") ? 2 : 1;
        }
        if (end > start) {
            Line line;
            line.start = int(start);
            line.end = int(end);
            line.next = int(next);
            line.box = document()->getSelectionAtIndex(index, line.start, line.end - line.start).boundingRectangle();
            if (!line.box.isEmpty()) {
                page->lines.append(line);
            }
        }
        if (next == end) {
            break;
        }
        start = next;
    }
    return page;
}

QRectF PdfText::characterBox(int pageIndex, Line &line, int index)
{
    auto found = line.characters.constFind(index);
    if (found != line.characters.constEnd()) {
        return found.value();
    }
    const QRectF box = document()->getSelectionAtIndex(pageIndex, index, 1).boundingRectangle();
    line.characters.insert(index, box);
    return box;
}

int PdfText::visibleCharacterNear(int pageIndex, Line &line, int index, int low, int high)
{
    for (int step = 0; step < high - low; ++step) {
        for (const int candidate : {index + step, index - step}) {
            if (candidate >= low && candidate < high && !characterBox(pageIndex, line, candidate).isEmpty()) {
                return candidate;
            }
        }
    }
    return -1;
}

bool PdfText::isRightToLeft(int pageIndex, Line &line)
{
    if (line.direction == 0) {
        const int first = visibleCharacterNear(pageIndex, line, line.start, line.start, line.end);
        const int last = visibleCharacterNear(pageIndex, line, line.end - 1, line.start, line.end);
        const bool rightToLeft =
            first >= 0 && last > first && characterBox(pageIndex, line, last).center().x() < characterBox(pageIndex, line, first).center().x();
        line.direction = rightToLeft ? -1 : 1;
    }
    return line.direction < 0;
}

int PdfText::pageCount()
{
    QPdfDocument *pdf = document();
    return pdf ? pdf->pageCount() : 0;
}

int PdfText::length(int page)
{
    const Page *found = this->page(page);
    return found ? int(found->text.size()) : 0;
}

int PdfText::indexAt(int page, QPointF point)
{
    Page *found = measuredPage(page);
    if (!found || found->lines.isEmpty()) {
        return 0;
    }

    Line *nearest = nullptr;
    qreal nearestVertical = std::numeric_limits<qreal>::max();
    qreal nearestHorizontal = std::numeric_limits<qreal>::max();
    for (Line &line : found->lines) {
        const qreal vertical = distanceOutside(point.y(), line.box.top(), line.box.bottom());
        const qreal horizontal = distanceOutside(point.x(), line.box.left(), line.box.right());
        if (vertical < nearestVertical || (vertical == nearestVertical && horizontal < nearestHorizontal)) {
            nearest = &line;
            nearestVertical = vertical;
            nearestHorizontal = horizontal;
        }
    }

    const bool rightToLeft = isRightToLeft(page, *nearest);
    int low = nearest->start;
    int high = nearest->end;
    while (low < high) {
        const int middle = visibleCharacterNear(page, *nearest, low + (high - low) / 2, low, high);
        if (middle < 0) {
            break;
        }
        const QRectF box = characterBox(page, *nearest, middle);
        const bool past = rightToLeft ? point.x() > box.center().x() : point.x() < box.center().x();
        if (past) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return low;
}

QPoint PdfText::wordAt(int page, int index)
{
    const Page *found = this->page(page);
    if (!found) {
        return {};
    }
    const QString &text = found->text;
    const int size = int(text.size());
    int at = std::clamp(index, 0, size);
    if ((at == size || !isWordCharacter(text.at(at))) && at > 0 && isWordCharacter(text.at(at - 1))) {
        --at;
    }
    if (at >= size) {
        return {size, size};
    }
    if (!isWordCharacter(text.at(at))) {
        return {at, at + 1};
    }
    int start = at;
    while (start > 0 && isWordCharacter(text.at(start - 1))) {
        --start;
    }
    int end = at;
    while (end < size && isWordCharacter(text.at(end))) {
        ++end;
    }
    return {start, end};
}

QPoint PdfText::lineAt(int page, int index)
{
    const Page *found = measuredPage(page);
    if (!found) {
        return {};
    }
    for (const Line &line : found->lines) {
        if (index >= line.start && index <= line.end) {
            return {line.start, line.next};
        }
    }
    return {index, index};
}

QString PdfText::text(int page, int from, int to)
{
    const Page *found = this->page(page);
    if (!found) {
        return {};
    }
    const int size = int(found->text.size());
    const int end = to < 0 ? size : std::min(to, size);
    const int start = std::clamp(from, 0, size);
    return end > start ? found->text.sliced(start, end - start) : QString();
}

QList<QRectF> PdfText::bounds(int page, int from, int to)
{
    const Page *found = this->page(page);
    if (!found) {
        return {};
    }
    const int size = int(found->text.size());
    const int end = to < 0 ? size : std::min(to, size);
    const int start = std::clamp(from, 0, size);
    if (end <= start) {
        return {};
    }
    return joinedBoxes(document()->getSelectionAtIndex(page, start, end - start));
}

const PdfText::Link *PdfText::linkAt(int index, QPointF point)
{
    Page *found = this->page(index);
    QPdfDocument *pdf = document();
    if (!found || !pdf) {
        return nullptr;
    }
    if (!found->linksLoaded) {
        found->linksLoaded = true;
        QPdfLinkModel model;
        model.setDocument(pdf);
        model.setPage(index);
        const int rows = model.rowCount(QModelIndex());
        for (int row = 0; row < rows; ++row) {
            const QPdfLink entry = model.data(model.index(row, 0), int(QPdfLinkModel::Role::Link)).value<QPdfLink>();
            if (entry.rectangles().isEmpty()) {
                continue;
            }
            if (isAllowedPdfUrl(entry.url())) {
                found->links.append({entry.rectangles(), entry.url(), -1, {}});
            } else if (!entry.url().isValid() && entry.page() >= 0 && entry.page() < pdf->pageCount()) {
                found->links.append({entry.rectangles(), {}, entry.page(), entry.location()});
            }
        }
    }
    for (const Link &link : std::as_const(found->links)) {
        for (const QRectF &box : link.boxes) {
            if (box.contains(point)) {
                return &link;
            }
        }
    }
    return nullptr;
}

QUrl PdfText::linkUrlAt(int page, QPointF point)
{
    const Link *link = linkAt(page, point);
    return link ? link->url : QUrl();
}

int PdfText::linkPageAt(int page, QPointF point)
{
    const Link *link = linkAt(page, point);
    return link ? link->targetPage : -1;
}

QPointF PdfText::linkLocationAt(int page, QPointF point)
{
    const Link *link = linkAt(page, point);
    return link ? link->targetLocation : QPointF();
}

QList<QRectF> PdfText::linkBoundsAt(int page, QPointF point)
{
    const Link *link = linkAt(page, point);
    return link ? link->boxes : QList<QRectF>();
}
