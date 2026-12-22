#include "controller.h"
#include "defaultsettings.h"
#include "fixtures.h"
#include "popupwindow.h"
#include "testenvironment.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <functional>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
QString status(const Controller &controller)
{
    return controller.state()["status"_L1].toString();
}

QString renderer(const Controller &controller)
{
    return controller.state()["renderer"_L1].toString();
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

QQuickItem *cell(const Controller &controller, int record, int column)
{
    return find(controller.window()->quickWindow()->contentItem(), [record, column](QQuickItem *item) {
        return item->property("content").isValid() && item->property("matched").isValid() && item->property("record").toInt() == record
            && item->property("column").toInt() == column;
    });
}

QString textIn(const Controller &controller, int record, int column)
{
    const QQuickItem *item = cell(controller, record, column);
    return item ? item->property("content").toString() : u"not drawn"_s;
}

QPoint middle(const QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
}

QString copied(QQuickWindow *window)
{
    QGuiApplication::clipboard()->clear();
    QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
    return QGuiApplication::clipboard()->text();
}

void type(QQuickWindow *window, const QString &text)
{
    for (const QChar character : text) {
        QTest::keyClick(window, character.toLatin1());
    }
}

QString result(const Controller &controller)
{
    const QQuickItem *item = named(controller, u"searchResult"_s);
    return item ? item->property("text").toString() : u"closed"_s;
}

QHash<std::pair<int, int>, QRectF> drawnCells(const Controller &controller)
{
    QHash<std::pair<int, int>, QRectF> cells;
    find(controller.window()->quickWindow()->contentItem(), [&cells](QQuickItem *item) {
        if (item->property("content").isValid() && item->property("matched").isValid()) {
            cells.insert({item->property("record").toInt(), item->property("column").toInt()}, item->mapRectToScene(item->boundingRect()));
        }
        return false;
    });
    return cells;
}

bool columnsLineUp(const Controller &controller, int record)
{
    const QHash<std::pair<int, int>, QRectF> cells = drawnCells(controller);
    int seen = 0;
    for (auto header = cells.begin(); header != cells.end(); ++header) {
        const auto body = cells.constFind({record, header.key().second});
        if (header.key().first != 0 || body == cells.constEnd()) {
            continue;
        }
        ++seen;
        if (std::abs(header->x() - body->x()) > 0.5 || header->width() != body->width()) {
            return false;
        }
    }
    return seen > 3;
}

bool rowsFillTheTable(const Controller &controller, int column)
{
    const QQuickItem *table = named(controller, u"tableFlickable"_s);
    const qreal bottom = table->mapRectToScene(table->boundingRect()).bottom();
    const QHash<std::pair<int, int>, QRectF> cells = drawnCells(controller);
    for (int record = 1;; ++record) {
        const auto cell = cells.constFind({record, column});
        if (cell == cells.constEnd()) {
            return false;
        }
        if (cell->bottom() >= bottom) {
            return true;
        }
    }
}
}

