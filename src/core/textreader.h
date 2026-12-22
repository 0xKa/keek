#pragma once

#include <QString>

struct TextContent {
    QString text;
    QString error;
    bool truncated = false;
};

TextContent readText(const QString &path, qint64 maxBytes);
