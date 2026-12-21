#include "controller.h"
#include "defaultsettings.h"
#include "fixtures.h"
#include "imagecompare.h"
#include "markdowndecoration.h"
#include "markdowndocument.h"
#include "markdownhtml.h"
#include "matchhighlights.h"
#include "popupwindow.h"
#include "testenvironment.h"

#include <QAbstractTextDocumentLayout>
#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <functional>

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

QPoint pointAt(QQuickItem *edit, int position)
{
    QRectF rectangle;
    QMetaObject::invokeMethod(edit, "positionToRectangle", Q_RETURN_ARG(QRectF, rectangle), Q_ARG(int, position));
    return edit->mapToScene(QPointF(rectangle.x() + 1, rectangle.center().y())).toPoint();
}

void dragBetween(QQuickWindow *window, QPoint from, QPoint to)
{
    QTest::mousePress(window, Qt::LeftButton, {}, from);
    for (int i = 1; i <= 5; ++i) {
        QTest::mouseMove(window, from + (to - from) * i / 5);
    }
    QTest::mouseRelease(window, Qt::LeftButton, {}, to);
}

QString copied(QQuickWindow *window)
{
    QGuiApplication::clipboard()->clear();
    QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
    return QGuiApplication::clipboard()->text();
}

QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &content)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return {};
    }
    file.write(content);
    return path;
}

void click(QQuickWindow *window, const QQuickItem *item)
{
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
}
}

class MarkdownTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
        restoreDefaultSettings();
    }

    void cleanup()
    {
        restoreDefaultSettings();
    }

    void stripsFrontMatter()
    {
        const QString withYaml = u"---\ntitle: Notes\ntags: [a, b]\n---\n# Heading\n"_s;
        QCOMPARE(withoutFrontMatter(withYaml), u"# Heading\n"_s);

        const QString withDots = u"---\ntitle: Notes\n...\nBody\n"_s;
        QCOMPARE(withoutFrontMatter(withDots), u"Body\n"_s);

        const QString withRule = u"---\n\nJust a rule\n"_s;
        QCOMPARE(withoutFrontMatter(withRule), withRule);
    }

    void cleansHtmlAndBlocksRemoteImages()
    {
        const QUrl base = QUrl::fromLocalFile(fixture("markdown-readme.md"));
        const QString markdown =
            u"<!-- secret -->\n"
            u"<style>p { color: red; }</style>\n"
            u"<script>alert(1)</script>\n"
            u"![Remote badge](https://example.org/badge.svg)\n"
            u"![Local](image-small.png)\n\n"
            u"- [x] Done\n"
            u"- [ ] Todo\n\n"
            u"```cpp\nint x = 1;\n```\n"_s;
        const QString html = markdownToHtml(markdown, base);

        QVERIFY(!html.contains("secret"_L1));
        QVERIFY(!html.contains("<style"_L1));
        QVERIFY(!html.contains("<script"_L1));
        QVERIFY(!html.contains("example.org"_L1));
        QVERIFY(html.contains("Remote badge"_L1));
        QVERIFY(html.contains("<img src=\""_L1));
        QVERIFY(html.contains("image-small.png"_L1));
        QVERIFY(html.contains("<li class=\"checked\">"_L1));
        QVERIFY(html.contains("<li class=\"unchecked\">"_L1));
        QVERIFY(html.contains("<pre class=\"language-1:cpp\">"_L1));
    }

    void rendersDecorationsAndNeverTouchesNetwork()
    {
        const int server = ::socket(AF_INET, SOCK_STREAM, 0);
        QVERIFY(server >= 0);
        QVERIFY(::fcntl(server, F_SETFL, O_NONBLOCK) == 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        QVERIFY(::bind(server, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0);
        QVERIFY(::listen(server, 4) == 0);
        socklen_t length = sizeof(address);
        QVERIFY(::getsockname(server, reinterpret_cast<sockaddr *>(&address), &length) == 0);
        const quint16 port = ntohs(address.sin_port);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file =
            writeFile(dir,
                      u"remote.md"_s,
                      QString(u"# Title\n\n![Remote](http://127.0.0.1:%1/pic.png)\n\n> Quote\n\n```cpp\nint n = 1;\n```\n"_s).arg(port).toUtf8());
        QVERIFY(!file.isEmpty());

        Controller controller;
        QVERIFY(showActive(controller, {file}));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"markdown"_s);

        QTest::qWait(100);
        const int accepted = ::accept(server, nullptr, nullptr);
        ::close(server);
        if (accepted >= 0) {
            ::close(accepted);
        }
        QCOMPARE(accepted, -1);

        auto *decoration = qobject_cast<MarkdownDecoration *>(named(controller, u"markdownDecoration"_s));
        QVERIFY(decoration != nullptr);
        QVERIFY(!decoration->codeBoxes().isEmpty());
        QVERIFY(!decoration->quoteBars().isEmpty());
    }

    void oversizedFileOpensAsSource()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray line = "A short line of markdown text.\n";
        QByteArray content = "# Big file\n\n";
        while (content.size() <= MarkdownDocument::maxBytes) {
            content += line;
        }
        const QString file = writeFile(dir, u"huge.md"_s, content);
        QVERIFY(!file.isEmpty());

        Controller controller;
        QVERIFY(showActive(controller, {file}));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
    }

    void selectsCopiesAndSearchesFormattedMarkdown()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture("markdown-readme.md")}));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"markdown"_s);

        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *edit = named(controller, u"markdownText"_s);
        QVERIFY(edit != nullptr);

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        const QString all = copied(window);
        QVERIFY(all.contains("The Cat Handbook"_L1));
        QVERIFY(all.contains("Tuna"_L1));
        QVERIFY(!all.contains(QChar::ObjectReplacementCharacter));
        QVERIFY(!all.contains(QChar(0x2060)));

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pointAt(edit, 2));
        QQuickItem *copyButton = named(controller, u"copy"_s);
        QVERIFY(copyButton != nullptr);
        QGuiApplication::clipboard()->clear();
        click(window, copyButton);
        QVERIFY(QGuiApplication::clipboard()->text().contains("## Daily routine"_L1));

        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        for (const QChar character : u"Tuna"_s) {
            QTest::keyClick(window, character.toLatin1());
        }
        QVERIFY(QTest::qWaitFor([&controller] {
            return controller.state()["search"_L1].toObject()["count"_L1].toInt() == 1;
        }));
        QCOMPARE(copied(window), u"Tuna"_s);

        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(controller.state()["search"_L1].isNull());

        const QPoint start = pointAt(edit, 10);
        const QPoint end = pointAt(edit, 20);
        dragBetween(window, start, end);
        QVERIFY(!copied(window).isEmpty());
    }

    void zoomsFormattedMarkdown()
    {
        Controller controller;
        QVERIFY(showActive(controller, {fixture("markdown-readme.md")}));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *edit = named(controller, u"markdownText"_s);
        QVERIFY(edit != nullptr);
        const qreal beforeHeight = edit->property("contentHeight").toReal();
        const int beforeZoom = controller.state()["zoom"_L1].toInt();
        QCOMPARE(beforeZoom, 100);

        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        QVERIFY(QTest::qWaitFor([&controller] {
            return controller.state()["zoom"_L1].toInt() > 100;
        }));
        QVERIFY(edit->property("contentHeight").toReal() > beforeHeight);
    }

    void switchesBetweenFormattedAndSource()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString first = writeFile(dir, u"a.md"_s, "# First\n\nBody.\n");
        const QString second = writeFile(dir, u"b.md"_s, "# Second\n\nMore.\n");
        const QString plain = writeFile(dir, u"c.txt"_s, "plain text\n");
        QVERIFY(!first.isEmpty() && !second.isEmpty() && !plain.isEmpty());

        Controller controller;
        QVERIFY(showActive(controller, {first, second, plain}));
        QQuickWindow *window = controller.window()->quickWindow();
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"markdown"_s);
        QCOMPARE(controller.state()["source"_L1].toBool(), false);
        const QSize formattedSize(controller.state()["width"_L1].toInt(), controller.state()["height"_L1].toInt());
        QQuickItem *sourceButton = named(controller, u"source"_s);
        QVERIFY(sourceButton != nullptr);
        QVERIFY(!sourceButton->property("checked").toBool());

        QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
        QVERIFY(QTest::qWaitFor([&controller] {
            return status(controller) == u"ready"_s && controller.state()["renderer"_L1].toString() == u"text"_s;
        }));
        QCOMPARE(controller.state()["source"_L1].toBool(), true);
        QCOMPARE(QSize(controller.state()["width"_L1].toInt(), controller.state()["height"_L1].toInt()), formattedSize);
        QVERIFY(sourceButton->property("checked").toBool());

        QVERIFY(controller.next());
        QVERIFY(QTest::qWaitFor([&controller, &second] {
            return status(controller) == u"ready"_s && controller.currentFile() == second;
        }));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
        QCOMPARE(controller.state()["source"_L1].toBool(), true);
        const QSize secondSourceSize(controller.state()["width"_L1].toInt(), controller.state()["height"_L1].toInt());
        QVERIFY(secondSourceSize.width() < formattedSize.width());

        QVERIFY(controller.next());
        QVERIFY(QTest::qWaitFor([&controller, &plain] {
            return status(controller) == u"ready"_s && controller.currentFile() == plain;
        }));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
        QVERIFY(controller.state()["source"_L1].isNull());
        QVERIFY(named(controller, u"source"_s) == nullptr);

        QVERIFY(controller.previous());
        QVERIFY(QTest::qWaitFor([&controller, &second] {
            return status(controller) == u"ready"_s && controller.currentFile() == second;
        }));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
        QCOMPARE(controller.state()["source"_L1].toBool(), true);

        click(window, named(controller, u"source"_s));
        QVERIFY(QTest::qWaitFor([&controller] {
            return status(controller) == u"ready"_s && controller.state()["renderer"_L1].toString() == u"markdown"_s;
        }));
        QCOMPARE(controller.state()["source"_L1].toBool(), false);

        QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
        QVERIFY(QTest::qWaitFor([&controller] {
            return status(controller) == u"ready"_s && controller.state()["source"_L1].toBool();
        }));
        controller.hide();
        QVERIFY(showActive(controller, {first}));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"markdown"_s);
        QCOMPARE(controller.state()["source"_L1].toBool(), false);
    }

    void followsLinksInFormattedMarkdown()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray targetContent = "# Guide\n\n";
        for (int i = 0; i < 60; ++i) {
            targetContent += "Paragraph line " + QByteArray::number(i) + ".\n\n";
        }
        targetContent += "## Deep section\n\nReached the deep section.\n";
        const QString guide = writeFile(dir, u"guide.md"_s, targetContent);
        const QString ignored = writeFile(dir, u"notes.txt"_s, "plain text\n");
        QByteArray indexContent =
            "# Index\n\n"
            "Open [the web](https://example.org/cats), jump to [Bottom](#bottom), "
            "read [the guide](guide.md#deep-section), or skip [notes](notes.txt).\n\n";
        for (int i = 0; i < 60; ++i) {
            indexContent += "Filler line " + QByteArray::number(i) + ".\n\n";
        }
        indexContent += "## Bottom\n\nAt the bottom.\n";
        const QString index = writeFile(dir, u"index.md"_s, indexContent);
        QVERIFY(!guide.isEmpty() && !ignored.isEmpty() && !index.isEmpty());

        Controller controller;
        QList<QUrl> opened;
        controller.setUrlOpener([&opened](const QUrl &url, const QString &) {
            opened.append(url);
        });
        QVERIFY(showActive(controller, {index}));
        QQuickWindow *window = controller.window()->quickWindow();

        const auto pointInWord = [&controller](const QString &word) -> QPoint {
            QQuickItem *edit = named(controller, u"markdownText"_s);
            const auto *doc = edit->property("textDocument").value<QQuickTextDocument *>()->textDocument();
            const int pos = doc->toPlainText().indexOf(word);
            return pos >= 0 ? pointAt(edit, pos + 2) : QPoint();
        };

        QQuickItem *selection = named(controller, u"markdownSelection"_s);
        QVERIFY(selection != nullptr);

        const QPoint webPoint = pointInWord(u"the web"_s);
        QTest::mouseMove(window, webPoint);
        QVERIFY(QTest::qWaitFor([selection] {
            return selection->property("pointing").toBool();
        }));
        const QPoint notesPoint = pointInWord(u"notes"_s);
        QTest::mouseMove(window, notesPoint);
        QVERIFY(QTest::qWaitFor([selection] {
            return !selection->property("pointing").toBool();
        }));

        dragBetween(window, webPoint, QPoint(webPoint.x() + 24, webPoint.y()));
        QVERIFY(opened.isEmpty());

        controller.setPinned(true);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, webPoint);
        QVERIFY(QTest::qWaitFor([&opened] {
            return opened.size() == 1;
        }));
        QCOMPARE(opened.constFirst(), QUrl(u"https://example.org/cats"_s));
        QCOMPARE(controller.state()["visible"_L1].toBool(), true);

        QQuickItem *flickable = named(controller, u"markdownFlickable"_s);
        QVERIFY(flickable != nullptr);
        QCOMPARE(flickable->property("contentY").toReal(), 0.0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pointInWord(u"Bottom"_s));
        QVERIFY(QTest::qWaitFor([flickable] {
            return flickable->property("contentY").toReal() > 100.0;
        }));

        flickable->setProperty("contentY", 0.0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pointInWord(u"the guide"_s));
        QVERIFY(QTest::qWaitFor([&controller, &guide] {
            return status(controller) == u"ready"_s && controller.currentFile() == guide;
        }));
        QQuickItem *guideFlickable = named(controller, u"markdownFlickable"_s);
        QVERIFY(guideFlickable != nullptr);
        QVERIFY(QTest::qWaitFor([guideFlickable] {
            return guideFlickable->property("contentY").toReal() > 100.0;
        }));
        QVERIFY(controller.canGoBack());

        QTest::keyClick(window, Qt::Key_Left, Qt::AltModifier);
        QVERIFY(QTest::qWaitFor([&controller, &index] {
            return status(controller) == u"ready"_s && controller.currentFile() == index;
        }));
        QVERIFY(controller.canGoForward());

        QTest::keyClick(window, Qt::Key_Right, Qt::AltModifier);
        QVERIFY(QTest::qWaitFor([&controller, &guide] {
            return status(controller) == u"ready"_s && controller.currentFile() == guide;
        }));

        QTest::keyClick(window, Qt::Key_Left, Qt::AltModifier);
        QVERIFY(QTest::qWaitFor([&controller, &index] {
            return status(controller) == u"ready"_s && controller.currentFile() == index;
        }));
        controller.setPinned(false);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pointInWord(u"the web"_s));
        QVERIFY(QTest::qWaitFor([&opened, &controller] {
            return opened.size() == 2 && !controller.state()["visible"_L1].toBool();
        }));
    }

    void respectsMarkdownViewSetting()
    {
        TextSettings *settings = TextSettings::instance();
        settings->setMarkdownView(TextSettings::MarkdownView::Source);

        Controller controller;
        QVERIFY(showActive(controller, {fixture("text-notes.md")}));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
        QCOMPARE(controller.state()["source"_L1].toBool(), true);

        QQuickWindow *window = controller.window()->quickWindow();
        QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
        QVERIFY(QTest::qWaitFor([&controller] {
            return status(controller) == u"ready"_s && controller.state()["renderer"_L1].toString() == u"markdown"_s;
        }));
        QCOMPARE(controller.state()["source"_L1].toBool(), false);

        controller.hide();
        QVERIFY(showActive(controller, {fixture("text-notes.md")}));
        QCOMPARE(controller.state()["renderer"_L1].toString(), u"text"_s);
        QCOMPARE(controller.state()["source"_L1].toBool(), true);

        settings->setMarkdownView(TextSettings::MarkdownView::Formatted);
        QVERIFY(QTest::qWaitFor([&controller] {
            return status(controller) == u"ready"_s && controller.state()["renderer"_L1].toString() == u"markdown"_s;
        }));
        QCOMPARE(controller.state()["source"_L1].toBool(), false);
    }

    void centredWideImagesDoNotLeaveEmptySpace()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage wide(1200, 800, QImage::Format_RGB32);
        wide.fill(Qt::darkBlue);
        QVERIFY(wide.save(dir.filePath(u"wide.png"_s)));
        const QString file = writeFile(dir,
                                       u"images.md"_s,
                                       "<p align=\"center\"><img src=\"wide.png\"></p>\n"
                                       "<p align=\"center\"><img src=\"wide.png\"></p>\n");
        QVERIFY(!file.isEmpty());

        Controller controller;
        QVERIFY(showActive(controller, {file}));
        QQuickItem *edit = named(controller, u"markdownText"_s);
        QVERIFY(edit != nullptr);
        const auto *doc = edit->property("textDocument").value<QQuickTextDocument *>()->textDocument();
        int imageBlocks = 0;
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            if (!block.text().contains(QChar::ObjectReplacementCharacter)) {
                continue;
            }
            ++imageBlocks;
            QVERIFY(block.layout() != nullptr);
            QCOMPARE(block.layout()->lineCount(), 1);
            const QRectF rect = doc->documentLayout()->blockBoundingRect(block);
            QVERIFY(rect.height() > 200 && rect.height() < 500);
        }
        QCOMPARE(imageBlocks, 2);
    }

    void scrollingPastTablesDoesNotLoseText()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray content = "# Top heading\n\n";
        for (int i = 0; i < 12; ++i) {
            content += "Paragraph before table number " + QByteArray::number(i) + ".\n\n";
        }
        content += "```text\nDolphin -> keek -> keekd -> popup\n```\n\n| Task | Command |\n|---|---|\n";
        for (int i = 0; i < 18; ++i) {
            content += "| Task " + QByteArray::number(i) + " | `cmd " + QByteArray::number(i) + "` |\n";
        }
        content += "\n";
        for (int i = 0; i < 20; ++i) {
            content += "Paragraph after table number " + QByteArray::number(i) + ".\n\n";
        }
        const QString file = writeFile(dir, u"tables.md"_s, content);
        QVERIFY(!file.isEmpty());

        Controller controller;
        QVERIFY(showActive(controller, {file}));
        QQuickWindow *window = controller.window()->quickWindow();
        QQuickItem *flickable = named(controller, u"markdownFlickable"_s);
        QVERIFY(flickable != nullptr);
        const qreal maxY = flickable->property("contentHeight").toReal() - flickable->height();
        QVERIFY(maxY > 400);

        const QImage before = window->grabWindow();
        for (int step = 1; step <= 20; ++step) {
            flickable->setProperty("contentY", maxY * step / 20.0);
            window->grabWindow();
        }
        for (int step = 19; step >= 0; --step) {
            flickable->setProperty("contentY", maxY * step / 20.0);
            window->grabWindow();
        }
        const QImage after = window->grabWindow();
        QVERIFY(looksTheSame(before, after));
    }
};

QTEST_MAIN(MarkdownTest)
#include "tst_markdown.moc"
