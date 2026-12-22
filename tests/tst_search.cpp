#include "controller.h"
#include "defaultsettings.h"
#include "fixtures.h"
#include "matchhighlights.h"
#include "pdfpagematches.h"
#include "pdfsearch.h"
#include "popupwindow.h"
#include "testenvironment.h"
#include "textfile.h"
#include "textsearch.h"
#include "textsettings.h"

#include <QClipboard>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonObject>
#include <QPainter>
#include <QPdfWriter>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <algorithm>
#include <functional>
#include <memory>

using namespace Qt::StringLiterals;

namespace
{
QString status(const Controller &controller)
{
    return controller.state()["status"_L1].toString();
}

bool showActive(Controller &controller, const QStringList &paths)
{
    controller.show(paths);
    if (!QTest::qWaitFor([&controller] {
            return status(controller) == u"ready"_s;
        })) {
        return false;
    }
    QQuickWindow *window = controller.window()->quickWindow();
    window->requestActivate();
    return QTest::qWaitForWindowActive(window);
}

QQuickItem *find(QQuickItem *item, const std::function<bool(QQuickItem *)> &matches)
{
    if (!item->isVisible() || item->opacity() <= 0) {
        return nullptr;
    }
    if (matches(item)) {
        return item;
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = find(child, matches)) {
            return found;
        }
    }
    return nullptr;
}

QQuickItem *named(const Controller &controller, const QString &name)
{
    return find(controller.window()->quickWindow()->contentItem(), [&name](QQuickItem *item) {
        return item->objectName() == name;
    });
}

QString result(const Controller &controller)
{
    const QQuickItem *item = named(controller, u"searchResult"_s);
    return item ? item->property("text").toString() : u"closed"_s;
}

QString query(const Controller &controller)
{
    const QQuickItem *item = named(controller, u"searchField"_s);
    return item ? item->property("text").toString() : QString();
}

void type(QQuickWindow *window, const QString &text)
{
    for (const QChar character : text) {
        QTest::keyClick(window, character.toLatin1());
    }
}

void click(QQuickWindow *window, const QQuickItem *item)
{
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
}

QString copied(QQuickWindow *window)
{
    QGuiApplication::clipboard()->clear();
    QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
    return QGuiApplication::clipboard()->text();
}

QString write(const QTemporaryDir &dir, const QString &name, const QByteArray &content)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return {};
    }
    file.write(content);
    return path;
}

QByteArray numberedLines(int count)
{
    QByteArray content;
    for (int i = 1; i <= count; ++i) {
        content += "line " + QByteArray::number(i) + "\n";
    }
    return content;
}

QString writePdf(const QTemporaryDir &dir, const QString &name, const QList<QStringList> &pages)
{
    const QString path = dir.filePath(name);
    QPdfWriter writer(path);
    writer.setResolution(72);
    QPainter painter(&writer);
    painter.setFont(QFont(u"Noto Sans"_s, 10));
    for (qsizetype page = 0; page < pages.size(); ++page) {
        if (page > 0) {
            writer.newPage();
        }
        for (qsizetype line = 0; line < pages.at(page).size(); ++line) {
            painter.drawText(QPointF(20, 40 + 14 * line), pages.at(page).at(line));
        }
    }
    return path;
}

QQuickItem *pdfPage(const Controller &controller, int index)
{
    return find(controller.window()->quickWindow()->contentItem(), [index](QQuickItem *item) {
        return item->property("paper").value<QQuickItem *>() && item->property("index").toInt() == index;
    });
}

QList<QRectF> matchBoxes(const Controller &controller, int index)
{
    const QQuickItem *page = pdfPage(controller, index);
    const auto *matches = page ? page->findChild<PdfPageMatches *>(u"pdfPageMatches"_s) : nullptr;
    return matches ? matches->boxes() : QList<QRectF>();
}

void saveOutput(const Controller &controller, const QString &name)
{
    QDir().mkpath(QStringLiteral(KEEK_TEST_OUTPUT_DIR));
    controller.window()->quickWindow()->grabWindow().save(QStringLiteral(KEEK_TEST_OUTPUT_DIR "/") + name);
}
}

class SearchTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"Error:|Binding loop"_s));
    }

    void cleanup()
    {
        restoreDefaultSettings();
    }

    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
    }

    void textSearchCountsPositionsAsTheDocumentDoes()
    {
        QTemporaryDir dir;
        TextFile file;
        file.setSource(QUrl::fromLocalFile(write(dir, u"windows.txt"_s, "one cat\r\ntwo\r\nCat catcat\r\n")));
        TextSearch search;
        search.setTextFile(&file);
        search.setQuery(u"cat"_s);
        const QList<SearchMatch> expected = {{0, 4, 7}, {0, 12, 15}, {0, 16, 19}, {0, 19, 22}};
        QCOMPARE(search.matches(), expected);
        for (const SearchMatch &match : search.matches()) {
            QCOMPARE(file.textBetween(match.piece, match.start, match.piece, match.end).toLower(), u"cat"_s);
        }

        search.setMatchCase(true);
        QCOMPARE(search.count(), 3);
        search.setQuery(u"Cat"_s);
        QCOMPARE(search.count(), 1);
        search.setQuery({});
        QCOMPARE(search.count(), 0);
        QCOMPARE(search.current(), -1);
    }

    void textSearchStartsFromThePlaceItIsGivenAndWraps()
    {
        QTemporaryDir dir;
        TextFile file;
        file.setSource(QUrl::fromLocalFile(write(dir, u"long.txt"_s, numberedLines(1000))));
        QVERIFY(file.isChunked());
        TextSearch search;
        search.setTextFile(&file);
        QSignalSpy chosen(&search, &SearchResults::matchChosen);
        QSignalSpy lost(&search, &SearchResults::matchLost);

        search.startFrom(3, 0);
        search.setQuery(u"line 5"_s);
        QCOMPARE(search.count(), 111);
        QCOMPARE(search.currentPiece(), 4);
        QCOMPARE(chosen.count(), 1);
        search.previous();
        QCOMPARE(search.currentPiece(), 0);
        search.setQuery(u"line 999"_s);
        QCOMPARE(search.current(), 0);
        QCOMPARE(search.currentPiece(), 9);
        search.next();
        QCOMPARE(search.current(), 0);

        search.startFrom(9, 890);
        QCOMPARE(search.current(), -1);
        search.setQuery(u"line 1"_s);
        QCOMPARE(search.currentPiece(), 9);
        search.next();
        QCOMPARE(search.current(), 0);
        QCOMPARE(lost.count(), 0);
        search.setQuery(u"no such line"_s);
        QCOMPARE(search.current(), -1);
        QCOMPARE(lost.count(), 1);
    }

    void searchingTheLargestPreviewIsFast()
    {
        QTemporaryDir dir;
        TextFile file;
        file.setSource(QUrl::fromLocalFile(write(dir, u"huge.txt"_s, QByteArray("some words on a line\r\n").repeated(40000))));
        QVERIFY(file.isTruncated());
        TextSearch search;
        search.setTextFile(&file);
        QElapsedTimer timer;
        timer.start();
        search.setQuery(u"o"_s);
        const qint64 elapsed = timer.elapsed();
        QVERIFY(search.count() > 60000);
        QVERIFY2(elapsed < 500, qPrintable(QString::number(elapsed)));
    }

    void ctrlFSearchesAsYouTypeWithoutResizingThePopup()
    {
        Controller controller;
        const QString path = fixture(u"text-script.py"_s);
        QVERIFY(showActive(controller, {path}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QSize size = window->size();
        QCOMPARE(result(controller), u"closed"_s);

        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QCOMPARE(result(controller), QString());
        type(window, u"nap"_s);
        QCOMPARE(query(controller), u"nap"_s);
        QCOMPARE(result(controller), u"1 of 10"_s);
        QCOMPARE(copied(window), u"nap"_s);
        QCOMPARE(window->size(), size);

        const auto *highlights = qobject_cast<MatchHighlights *>(named(controller, u"matchHighlights"_s));
        QVERIFY(highlights);
        QTRY_VERIFY(highlights->boxes().size() >= 8);
        saveOutput(controller, u"search-text.png"_s);

        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(result(controller), u"2 of 10"_s);
        QTest::keyClick(window, Qt::Key_F3);
        QCOMPARE(result(controller), u"3 of 10"_s);
        QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
        QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        QCOMPARE(result(controller), u"10 of 10"_s);
        QVERIFY(controller.window()->isVisible());
        QCOMPARE(controller.currentFile(), path);

        type(window, u"zz"_s);
        QCOMPARE(result(controller), u"No matches"_s);
        saveOutput(controller, u"search-none.png"_s);
        QCOMPARE(copied(window), path);
        QTest::keyClick(window, Qt::Key_Backspace);
        QTest::keyClick(window, Qt::Key_Backspace);
        QCOMPARE(result(controller), u"10 of 10"_s);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(window->size(), size);
    }

    void escClosesTheSearchBeforeThePopup()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"text-script.py"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"in p"_s);
        QCOMPARE(query(controller), u"in p"_s);
        QVERIFY(controller.window()->isVisible());
        QVERIFY(!controller.isPinned());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(controller.window()->isVisible());
        QCOMPARE(result(controller), u"closed"_s);

        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QCOMPARE(query(controller), u"in p"_s);
        type(window, u"best"_s);
        QCOMPARE(query(controller), u"best"_s);
        QCOMPARE(result(controller), u"1 of 3"_s);
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(copied(window), u"best"_s);

        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!controller.window()->isVisible());
        QVERIFY(showActive(controller, {fixture(u"text-script.py"_s)}));
        QCOMPARE(result(controller), u"closed"_s);
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QCOMPARE(query(controller), QString());
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(!controller.window()->isVisible());
    }

    void matchCaseNarrowsTheMatches()
    {
        QTemporaryDir dir;
        Controller controller;
        QVERIFY(showActive(controller, {write(dir, u"case.txt"_s, "cat Cat CAT\ncat\n")}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"cat"_s);
        QCOMPARE(result(controller), u"1 of 4"_s);
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(result(controller), u"4 of 4"_s);

        const QQuickItem *button = named(controller, u"searchMatchCase"_s);
        QVERIFY(button);
        QVERIFY(!button->property("checked").toBool());
        click(window, button);
        QVERIFY(button->property("checked").toBool());
        QCOMPARE(result(controller), u"2 of 2"_s);
        QTest::keyClick(window, Qt::Key_C, Qt::AltModifier);
        QVERIFY(!button->property("checked").toBool());
        QCOMPARE(result(controller), u"4 of 4"_s);
        QCOMPARE(query(controller), u"cat"_s);
    }

    void theButtonsSearchAndClose()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture(u"text-script.py"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        click(window, named(controller, u"search"_s));
        type(window, u"nap"_s);
        click(window, named(controller, u"searchNext"_s));
        QCOMPARE(result(controller), u"2 of 10"_s);
        click(window, named(controller, u"searchPrevious"_s));
        QCOMPARE(result(controller), u"1 of 10"_s);
        type(window, u"s"_s);
        QCOMPARE(query(controller), u"naps"_s);
        click(window, named(controller, u"searchClose"_s));
        QCOMPARE(result(controller), u"closed"_s);
        click(window, named(controller, u"search"_s));
        QCOMPARE(query(controller), u"naps"_s);
        click(window, named(controller, u"search"_s));
        QCOMPARE(result(controller), u"closed"_s);
        QVERIFY(controller.window()->isVisible());
    }

    void theSelectionIsSearchedAndAClickMovesTheStart()
    {
        QTemporaryDir dir;
        Controller controller;
        QVERIFY(showActive(controller, {write(dir, u"words.txt"_s, "apple pear\npear apple\napple\n")}));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *edit = named(controller, u"textFlickable"_s)->findChild<QQuickItem *>(u"textEdit"_s);
        QVERIFY(edit);
        const auto pointAt = [edit](int position) {
            QRectF rect;
            QMetaObject::invokeMethod(edit, "positionToRectangle", Q_RETURN_ARG(QRectF, rect), Q_ARG(int, position));
            return edit->mapToScene(rect.center() + QPointF(2, 0)).toPoint();
        };
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, pointAt(17));
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QCOMPARE(query(controller), u"apple"_s);
        QCOMPARE(result(controller), u"2 of 3"_s);

        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 50);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pointAt(12));
        QCOMPARE(result(controller), u"3 found"_s);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(result(controller), u"2 of 3"_s);
    }

    void movingToAnotherFileKeepsSearching()
    {
        QTemporaryDir dir;
        const QStringList files = {
            write(dir, u"a.txt"_s, "a needle\n"),
            fixture(u"image-small.png"_s),
            write(dir, u"c.txt"_s, numberedLines(900) + "needle\nneedle\n"),
        };
        Controller controller;
        QVERIFY(showActive(controller, files));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"needle"_s);
        QCOMPARE(result(controller), u"1 of 1"_s);
        QTest::keyClick(window, Qt::Key_Left);
        for (int i = 0; i < 8; ++i) {
            QTest::keyClick(window, Qt::Key_Left);
        }
        QCOMPARE(controller.index(), 0);

        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(controller.index(), 1);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(result(controller), u"closed"_s);
        QVERIFY(!named(controller, u"search"_s));
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QCOMPARE(result(controller), u"closed"_s);

        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(controller.index(), 2);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(result(controller), u"1 of 2"_s);
        QCOMPARE(query(controller), u"needle"_s);
        const auto *highlights = qobject_cast<MatchHighlights *>(named(controller, u"matchHighlights"_s));
        QVERIFY(highlights);
        QTRY_COMPARE(highlights->boxes().size(), 2);
        QTest::keyClick(window, Qt::Key_End);
        type(window, u"s"_s);
        QCOMPARE(query(controller), u"needles"_s);
        QCOMPARE(result(controller), u"No matches"_s);
    }

    void aMatchInAChunkOutOfViewIsScrolledTo()
    {
        QTemporaryDir dir;
        Controller controller;
        QVERIFY(showActive(controller, {write(dir, u"long.txt"_s, numberedLines(3000))}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"line 2750"_s);
        QCOMPARE(result(controller), u"1 of 1"_s);
        const auto *highlights = qobject_cast<MatchHighlights *>(named(controller, u"matchHighlights"_s));
        QVERIFY(highlights);
        const auto inView = [highlights] {
            return highlights->boxes().size() == 1 && highlights->boxes().constFirst().top() >= 0
                && highlights->boxes().constFirst().bottom() <= highlights->height();
        };
        QTRY_VERIFY(inView());
        window->resize(window->width(), 320);
        QTRY_COMPARE(window->height(), 320);
        QTRY_VERIFY(inView());
        QCOMPARE(copied(window), u"line 2750"_s);
    }

    void aMatchFarToTheRightIsScrolledToWhenLinesDoNotWrap()
    {
        TextSettings::instance()->setWrapLines(false);
        QTemporaryDir dir;
        Controller controller;
        QVERIFY(showActive(controller, {write(dir, u"wide.txt"_s, "start " + QByteArray(2000, 'x') + " target\n")}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QQuickItem *flickable = named(controller, u"textFlickable"_s);
        QVERIFY(flickable);
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"target"_s);
        QVERIFY(flickable->property("contentX").toReal() > 1000);
        const auto *highlights = qobject_cast<MatchHighlights *>(named(controller, u"matchHighlights"_s));
        QVERIFY(highlights);
        QTRY_VERIFY(!highlights->boxes().isEmpty() && highlights->boxes().constFirst().right() <= flickable->width());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        type(window, u"start"_s);
        QCOMPARE(flickable->property("contentX").toReal(), 0.0);
    }

    void aMatchThatWrapsIsMarkedOnBothRows()
    {
        QTemporaryDir dir;
        Controller controller;
        QVERIFY(showActive(controller, {write(dir, u"wrapped.txt"_s, QByteArray(400, 'y') + "\n")}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, QString(150, u'y'));
        QCOMPARE(result(controller), u"1 of 2"_s);
        const auto *highlights = qobject_cast<MatchHighlights *>(named(controller, u"matchHighlights"_s));
        QVERIFY(highlights);
        QTRY_VERIFY(highlights->boxes().size() >= 4);
    }

    void arabicMatchesAreMarkedOnTheRight()
    {
        QTemporaryDir dir;
        Controller controller;
        QVERIFY(showActive(controller, {write(dir, u"arabic.txt"_s, u"قطة صغيرة\n"_s.toUtf8())}));
        QQuickWindow *window = controller.window()->quickWindow();
        QMetaObject::invokeMethod(window->contentItem()->childItems().constFirst(), "searchFor", Q_ARG(QString, u"قطة"_s), Q_ARG(bool, false));
        QCOMPARE(result(controller), u"1 of 1"_s);
        const auto *highlights = qobject_cast<MatchHighlights *>(named(controller, u"matchHighlights"_s));
        QVERIFY(highlights);
        QTRY_COMPARE(highlights->boxes().size(), 1);
        QVERIFY(highlights->boxes().constFirst().left() > highlights->width() / 2);
        QVERIFY(highlights->boxes().constFirst().width() > 5);
    }

    void aTruncatedFileSaysWhatWasSearched()
    {
        QTemporaryDir dir;
        Controller controller;
        QVERIFY(showActive(controller, {write(dir, u"big.log"_s, numberedLines(80000))}));
        QQuickWindow *window = controller.window()->quickWindow();
        const auto notice = [&controller](const QString &text) {
            return find(controller.window()->quickWindow()->contentItem(), [&text](QQuickItem *item) {
                return item->property("text").toString() == text;
            });
        };
        QVERIFY(notice(u"Only the first part of this file is shown"_s));
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"line 4000"_s);
        QVERIFY(notice(u"Only the first part of this file is shown and searched"_s));
        saveOutput(controller, u"search-truncated.png"_s);
    }

    void pdfSearchFindsPhrasesAcrossLinesAndPages()
    {
        QTemporaryDir dir;
        const QString path = writePdf(dir, u"pages.pdf"_s, {{u"the quick brown"_s, u"fox and a Cat"_s}, {u"nothing here"_s}, {u"a cat, a brown  fox"_s}});
        PdfSearch search;
        search.setQuery(u"cat"_s);
        search.setSource(QUrl::fromLocalFile(path));
        QVERIFY(search.isRunning());
        QTRY_VERIFY(!search.isRunning());
        QCOMPARE(search.count(), 2);
        QCOMPARE(search.current(), 0);
        QCOMPARE(search.currentPiece(), 0);
        search.next();
        QCOMPARE(search.currentPiece(), 2);

        search.setMatchCase(true);
        QCOMPARE(search.count(), 1);
        QCOMPARE(search.currentPiece(), 2);
        search.setQuery(u"brown fox"_s);
        QCOMPARE(search.count(), 2);
        search.setQuery(u"(cat"_s);
        QCOMPARE(search.count(), 0);
        search.setQuery(u"cat,"_s);
        QCOMPARE(search.count(), 1);
        search.setSource({});
        QCOMPARE(search.count(), 0);
        QVERIFY(!search.isRunning());
    }

    void pdfSearchFindsWordsWhoseLettersAreOnTheirOwnLines()
    {
        QTemporaryDir dir;
        const QString path = writePdf(dir, u"narrow.pdf"_s, {QStringList(50, u"the quick brown fox jumps over the lazy dog and keeps running"_s)});
        PdfSearch search;
        search.setSource(QUrl::fromLocalFile(path));
        search.setQuery(u"lazy dog"_s);
        QTRY_VERIFY(!search.isRunning());
        QCOMPARE(search.count(), 50);
        search.setQuery(u"Lazy"_s);
        search.setMatchCase(true);
        QCOMPARE(search.count(), 0);
    }

    void searchingALongPdfStartsWhileItIsStillRead()
    {
        QTemporaryDir dir;
        const QString path = writePdf(
            dir,
            u"long.pdf"_s,
            QList<QStringList>(150, QStringList(50, u"the quick brown fox jumps over the lazy dog and keeps running through the field all day long"_s)));
        qint64 longest = 0;
        QElapsedTimer timer;
        QTimer ticker;
        connect(&ticker, &QTimer::timeout, this, [&longest, &timer] {
            longest = std::max(longest, timer.restart());
        });
        PdfSearch search;
        search.setSource(QUrl::fromLocalFile(path));
        timer.start();
        ticker.start(0);
        search.setQuery(u"dog"_s);
        QTRY_VERIFY(search.current() == 0);
        QVERIFY(search.isRunning());
        QTRY_VERIFY_WITH_TIMEOUT(!search.isRunning(), 20000);
        QCOMPARE(search.count(), 7500);
        QCOMPARE(search.current(), 0);
        QVERIFY2(longest < 300, qPrintable(QString::number(longest)));
        qInfo() << "longest pause" << longest << "ms";

        auto abandoned = std::make_unique<PdfSearch>();
        abandoned->setSource(QUrl::fromLocalFile(path));
        abandoned->setQuery(u"dog"_s);
        abandoned.reset();
    }

    void ctrlFSearchesAPdfAndScrollsToTheMatch()
    {
        QTemporaryDir dir;
        QList<QStringList> pages(6, {u"A page about dogs"_s});
        pages[0] = {u"On the care of cats"_s, u"A cat will choose the warmest place in the room."_s, u"The cat waits."_s};
        pages[4] = QStringList(40, u"filler"_s) << u"The last cat"_s;
        Controller controller;
        QVERIFY(showActive(controller, {writePdf(dir, u"cats.pdf"_s, pages)}));
        QQuickWindow *window = controller.window()->quickWindow();
        const QSize size = window->size();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"cat"_s);
        QTRY_COMPARE(result(controller), u"1 of 4"_s);
        QTRY_COMPARE(matchBoxes(controller, 0).size(), 2);
        QCOMPARE(copied(window), u"cat"_s);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(result(controller), u"2 of 4"_s);
        QTRY_COMPARE(matchBoxes(controller, 0).size(), 2);
        saveOutput(controller, u"search-pdf.png"_s);

        QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        QCOMPARE(result(controller), u"4 of 4"_s);
        const QQuickItem *page = pdfPage(controller, 4);
        QVERIFY(page);
        const auto highlights = page->property("highlights").value<QList<QRectF>>();
        QCOMPARE(highlights.size(), 1);
        const qreal zoom = page->property("zoom").toReal();
        const QRectF box = page->property("paper").value<QQuickItem *>()->mapRectToScene(
            QRectF(highlights.constFirst().topLeft() * zoom, highlights.constFirst().size() * zoom));
        QVERIFY(box.top() >= 0);
        QVERIFY(box.bottom() < named(controller, u"searchBar"_s)->mapToScene(QPointF(0, 0)).y());
        QCOMPARE(window->size(), size);
        QTRY_COMPARE(status(controller), u"ready"_s);

        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(result(controller), u"closed"_s);
        QCOMPARE(copied(window), u"cat"_s);
    }

    void movingToAPdfScrollsToItsFirstMatch()
    {
        QTemporaryDir dir;
        QList<QStringList> pages(12, {u"A page about dogs"_s});
        pages[9] = {u"needle"_s};
        Controller controller;
        QVERIFY(showActive(controller, {write(dir, u"a.txt"_s, "needle\n"), writePdf(dir, u"b.pdf"_s, pages), fixture(u"pdf-password.pdf"_s)}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"needle"_s);
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(result(controller), u"1 of 1"_s);
        QTRY_VERIFY(pdfPage(controller, 9));
        QTRY_COMPARE(status(controller), u"ready"_s);
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(status(controller), u"error"_s);
        QCOMPARE(result(controller), u"closed"_s);
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(!controller.window()->isVisible());
    }

    void anUnlockedPdfCanBeSearchedAndCopied()
    {
        Controller controller;
        controller.show({fixture(u"pdf-password.pdf"_s)});
        QTRY_COMPARE(status(controller), u"error"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        type(window, u"keek"_s);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(status(controller), u"ready"_s);

        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"every page"_s);
        QTRY_VERIFY(result(controller).startsWith(u"1 of "_s));
        QTRY_VERIFY(!matchBoxes(controller, 0).isEmpty());
        QCOMPARE(copied(window), u"every page"_s);
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QVERIFY(copied(window).contains("Keek renders every page of this PDF"_L1));
    }
};

QTEST_MAIN(SearchTest)
#include "tst_search.moc"
