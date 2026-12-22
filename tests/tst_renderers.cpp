#include "archiveinfo.h"
#include "defaultsettings.h"
#include "fixtures.h"
#include "folderinfo.h"
#include "generalsettings.h"
#include "imageinfo.h"
#include "mediasettings.h"
#include "pdftext.h"
#include "rendererregistry.h"
#include "settingsdraft.h"
#include "tablefile.h"
#include "tableparser.h"
#include "testenvironment.h"
#include "textfile.h"
#include "textlinks.h"
#include "textsettings.h"
#include "titlebarsettings.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QFile>
#include <QMetaProperty>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &data)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return {};
    }
    file.write(data);
    return path;
}

QVariant otherValue(const QMetaProperty &property, const QVariant &current)
{
    if (property.metaType() == QMetaType::fromType<QStringList>()) {
        QStringList names = current.toStringList();
        if (names.isEmpty()) {
            return QStringList{u"pin"_s};
        }
        std::ranges::reverse(names);
        return names;
    }
    const int value = current.toInt();
    if (property.isEnumType()) {
        const QMetaEnum values = property.enumerator();
        for (int i = 0; i < values.keyCount(); ++i) {
            if (values.value(i) != value) {
                return values.value(i);
            }
        }
    }
    if (property.metaType() == QMetaType::fromType<bool>()) {
        return !value;
    }
    return value + 1;
}
}

class RenderersTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        if (!isTestEnvironment()) {
            QSKIP(runThroughCtest);
        }
    }

    void selection_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("renderer");

        QTest::newRow("png") << fixture("image-landscape.png") << u"image"_s;
        QTest::newRow("jpeg") << fixture("image-portrait.jpg") << u"image"_s;
        QTest::newRow("webp") << fixture("image-wide.webp") << u"image"_s;
        QTest::newRow("dark jpeg") << fixture("image-dark.jpg") << u"image"_s;
        QTest::newRow("large webp") << fixture("image-large.webp") << u"image"_s;
        QTest::newRow("transparent png") << fixture("image-transparent.png") << u"image"_s;
        QTest::newRow("animated gif") << fixture("image-animated.gif") << u"image"_s;
        QTest::newRow("animated webp") << fixture("image-animated.webp") << u"image"_s;
        QTest::newRow("still gif") << fixture("image-still.gif") << u"image"_s;
        QTest::newRow("svg") << fixture("image-vector.svg") << u"image"_s;
        QTest::newRow("broken png") << fixture("image-broken.png") << u"image"_s;
        QTest::newRow("plain text") << fixture("text-plain.txt") << u"text"_s;
        QTest::newRow("c++") << fixture("text-code.cpp") << u"text"_s;
        QTest::newRow("python") << fixture("text-script.py") << u"text"_s;
        QTest::newRow("json") << fixture("text-data.json") << u"text"_s;
        QTest::newRow("csv") << fixture("table-orders.csv") << u"table"_s;
        QTest::newRow("tsv") << fixture("table-stations.tsv") << u"table"_s;
        QTest::newRow("markdown") << fixture("text-notes.md") << u"markdown"_s;
        QTest::newRow("ini, by content") << fixture("text-settings.ini") << u"text"_s;
        QTest::newRow("arabic") << fixture("text-arabic.txt") << u"text"_s;
        QTest::newRow("arabic first") << fixture("text-arabic-first.txt") << u"text"_s;
        QTest::newRow("webm") << fixture("video-clip.webm") << u"video"_s;
        QTest::newRow("broken mp4") << fixture("video-broken.mp4") << u"video"_s;
        QTest::newRow("flac") << fixture("audio-tone.flac") << u"audio"_s;
        QTest::newRow("binary") << fixture("binary.bin") << u"fallback"_s;
        QTest::newRow("empty") << fixture("empty") << u"fallback"_s;
        QTest::newRow("folder") << fixture("folder") << u"folder"_s;
        QTest::newRow("zip") << fixture("archive-files.zip") << u"archive"_s;
        QTest::newRow("tar.gz") << fixture("archive-project.tar.gz") << u"archive"_s;
        QTest::newRow("7z") << fixture("archive-password.7z") << u"archive"_s;
        QTest::newRow("broken zip") << fixture("archive-broken.zip") << u"archive"_s;
        QTest::newRow("tar.zst, by name") << u"/nonexistent/backup.tar.zst"_s << u"archive"_s;
        QTest::newRow("tar.xz, by name") << u"/nonexistent/backup.tar.xz"_s << u"archive"_s;
        QTest::newRow("comic book") << fixture("comic.cbz") << u"fallback"_s;
        QTest::newRow("epub, by name") << u"/nonexistent/book.epub"_s << u"fallback"_s;
        QTest::newRow("docx, by name") << u"/nonexistent/report.docx"_s << u"fallback"_s;
        QTest::newRow("jar, by name") << u"/nonexistent/app.jar"_s << u"fallback"_s;
        QTest::newRow("pdf") << fixture("pdf-document.pdf") << u"pdf"_s;
        QTest::newRow("broken pdf") << fixture("pdf-broken.pdf") << u"pdf"_s;
        QTest::newRow("password pdf") << fixture("pdf-password.pdf") << u"pdf"_s;
        QTest::newRow("pdf, by name") << u"/nonexistent/document.pdf"_s << u"pdf"_s;
        QTest::newRow("png, by name") << u"/nonexistent/picture.png"_s << u"image"_s;
    }

    void selection()
    {
        QFETCH(QString, path);
        QFETCH(QString, renderer);

        static const RendererRegistry registry;
        const RendererRegistry::Match match = registry.select(path);
        QCOMPARE(match.renderer->id, renderer);
        QVERIFY(match.mimeType.isValid());
    }

    void textFileReadsUtf8()
    {
        TextFile file;
        file.setSource(QUrl::fromLocalFile(fixture("text-plain.txt")));

        QVERIFY(file.isReady());
        QVERIFY(file.error().isEmpty());
        QVERIFY(!file.isTruncated());
        QVERIFY(file.text().contains(u"café"_s));
        QVERIFY(file.text().contains(u"日本語"_s));
        QCOMPARE(file.fileName(), u"text-plain.txt"_s);
    }

    void textFileFallsBackToLatin1()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, u"latin1.txt"_s, "caf\xe9\n");

        TextFile file;
        file.setSource(QUrl::fromLocalFile(path));
        QVERIFY(file.isReady());
        QCOMPARE(file.text(), u"café\n"_s);
    }

    void textFileReadsUtf16WithByteOrderMark()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, u"utf16.txt"_s, QByteArray("\xff\xfeh\0i\0\n\0", 8));

        TextFile file;
        file.setSource(QUrl::fromLocalFile(path));
        QVERIFY(file.isReady());
        QCOMPARE(file.text(), u"hi\n"_s);
    }

    void textFileTruncatesAtALineEnd()
    {
        QTemporaryDir dir;
        QByteArray data;
        while (data.size() < TextFile::maxBytes + 4096) {
            data.append("a line of text that repeats\n");
        }
        const QString path = writeFile(dir, u"big.txt"_s, data);

        TextFile file;
        file.setSource(QUrl::fromLocalFile(path));
        QVERIFY(file.isReady());
        QVERIFY(file.isTruncated());
        QVERIFY(file.text().size() <= TextFile::maxBytes);
        QVERIFY(file.text().endsWith(u'\n'));
    }

    void textFileChunksLargeFiles()
    {
        QTemporaryDir dir;
        QByteArray data;
        for (int i = 0; i < 650; ++i) {
            data.append("line " + QByteArray::number(i) + "\n");
        }
        const QString path = writeFile(dir, u"chunked.txt"_s, data);

        TextFile file;
        file.setSource(QUrl::fromLocalFile(path));
        QVERIFY(file.isReady());
        QVERIFY(file.isChunked());
        QCOMPARE(file.lineCount(), 650);
        QCOMPARE(file.chunkCount(), 7);
        QVERIFY(file.chunkText(0).startsWith("line 0\n"_L1));
        QVERIFY(file.chunkText(0).endsWith("line 99"_L1));
        QVERIFY(file.chunkText(6).startsWith("line 600\n"_L1));
        QVERIFY(file.chunkText(6).endsWith("line 649"_L1));
    }

    void textFileCopiesAcrossChunks()
    {
        QTemporaryDir dir;
        QByteArray data;
        for (int i = 0; i < 650; ++i) {
            data.append("line " + QByteArray::number(i) + "\n");
        }
        const QString path = writeFile(dir, u"chunked.txt"_s, data);

        TextFile file;
        file.setSource(QUrl::fromLocalFile(path));
        QCOMPARE(file.pieceCount(), 7);
        const QString text = file.text();
        const qsizetype secondChunk = text.indexOf(u"line 100\n"_s);
        QCOMPARE(file.textBetween(0, 3, 1, 4), text.mid(3, secondChunk + 4 - 3));
        QCOMPARE(file.textBetween(0, 0, 6, file.pieceLength(6)), text.chopped(1));
        QCOMPARE(file.textBetween(1, 4, 0, 3), QString());
        QCOMPARE(file.textBetween(0, 0, 7, 0), QString());
    }

    void textFileCountsWindowsLineEndsAsOnePosition()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, u"windows.txt"_s, "ab\r\ncd\r\n");

        TextFile file;
        file.setSource(QUrl::fromLocalFile(path));
        QCOMPARE(file.pieceCount(), 1);
        QCOMPARE(file.pieceLength(0), 6);
        QCOMPARE(file.textBetween(0, 1, 0, 4), u"b\r\nc"_s);
        QCOMPARE(file.textBetween(0, 3, 0, 6), u"cd\r\n"_s);
    }

    void textFileFindsTheLineAtAPosition()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, u"lines.txt"_s, "ab\r\ncd\nef");

        TextFile file;
        file.setSource(QUrl::fromLocalFile(path));
        QCOMPARE(file.lineAt(0, 1), QPoint(0, 3));
        QCOMPARE(file.lineAt(0, 2), QPoint(0, 3));
        QCOMPARE(file.lineAt(0, 4), QPoint(3, 6));
        QCOMPARE(file.lineAt(0, 7), QPoint(6, 8));
        QCOMPARE(file.textBetween(0, 0, 0, 3), u"ab\r\n"_s);
        QCOMPARE(file.lineAt(1, 0), QPoint());
    }

    void textFileIdentifiesCodeFiles_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("code");

        QTest::newRow("cpp") << u"main.cpp"_s << true;
        QTest::newRow("python") << u"script.py"_s << true;
        QTest::newRow("json") << u"data.json"_s << true;
        QTest::newRow("markdown") << u"notes.md"_s << true;
        QTest::newRow("log") << u"app.log"_s << true;
        QTest::newRow("csv") << u"table.csv"_s << true;
        QTest::newRow("plain txt") << u"notes.txt"_s << false;
        QTest::newRow("README") << u"README"_s << false;
        QTest::newRow("LICENSE") << u"LICENSE"_s << false;
        QTest::newRow("script without extension") << u"run-backup"_s << false;
    }

    void textFileIdentifiesCodeFiles()
    {
        QFETCH(QString, name);
        QFETCH(bool, code);

        QTemporaryDir dir;
        const QString path = writeFile(dir, name, "hello\n");
        TextFile file;
        file.setSource(QUrl::fromLocalFile(path));
        QCOMPARE(file.isCodeFile(), code);
    }

    void textFileMeasuresWidthAndDetectsRightToLeft()
    {
        QTemporaryDir dir;
        const QString asciiPath = writeFile(dir, u"ascii.txt"_s, "0123456789\n");
        const QString tabbedPath = writeFile(dir, u"tabbed.txt"_s, "\t\t0123456789\n");
        const QString japanesePath = writeFile(dir, u"jp.txt"_s, QStringLiteral("日本語テスト文字列確認\n").toUtf8());
        const QString hebrewPath = writeFile(dir, u"hebrew.txt"_s, QStringLiteral("שלום עולם\n").toUtf8());

        TextFile ascii;
        ascii.setSource(QUrl::fromLocalFile(asciiPath));
        TextFile tabbed;
        tabbed.setSource(QUrl::fromLocalFile(tabbedPath));
        TextFile japanese;
        japanese.setSource(QUrl::fromLocalFile(japanesePath));
        TextFile hebrew;
        hebrew.setSource(QUrl::fromLocalFile(hebrewPath));
        TextFile arabic;
        arabic.setSource(QUrl::fromLocalFile(fixture("text-arabic.txt")));

        QVERIFY(ascii.maxLineWidth() > 0);
        QVERIFY(tabbed.maxLineWidth() > ascii.maxLineWidth());
        QVERIFY(japanese.maxLineWidth() > ascii.maxLineWidth());
        QVERIFY(!ascii.hasRightToLeft());
        QVERIFY(!japanese.hasRightToLeft());
        QVERIFY(hebrew.hasRightToLeft());
        QVERIFY(arabic.hasRightToLeft());
    }

    void pdfTextFindsCharactersWordsAndLines()
    {
        PdfText pdf;
        pdf.setSource(QUrl::fromLocalFile(fixture("pdf-document.pdf")));
        const QString line = u"Keek renders every page of this PDF in one scrolling view."_s;
        const int lineStart = 8;
        const int lineEnd = lineStart + int(line.size());

        QCOMPARE(pdf.pageCount(), 3);
        QCOMPARE(pdf.text(0, 0, 6), u"Page 1"_s);
        QCOMPARE(pdf.text(0, lineStart, lineEnd), line);
        QCOMPARE(pdf.text(2, 0, 6), u"Page 3"_s);
        QCOMPARE(pdf.text(0, 10, 5), QString());
        QCOMPARE(pdf.text(0, 0, -1).size(), pdf.length(0));
        QCOMPARE(pdf.wordAt(0, lineStart + 1), QPoint(lineStart, lineStart + 4));
        QCOMPARE(pdf.wordAt(0, lineStart + 4), QPoint(lineStart, lineStart + 4));
        QCOMPARE(pdf.lineAt(0, lineStart + 3), QPoint(lineStart, lineEnd + 2));
        QCOMPARE(pdf.lineAt(0, 2), QPoint(0, lineStart));

        const QList<QRectF> keek = pdf.bounds(0, lineStart, lineStart + 4);
        QCOMPARE(keek.size(), 1);
        const QRectF box = keek.first();
        const qreal middle = box.center().y();
        QCOMPARE(pdf.indexAt(0, QPointF(box.left() + 0.5, middle)), lineStart);
        QCOMPARE(pdf.indexAt(0, QPointF(box.right() - 0.5, middle)), lineStart + 4);
        QCOMPARE(pdf.indexAt(0, QPointF(1, middle)), lineStart);
        QCOMPARE(pdf.indexAt(0, QPointF(1000, middle)), lineEnd);
        QCOMPARE(pdf.indexAt(0, QPointF(box.left() + 0.5, -100)), 0);
        QVERIFY(pdf.bounds(0, 5, 5).isEmpty());
    }

    void pdfTextIsEmptyForALockedPdf()
    {
        PdfText pdf;
        pdf.setSource(QUrl::fromLocalFile(fixture("pdf-password.pdf")));
        QCOMPARE(pdf.pageCount(), 0);
        QCOMPARE(pdf.length(0), 0);
        QCOMPARE(pdf.text(0, 0, -1), QString());
        QCOMPARE(pdf.indexAt(0, QPointF(10, 10)), 0);

        pdf.setPassword(u"wrong"_s);
        QCOMPARE(pdf.pageCount(), 0);
        pdf.setPassword(u"keek"_s);
        QCOMPARE(pdf.pageCount(), 1);
        QVERIFY(pdf.text(0, 0, -1).contains("Keek renders every page"_L1));
    }

    void textFileRejectsBinaryData()
    {
        TextFile file;
        file.setSource(QUrl::fromLocalFile(fixture("binary.bin")));
        QVERIFY(!file.isReady());
        QVERIFY(!file.error().isEmpty());
        QVERIFY(file.text().isEmpty());
    }

    void textFileReportsAMissingFile()
    {
        TextFile file;
        file.setSource(QUrl::fromLocalFile(u"/nonexistent/file.txt"_s));
        QVERIFY(!file.isReady());
        QVERIFY(!file.error().isEmpty());
    }

    void textFileResetsWhenTheSourceIsCleared()
    {
        TextFile file;
        file.setSource(QUrl::fromLocalFile(fixture("text-plain.txt")));
        file.setSource(QUrl());
        QVERIFY(!file.isReady());
        QVERIFY(file.text().isEmpty());
        QVERIFY(file.error().isEmpty());
    }

    void imageInfoReadsTheSize()
    {
        ImageInfo info;
        info.setSource(QUrl::fromLocalFile(fixture("image-landscape.png")));
        QCOMPARE(info.size(), QSize(640, 400));
        QVERIFY(!info.isScalable());
    }

    void imageInfoMarksVectorImagesScalable()
    {
        ImageInfo info;
        info.setSource(QUrl::fromLocalFile(fixture("image-vector.svg")));
        QCOMPARE(info.size(), QSize(200, 120));
        QVERIFY(info.isScalable());
    }

    void imageInfoTellsAnimatedImagesFromStills_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("animated");
        QTest::addColumn<int>("repeats");
        QTest::newRow("gif") << u"image-animated.gif"_s << true << -1;
        QTest::newRow("gif that plays once") << u"image-animated-once.gif"_s << true << 0;
        QTest::newRow("webp") << u"image-animated.webp"_s << true << -1;
        QTest::newRow("gif with one frame") << u"image-still.gif"_s << false << 0;
        QTest::newRow("still webp") << u"image-wide.webp"_s << false << 0;
        QTest::newRow("png") << u"image-small.png"_s << false << 0;
        QTest::newRow("svg") << u"image-vector.svg"_s << false << 0;
    }

    void imageInfoTellsAnimatedImagesFromStills()
    {
        QFETCH(QString, name);
        QFETCH(bool, animated);
        QFETCH(int, repeats);
        ImageInfo info;
        info.setSource(QUrl::fromLocalFile(fixture(name)));
        QCOMPARE(info.isAnimated(), animated);
        QCOMPARE(info.repeats(), repeats);
        QVERIFY(info.size().isValid());
    }

    void tablesAreParsed_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QList<QStringList>>("records");
        const auto row = [](const char *name, const QString &text, const QList<QStringList> &records) {
            QTest::newRow(name) << text << records;
        };
        row("commas", u"a,b\n1,2\n"_s, {{u"a"_s, u"b"_s}, {u"1"_s, u"2"_s}});
        row("no last line end", u"a,b\n1,"_s, {{u"a"_s, u"b"_s}, {u"1"_s, u""_s}});
        row("windows and old mac line ends", u"a,b\r\n1,2\r3,4"_s, {{u"a"_s, u"b"_s}, {u"1"_s, u"2"_s}, {u"3"_s, u"4"_s}});
        row("quotes", u"\"a, b\",\"say \"\"hi\"\"\"\n\"two\nlines\",x\n"_s, {{u"a, b"_s, u"say \"hi\""_s}, {u"two\nlines"_s, u"x"_s}});
        row("a quote inside a cell", u"a,5\" pipe\nb,c\n"_s, {{u"a"_s, u"5\" pipe"_s}, {u"b"_s, u"c"_s}});
        row("a quote that never closes", u"a,\"b\nc,d\n"_s, {{u"a"_s, u"\"b"_s}, {u"c"_s, u"d"_s}});
        row("semicolons with decimal commas", u"a;1,5\nb;2,5\n"_s, {{u"a"_s, u"1,5"_s}, {u"b"_s, u"2,5"_s}});
        row("tabs", u"a, x\tb\nc, y\td\n"_s, {{u"a, x"_s, u"b"_s}, {u"c, y"_s, u"d"_s}});
        row("bars", u"a|b\nc|d\n"_s, {{u"a"_s, u"b"_s}, {u"c"_s, u"d"_s}});
        row("a separator line", u"sep=|\r\na,b|c\r\n"_s, {{u"a,b"_s, u"c"_s}});
        row("blank lines", u"\na,b\n\n  \nc,d\n\n"_s, {{u"a"_s, u"b"_s}, {u"c"_s, u"d"_s}});
        row("uneven rows", u"a,b\nc\nd,e,f\n"_s, {{u"a"_s, u"b"_s}, {u"c"_s}, {u"d"_s, u"e"_s, u"f"_s}});
        row("one column", u"name\nx\n"_s, {{u"name"_s}, {u"x"_s}});
        row("nothing", QString(), {});
    }

    void tablesAreParsed()
    {
        QFETCH(QString, text);
        QFETCH(QList<QStringList>, records);
        const TableContent table = parseTable(text, false);
        QCOMPARE(table.records, records);
        QVERIFY(!table.truncated);
    }

    void aCutTableDropsItsUnfinishedRow()
    {
        const TableContent table = parseTable(u"a,b\n1,\"half\n"_s, true);
        QCOMPARE(table.records, (QList<QStringList>{{u"a"_s, u"b"_s}}));
        QVERIFY(table.truncated);
    }

    void tablesStopAtTheirLimits()
    {
        const TableContent rows = parseTable(u"a,b\n"_s.repeated(100), false, {.cells = 20, .columns = 10});
        QCOMPARE(rows.records.size(), 10);
        QVERIFY(rows.truncated);
        const TableContent columns = parseTable(u"x,"_s.repeated(50), false, {.cells = 100, .columns = 10});
        QCOMPARE(columns.records.constFirst().size(), 10);
        QVERIFY(columns.truncated);
    }

    void numbersAreRecognised_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("number");
        for (const QString &text : {u"0"_s, u"-12.5"_s, u" 1,234.50 "_s, u"3 000"_s, u"12%"_s, u"$5"_s, u"7 €"_s, u"1.5e-3"_s, u"2E5"_s, u"٣٤"_s}) {
            QTest::newRow(qPrintable(text)) << text << true;
        }
        for (const QString &text : {u""_s, u"-"_s, u"%"_s, u"a1"_s, u"2026-01-02"_s, u"12:30"_s, u"1e"_s, u"."_s, u"e5"_s}) {
            QTest::newRow(qPrintable(u"not "_s + text)) << text << false;
        }
    }

    void numbersAreRecognised()
    {
        QFETCH(QString, text);
        QFETCH(bool, number);
        QCOMPARE(isNumber(text), number);
    }

    void headersAreRecognised()
    {
        QVERIFY(startsWithHeader({{u"Name"_s, u"Age"_s}, {u"Amal"_s, u"30"_s}}));
        QVERIFY(startsWithHeader({{u"Country"_s, u"2019"_s, u"2020"_s}, {u"Oman"_s, u"1"_s, u"2"_s}}));
        QVERIFY(!startsWithHeader({{u"Amal"_s, u"30"_s}, {u"Noor"_s, u"31"_s}}));
        QVERIFY(!startsWithHeader({{u"Name"_s, u"Age"_s}}));
        QVERIFY(!startsWithHeader({}));
    }

    void tableFileDescribesItsRowsAndColumns()
    {
        TableFile file;
        file.setPadding(10);
        file.setSource(QUrl::fromLocalFile(fixture("table-orders.csv")));
        QVERIFY(file.isReady());
        QVERIFY(!file.isTruncated());
        QCOMPARE(file.rows(), 40);
        QCOMPARE(file.columns(), 7);
        QCOMPARE(file.cellText(0, 3), u"Item"_s);
        QCOMPARE(file.cellText(3, 6), u"Leave at the door, then call"_s);
        QCOMPARE(file.textBetween(3, 6, 3, 6), u"Leave at the door,\nthen call"_s);
        QCOMPARE(file.cellText(9, 6), QString());
        QVERIFY(file.isRightAligned(1, 5));
        QVERIFY(!file.isRightAligned(1, 2));
        QVERIFY(file.isRightAligned(2, 2));
        QCOMPARE(file.textBetween(0, 0, 1, 1), u"Order\tDate\n1001\t2026-02-04"_s);
        QCOMPARE(file.textBetween(3, 5, 3, 6), u"66.42\t\"Leave at the door,\nthen call\""_s);

        for (int column = 0; column < file.columns(); ++column) {
            QCOMPARE(file.columnAt(file.columnStart(column)), column);
            QCOMPARE(file.columnAt(file.columnStart(column + 1) - 1), column);
        }
        QCOMPARE(file.columnAt(-5), 0);
        QCOMPARE(file.columnsWithin(file.totalWidth()), 7);
        QCOMPARE(file.columnsWithin(1), 2);
        QCOMPARE(file.columnAt(file.totalWidth() + 5), 6);
        QVERIFY(file.columnWidth(6) <= file.maximumCellWidth() + 22);
        const qreal width = file.columnWidth(1);
        file.setScale(2);
        QVERIFY(file.columnWidth(1) > width * 1.5);

        file.setSource(QUrl::fromLocalFile(fixture("table-prices.csv")));
        QCOMPARE(file.firstRow(), 0);
        QCOMPARE(file.columns(), 3);
        QCOMPARE(file.cellText(-1, 2), u"C"_s);
        QCOMPARE(file.cellText(0, 0), u"Café"_s);
        QCOMPARE(file.cellText(0, 1), u"2,50"_s);

        file.setSource(QUrl::fromLocalFile(fixture("binary.bin")));
        QVERIFY(!file.isReady());
        QVERIFY(!file.error().isEmpty());
        QCOMPARE(file.rows(), 0);
    }

    void folderInfoCountsAndListsTheVisibleEntries()
    {
        FolderInfo info;
        info.setMaximumEntries(3);
        info.setSource(QUrl::fromLocalFile(fixture("folder")));

        QCOMPARE(info.fileCount(), 7);
        QCOMPARE(info.folderCount(), 2);
        QCOMPARE(info.entries().size(), 3);
        const QVariantMap first = info.entries().constFirst().toMap();
        QCOMPARE(first["name"_L1].toString(), u"Documents"_s);
        QVERIFY(!first["iconName"_L1].toString().isEmpty());

        QTRY_VERIFY(!info.isCounting());
        QCOMPARE(info.totalSize(), u"25.3 KiB"_s);
    }

    void folderInfoHandlesAnEmptyFolder()
    {
        QTemporaryDir dir;
        FolderInfo info;
        info.setSource(QUrl::fromLocalFile(dir.path()));
        QCOMPARE(info.fileCount(), 0);
        QCOMPARE(info.folderCount(), 0);
        QVERIFY(info.entries().isEmpty());
        QTRY_VERIFY(!info.isCounting());
        QCOMPARE(info.totalSize(), u"0 B"_s);
    }

    void folderInfoCanBeDestroyedWhileCounting()
    {
        for (int i = 0; i < 5; ++i) {
            FolderInfo info;
            info.setSource(QUrl::fromLocalFile(u"/usr"_s));
            info.setSource(QUrl::fromLocalFile(fixture("folder")));
        }
    }

    void archiveInfoListsTheContentsOfAWrapperFolder()
    {
        ArchiveInfo info;
        info.setSource(QUrl::fromLocalFile(fixture("archive-project.tar.gz")));
        QTRY_VERIFY(!info.isLoading());

        QVERIFY(!info.hasFailed());
        QCOMPARE(info.root(), u"project-1.0"_s);
        QCOMPARE(info.fileCount(), 7);
        QCOMPARE(info.folderCount(), 4);
        QCOMPARE(info.unpackedSize(), u"173 B"_s);
        QStringList names;
        for (const QVariant &entry : info.entries()) {
            names.append(entry.toMap()["name"_L1].toString());
        }
        QCOMPARE(names, (QStringList{u"docs"_s, u"src"_s, u"tests"_s, u"CMakeLists.txt"_s, u"LICENSE"_s, u"README.md"_s}));
        QCOMPARE(info.moreEntries(), 0);
    }

    void archiveInfoCountsAndListsTheVisibleEntries()
    {
        ArchiveInfo info;
        info.setMaximumEntries(3);
        info.setSource(QUrl::fromLocalFile(fixture("archive-files.zip")));
        QTRY_VERIFY(!info.isLoading());

        QVERIFY(!info.hasFailed());
        QVERIFY(info.root().isEmpty());
        QCOMPARE(info.fileCount(), 11);
        QCOMPARE(info.folderCount(), 2);
        QCOMPARE(info.unpackedSize(), u"90 B"_s);
        QCOMPARE(info.entries().size(), 3);
        QCOMPARE(info.moreEntries(), 6);
        const QVariantMap first = info.entries().constFirst().toMap();
        QCOMPARE(first["name"_L1].toString(), u"Photos"_s);
        QCOMPARE(first["iconName"_L1].toString(), u"folder"_s);
        const QVariantMap third = info.entries().at(2).toMap();
        QCOMPARE(third["name"_L1].toString(), u"budget.csv"_s);
        QVERIFY(!third["iconName"_L1].toString().isEmpty());
    }

    void archiveInfoReportsArchivesItCannotOpen_data()
    {
        QTest::addColumn<QString>("path");

        QTest::newRow("damaged") << fixture("archive-broken.zip");
        QTest::newRow("password") << fixture("archive-password.7z");
        QTest::newRow("missing") << u"/nonexistent/backup.zip"_s;
        QTest::newRow("not an archive") << fixture("text-plain.txt");
    }

    void archiveInfoReportsArchivesItCannotOpen()
    {
        QFETCH(QString, path);

        ArchiveInfo info;
        info.setSource(QUrl::fromLocalFile(path));
        QTRY_VERIFY(!info.isLoading());
        QVERIFY(info.hasFailed());
        QCOMPARE(info.fileCount(), 0);
        QVERIFY(info.entries().isEmpty());
    }

    void archiveInfoCanBeDestroyedWhileLoading()
    {
        for (int i = 0; i < 5; ++i) {
            ArchiveInfo info;
            info.setSource(QUrl::fromLocalFile(fixture("archive-project.tar.gz")));
            info.setSource(QUrl::fromLocalFile(fixture("archive-files.zip")));
        }
    }

    void mediaSettingsAreRemembered()
    {
        MediaSettings *settings = MediaSettings::instance();
        QSignalSpy changed(settings, &MediaSettings::changed);
        settings->setVideoMuted(false);
        settings->setAudioMuted(true);
        QCOMPARE(changed.count(), 2);

        const KConfigGroup group = KSharedConfig::openConfig(u"keekrc"_s, KConfig::SimpleConfig)->group(u"Media"_s);
        QCOMPARE(group.readEntry("VideoMuted", true), false);
        QCOMPARE(group.readEntry("AudioMuted", false), true);
        QVERIFY(!settings->isVideoMuted());
        QVERIFY(settings->isAudioMuted());

        settings->setVideoMuted(true);
        settings->setAudioMuted(false);
        QVERIFY(settings->isVideoMuted());
        QVERIFY(!settings->isAudioMuted());
        QVERIFY(!settings->autoplay());
    }

    void generalSettingsAreRemembered()
    {
        GeneralSettings *settings = GeneralSettings::instance();
        QCOMPARE(settings->stopAfter(), 10);
        QCOMPARE(settings->stopAfterUnit(), GeneralSettings::Unit::Minutes);
        QCOMPARE(settings->stopDelay(), std::chrono::minutes(10));

        QSignalSpy changed(settings, &GeneralSettings::changed);
        settings->setWhenClosed(GeneralSettings::WhenClosed::Stop);
        settings->setStopAfter(25);
        settings->setStopAfterUnit(GeneralSettings::Unit::Seconds);
        QCOMPARE(changed.count(), 3);
        QCOMPARE(settings->whenClosed(), GeneralSettings::WhenClosed::Stop);
        QCOMPARE(settings->stopDelay(), std::chrono::seconds(25));

        settings->setWhenClosed(GeneralSettings::WhenClosed::Stop);
        QCOMPARE(changed.count(), 3);

        settings->setStopAfter(0);
        QCOMPARE(settings->stopDelay(), std::chrono::seconds(0));
        settings->setStopAfter(-5);
        QCOMPARE(settings->stopAfter(), 0);
        settings->setStopAfter(100000);
        QCOMPARE(settings->stopAfter(), settings->maximumStopAfter());

        KConfigGroup group = KSharedConfig::openConfig(u"keekrc"_s, KConfig::SimpleConfig)->group(u"General"_s);
        QCOMPARE(group.readEntry("WhenClosed", QString()), u"stop"_s);
        QCOMPARE(group.readEntry("StopAfterUnit", QString()), u"seconds"_s);
        group.writeEntry("WhenClosed", u"bogus"_s);
        group.writeEntry("StopAfterUnit", u"bogus"_s);
        QCOMPARE(settings->whenClosed(), GeneralSettings::WhenClosed::KeepReady);
        QCOMPARE(settings->stopAfterUnit(), GeneralSettings::Unit::Minutes);

        group.writeEntry("WhenClosed", u"free"_s);
        QCOMPARE(settings->whenClosed(), GeneralSettings::WhenClosed::KeepReady);
        group.deleteGroup();
        group.sync();
        QCOMPARE(settings->whenClosed(), GeneralSettings::WhenClosed::KeepReady);
    }

    void textSettingsAreRemembered()
    {
        TextSettings *settings = TextSettings::instance();
        restoreDefaultSettings();
        QCOMPARE(settings->lineNumbers(), TextSettings::LineNumbers::All);
        QCOMPARE(settings->wrapsLines(), true);
        QCOMPARE(settings->markdownView(), TextSettings::MarkdownView::Formatted);

        QSignalSpy lineNumbersChanged(settings, &TextSettings::lineNumbersChanged);
        QSignalSpy wrapLinesChanged(settings, &TextSettings::wrapLinesChanged);
        QSignalSpy markdownViewChanged(settings, &TextSettings::markdownViewChanged);
        QSignalSpy changed(settings, &TextSettings::changed);
        settings->setLineNumbers(TextSettings::LineNumbers::CodeOnly);
        QCOMPARE(lineNumbersChanged.count(), 1);
        QCOMPARE(wrapLinesChanged.count(), 0);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(settings->lineNumbers(), TextSettings::LineNumbers::CodeOnly);

        settings->setLineNumbers(TextSettings::LineNumbers::CodeOnly);
        QCOMPARE(lineNumbersChanged.count(), 1);
        QCOMPARE(changed.count(), 1);

        settings->setWrapLines(false);
        QCOMPARE(wrapLinesChanged.count(), 1);
        QCOMPARE(lineNumbersChanged.count(), 1);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(settings->wrapsLines(), false);

        settings->setWrapLines(false);
        QCOMPARE(wrapLinesChanged.count(), 1);
        QCOMPARE(changed.count(), 2);

        KConfigGroup group = KSharedConfig::openConfig(u"keekrc"_s, KConfig::SimpleConfig)->group(u"Text"_s);
        QCOMPARE(group.readEntry("LineNumbers", QString()), u"code"_s);
        QCOMPARE(group.readEntry("WrapLines", true), false);

        settings->setMarkdownView(TextSettings::MarkdownView::Source);
        QCOMPARE(markdownViewChanged.count(), 1);
        QCOMPARE(changed.count(), 3);
        QCOMPARE(settings->markdownView(), TextSettings::MarkdownView::Source);
        QCOMPARE(group.readEntry("MarkdownView", QString()), u"source"_s);

        settings->setMarkdownView(TextSettings::MarkdownView::Source);
        QCOMPARE(markdownViewChanged.count(), 1);
        QCOMPARE(changed.count(), 3);

        settings->setLineNumbers(TextSettings::LineNumbers::Never);
        QCOMPARE(group.readEntry("LineNumbers", QString()), u"never"_s);
        QCOMPARE(settings->lineNumbers(), TextSettings::LineNumbers::Never);

        group.writeEntry("LineNumbers", u"bogus"_s);
        group.writeEntry("WrapLines", u"bogus"_s);
        group.writeEntry("MarkdownView", u"bogus"_s);
        QCOMPARE(settings->lineNumbers(), TextSettings::LineNumbers::All);
        QCOMPARE(settings->wrapsLines(), true);
        QCOMPARE(settings->markdownView(), TextSettings::MarkdownView::Formatted);

        group.deleteGroup();
        group.sync();
        QCOMPARE(settings->lineNumbers(), TextSettings::LineNumbers::All);
        QCOMPARE(settings->wrapsLines(), true);
        QCOMPARE(settings->markdownView(), TextSettings::MarkdownView::Formatted);
    }

    void titleBarSettingsAreRemembered()
    {
        TitleBarSettings *settings = TitleBarSettings::instance();
        restoreDefaultSettings();
        const QStringList defaults = {u"search"_s, u"source"_s, u"copy"_s, u"pin"_s, u"close"_s};
        QCOMPARE(settings->buttonOrder(), defaults);
        QCOMPARE(settings->hiddenButtons(), QStringList());
        QVERIFY(settings->showsPosition());

        QSignalSpy changed(settings, &TitleBarSettings::changed);
        const QStringList order = {u"close"_s, u"pin"_s, u"search"_s, u"source"_s, u"copy"_s};
        settings->setButtonOrder(order);
        settings->setHiddenButtons({u"pin"_s, u"copy"_s});
        settings->setShowPosition(false);
        QCOMPARE(changed.count(), 3);
        QCOMPARE(settings->buttonOrder(), order);
        QCOMPARE(settings->hiddenButtons(), QStringList({u"copy"_s, u"pin"_s}));
        QVERIFY(!settings->showsPosition());

        settings->setButtonOrder(order);
        settings->setHiddenButtons({u"copy"_s, u"pin"_s});
        settings->setShowPosition(false);
        QCOMPARE(changed.count(), 3);
    }

    void titleBarSettingsAcceptAnyButtonNames_data()
    {
        QTest::addColumn<QStringList>("names");
        QTest::addColumn<QStringList>("order");
        QTest::newRow("nothing saved") << QStringList() << QStringList{u"search"_s, u"source"_s, u"copy"_s, u"pin"_s, u"close"_s};
        QTest::newRow("unknown and repeated names") << QStringList{u"close"_s, u"gone"_s, u"close"_s, u"search"_s, u"source"_s, u"copy"_s, u"pin"_s}
                                                    << QStringList{u"close"_s, u"search"_s, u"source"_s, u"copy"_s, u"pin"_s};
        QTest::newRow("a new button follows its usual neighbour")
            << QStringList{u"close"_s, u"search"_s, u"copy"_s, u"pin"_s} << QStringList{u"close"_s, u"search"_s, u"source"_s, u"copy"_s, u"pin"_s};
        QTest::newRow("a new first button") << QStringList{u"pin"_s, u"source"_s, u"copy"_s, u"close"_s}
                                            << QStringList{u"search"_s, u"pin"_s, u"source"_s, u"copy"_s, u"close"_s};
    }

    void titleBarSettingsAcceptAnyButtonNames()
    {
        QFETCH(QStringList, names);
        QFETCH(QStringList, order);
        QCOMPARE(TitleBarSettings::completeOrder(names), order);
        QCOMPARE(TitleBarSettings::knownButtons({u"gone"_s, u"pin"_s}), QStringList{u"pin"_s});
    }

    void settingsDraftClampsAndFollowsExternalChanges()
    {
        GeneralSettings *general = GeneralSettings::instance();
        MediaSettings *media = MediaSettings::instance();
        restoreDefaultSettings();

        SettingsDraft draft;
        QVERIFY(!draft.hasUnapplied());
        QVERIFY(draft.isAtDefaults());

        draft.setStopAfter(-5);
        QCOMPARE(draft.stopAfter(), 0);
        draft.setStopAfter(100000);
        QCOMPARE(draft.stopAfter(), general->maximumStopAfter());
        QCOMPARE(general->stopAfter(), GeneralSettings::defaultStopAfter);

        draft.setVideoMuted(false);
        QVERIFY(draft.hasUnapplied());
        media->setVideoMuted(false);
        QCOMPARE(draft.isVideoMuted(), false);
        draft.setStopAfter(GeneralSettings::defaultStopAfter);
        QVERIFY(!draft.hasUnapplied());
        restoreDefaultSettings();
    }

    void settingsDraftCoversEverySetting()
    {
        restoreDefaultSettings();
        struct Owner {
            QObject *settings;
            SettingsDraft::Group group;
        };
        const std::array<Owner, 4> owners = {{{GeneralSettings::instance(), SettingsDraft::Group::General},
                                              {MediaSettings::instance(), SettingsDraft::Group::Media},
                                              {TextSettings::instance(), SettingsDraft::Group::Text},
                                              {TitleBarSettings::instance(), SettingsDraft::Group::TitleBar}}};

        SettingsDraft draft;
        const QMetaObject *meta = draft.metaObject();
        QStringList staged;
        for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
            const QMetaProperty property = meta->property(i);
            const char *name = property.name();
            if (!property.isWritable() || name == "group"_L1) {
                continue;
            }
            staged.append(QString::fromLatin1(name));
            const auto owner = std::ranges::find_if(owners, [name](const Owner &candidate) {
                return candidate.settings->metaObject()->indexOfProperty(name) >= 0;
            });
            QVERIFY2(owner != owners.end(), name);

            QObject *settings = owner->settings;
            const QVariant saved = settings->property(name);
            const QVariant changed = otherValue(property, saved);
            QVERIFY2(property.write(&draft, changed), name);
            QVERIFY2(draft.hasUnapplied(), name);
            for (const Owner &other : owners) {
                draft.setGroup(other.group);
                QVERIFY2(draft.isAtDefaults() == (other.group != owner->group), name);
            }
            draft.setGroup(owner->group);

            draft.apply();
            QCOMPARE(settings->property(name).toStringList(), changed.toStringList());
            QCOMPARE(settings->property(name).toInt(), changed.toInt());

            draft.restoreDefaults();
            QVERIFY2(draft.isAtDefaults(), name);
            draft.apply();
            QCOMPARE(settings->property(name), saved);
        }

        for (const Owner &owner : owners) {
            const QMetaObject *ownerMeta = owner.settings->metaObject();
            for (int i = ownerMeta->propertyOffset(); i < ownerMeta->propertyCount(); ++i) {
                const QMetaProperty property = ownerMeta->property(i);
                if (property.isWritable()) {
                    QVERIFY2(staged.contains(QString::fromLatin1(property.name())), property.name());
                }
            }
        }
    }

    void textLinksMatchUrlsAndTrimPunctuation()
    {
        const QString wrapped = u"See (https://example.com/a). and https://en.wikipedia.org/wiki/C_(lang)!"_s;
        const auto first = textLinkAt(wrapped, 8);
        QVERIFY(first.has_value());
        QCOMPARE(first->url, QUrl(u"https://example.com/a"_s));
        QCOMPARE(wrapped.sliced(first->start, first->end - first->start), u"https://example.com/a"_s);
        QVERIFY(!textLinkAt(wrapped, wrapped.indexOf(u')')).has_value());

        const auto wiki = textLinkAt(wrapped, wrapped.indexOf(u"wiki"_s));
        QVERIFY(wiki.has_value());
        QCOMPARE(wiki->url, QUrl(u"https://en.wikipedia.org/wiki/C_(lang)"_s));

        const QString mail = u"Write <mailto:cat@example.org>, thanks."_s;
        const auto mailLink = textLinkAt(mail, mail.indexOf(u"cat"_s));
        QVERIFY(mailLink.has_value());
        QCOMPARE(mailLink->url, QUrl(u"mailto:cat@example.org"_s));

        const QString markdown = u"[Keek](https://github.com/0xKa/keek)"_s;
        const auto mdLink = textLinkAt(markdown, markdown.indexOf(u"github"_s));
        QVERIFY(mdLink.has_value());
        QCOMPARE(mdLink->url, QUrl(u"https://github.com/0xKa/keek"_s));

        QVERIFY(!textLinkAt(u"example.com and src/main.cpp:42 and notes.md"_s, 3).has_value());
        QVERIFY(!textLinkAt(u"http:// and mailto:nobody"_s, 2).has_value());
        QVERIFY(!textLinkAt(u"foohttps://example.com"_s, 6).has_value());
    }

    void imageInfoHasNoSizeForOtherFiles()
    {
        ImageInfo info;
        info.setSource(QUrl::fromLocalFile(fixture("text-plain.txt")));
        QVERIFY(!info.size().isValid());
    }
};

QTEST_MAIN(RenderersTest)

#include "tst_renderers.moc"
