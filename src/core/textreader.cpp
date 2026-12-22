#include "textreader.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QStringDecoder>

namespace
{
QString decode(const QByteArray &data, std::optional<QStringConverter::Encoding> detected)
{
    if (detected) {
        return QStringDecoder(*detected).decode(data);
    }

    QStringDecoder utf8(QStringConverter::Utf8);
    const QString text = utf8.decode(data);
    if (utf8.hasError()) {
        return QString::fromLatin1(data);
    }
    return text;
}
}

TextContent readText(const QString &path, qint64 maxBytes)
{
    TextContent content;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        content.error = QCoreApplication::translate("TextReader", "This file could not be read: %1.").arg(file.errorString());
        return content;
    }

    QByteArray data = file.read(maxBytes + 1);
    if (data.size() > maxBytes) {
        content.truncated = true;
        data.truncate(maxBytes);
        const qsizetype lastLineEnd = data.lastIndexOf('\n');
        if (lastLineEnd > 0) {
            data.truncate(lastLineEnd + 1);
        }
    }

    const auto detected = QStringConverter::encodingForData(data);
    if (!detected && data.contains('\0')) {
        return {{}, QCoreApplication::translate("TextReader", "This file holds binary data, not text."), false};
    }
    content.text = decode(data, detected);
    return content;
}