class TableTest : public QObject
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

    void cellsAreSelectedAndCopied()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture("table-orders.csv")}));
        QCOMPARE(renderer(controller), u"table"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        QTRY_COMPARE(textIn(controller, 0, 2), u"Customer"_s);
        QTRY_COMPARE(textIn(controller, 3, 6), u"Leave at the door, then call"_s);

        QTest::mouseClick(window, Qt::LeftButton, {}, middle(cell(controller, 3, 6)));
        QVERIFY(cell(controller, 3, 6)->property("selected").toBool());
        QVERIFY(!cell(controller, 3, 5)->property("selected").toBool());
        QCOMPARE(copied(window), u"Leave at the door,\nthen call"_s);

        QTest::mousePress(window, Qt::LeftButton, {}, middle(cell(controller, 4, 1)));
        QTest::mouseMove(window, middle(cell(controller, 3, 0)));
        QTest::mouseMove(window, middle(cell(controller, 3, 0)) + QPoint(1, 0));
        QTest::mouseRelease(window, Qt::LeftButton, {}, middle(cell(controller, 3, 0)) + QPoint(1, 0));
        QCOMPARE(copied(window), u"1003\t2026-04-10\n1004\t2026-05-13"_s);

        QTest::mouseClick(window, Qt::LeftButton, Qt::ShiftModifier, middle(cell(controller, 5, 0)));
        QCOMPARE(copied(window), u"1004\t2026-05-13\n1005\t2026-06-16"_s);

        QTest::mouseClick(window, Qt::LeftButton, {}, middle(cell(controller, 0, 3)));
        QCOMPARE(copied(window), u"Item"_s);

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        const QString all = copied(window);
        QVERIFY(all.startsWith("Order\tDate\tCustomer"_L1));
        QVERIFY(all.contains("\n1040\t"_L1));

        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!controller.window()->isVisible());
    }

    void theCopyButtonCopiesTheFileAsItIs()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture("table-orders.csv")}));
        const QQuickItem *button = named(controller, u"copy"_s);
        QVERIFY(button);
        QGuiApplication::clipboard()->clear();
        QTest::mouseClick(controller.window()->quickWindow(), Qt::LeftButton, {}, middle(button));
        QFile file(fixture("table-orders.csv"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(QGuiApplication::clipboard()->text(), QString::fromUtf8(file.readAll()));
    }

    void searchingGoesFromCellToCell()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture("table-stations.tsv")}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        type(window, u"hour 4"_s);
        QTRY_COMPARE(result(controller), u"1 of 9"_s);
        QTRY_VERIFY(cell(controller, 0, 5) && cell(controller, 0, 5)->property("selected").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(result(controller), u"2 of 9"_s);
        QTRY_COMPARE(textIn(controller, 0, 41), u"Hour 40"_s);
        QVERIFY(cell(controller, 0, 41)->property("selected").toBool());
        QVERIFY(cell(controller, 0, 42)->property("matched").toBool());
        QTRY_VERIFY(columnsLineUp(controller, 1));

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        type(window, u"station 1111"_s);
        QTRY_COMPARE(result(controller), u"1 of 1"_s);
        QTRY_COMPARE(textIn(controller, 1111, 0), u"Station 1111"_s);
        const QQuickItem *found = cell(controller, 1111, 0);
        const QRectF table = named(controller, u"tableFlickable"_s)->mapRectToScene(named(controller, u"tableFlickable"_s)->boundingRect());
        QVERIFY(table.contains(found->mapRectToScene(found->boundingRect())));
        QCOMPARE(copied(window), u"Station 1111"_s);
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(result(controller), u"closed"_s);
        QCOMPARE(copied(window), u"Station 1111"_s);
    }

    void headersFollowTheColumnsWhileScrolling()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture("table-stations.tsv")}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTRY_VERIFY(columnsLineUp(controller, 1));
        const QQuickItem *table = named(controller, u"tableFlickable"_s);
        QVERIFY(table);

        for (int i = 0; i < 20; ++i) {
            QTest::keyClick(window, Qt::Key_Right, Qt::ControlModifier);
        }
        QTRY_VERIFY(columnsLineUp(controller, 1));
        QCOMPARE(table->property("contentX").toReal(), 800.0);

        QTest::keyClick(window, Qt::Key_End);
        QTRY_COMPARE(textIn(controller, 1200, 20).size(), 4);
        const qreal bottom = table->property("contentHeight").toReal() - table->height();
        QTRY_COMPARE(table->property("contentY").toReal(), bottom);
        QTRY_VERIFY(columnsLineUp(controller, 1200));

        const QQuickItem *bar = named(controller, u"horizontalScrollMarker"_s);
        QVERIFY(bar);
        const QPoint right = bar->mapToScene(QPointF(bar->width() - 1, bar->height() - 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, right);
        QTRY_COMPARE(textIn(controller, 0, 48), u"Hour 47"_s);
        QTRY_VERIFY(columnsLineUp(controller, 1200));
        const QQuickItem *last = cell(controller, 0, 48);
        QTRY_VERIFY(std::abs(last->mapToScene(QPointF(last->width(), 0)).x() - window->width()) < 1.5);

        QTest::mouseClick(window, Qt::LeftButton, {}, bar->mapToScene(QPointF(1, bar->height() - 2)).toPoint());
        QTest::keyClick(window, Qt::Key_Home);
        QTRY_COMPARE(textIn(controller, 0, 0), u"Station"_s);
        QTRY_COMPARE(cell(controller, 0, 0)->mapToScene(QPointF()).x(), 0.0);
        QTRY_VERIFY(columnsLineUp(controller, 1));
    }

    void zoomingKeepsTheCellUnderThePointer()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture("table-stations.tsv")}));
        QQuickWindow *window = controller.window()->quickWindow();
        QTRY_VERIFY(cell(controller, 12, 8));
        const QSize size = window->size();
        const QPoint point = middle(cell(controller, 12, 8));
        for (int i = 0; i < 6; ++i) {
            QWheelEvent wheel(point, window->mapToGlobal(point), {}, QPoint(0, 120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &wheel);
        }
        QVERIFY(controller.state()["zoom"_L1].toInt() > 150);
        QTRY_VERIFY(cell(controller, 12, 8) && cell(controller, 12, 8)->mapRectToScene(cell(controller, 12, 8)->boundingRect()).contains(point));
        QTRY_VERIFY(columnsLineUp(controller, 12));
        QCOMPARE(window->size(), size);
        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(controller.state()["zoom"_L1].toInt(), 100);
        QTRY_VERIFY(columnsLineUp(controller, 12));

        QTest::keyClick(window, Qt::Key_Home);
        const QQuickItem *table = named(controller, u"tableFlickable"_s);
        QTRY_COMPARE(table->property("contentY").toReal(), 0.0);
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        QCOMPARE(table->property("contentY").toReal(), 0.0);
        for (int i = 0; i < 12; ++i) {
            QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier);
        }
        QCOMPARE(controller.state()["zoom"_L1].toInt(), 50);
        QTRY_VERIFY(columnsLineUp(controller, 12));
        QTRY_VERIFY(rowsFillTheTable(controller, 8));
    }

    void sourceSwitchesBetweenTableAndText()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture("table-orders.csv"), fixture("text-notes.md"), fixture("table-prices.csv")}));
        QQuickWindow *window = controller.window()->quickWindow();
        QCOMPARE(controller.state()["source"_L1].toBool(true), false);
        const QSize size = window->size();
        QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
        QTRY_VERIFY(status(controller) == u"ready"_s && renderer(controller) == u"text"_s);
        QCOMPARE(controller.state()["source"_L1].toBool(), true);
        QCOMPARE(window->size(), size);

        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(renderer(controller), u"markdown"_s);
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(status(controller), u"ready"_s);
        QCOMPARE(renderer(controller), u"text"_s);
        QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
        QTRY_VERIFY(status(controller) == u"ready"_s && renderer(controller) == u"table"_s);
        QTRY_COMPARE(textIn(controller, 0, 1), u"2,50"_s);
    }

    void aLargeTableSaysThatItIsCut()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"large.csv"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("name,value\n");
        file.write(QByteArray("row,12345\n").repeated(500000));
        file.close();
        Controller controller;
        QVERIFY(showActive(controller, {path}));
        const QQuickItem *notice = find(controller.window()->quickWindow()->contentItem(), [](QQuickItem *item) {
            return item->property("text").toString().startsWith("Only the first"_L1);
        });
        QVERIFY(notice);
        QTest::keyClick(controller.window()->quickWindow(), Qt::Key_End);
        QTRY_VERIFY(cell(controller, 249999, 0));
    }

    void anEmptyTableOpens()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"blank.csv"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("\n\n");
        file.close();
        Controller controller;
        QVERIFY(showActive(controller, {path}));
        QCOMPARE(renderer(controller), u"table"_s);
        QQuickWindow *window = controller.window()->quickWindow();
        QTest::mouseClick(window, Qt::LeftButton, {}, QPoint(100, 150));
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_End);
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QCOMPARE(result(controller), u"closed"_s);
    }
};

QTEST_MAIN(TableTest)
#include "tst_table.moc"
