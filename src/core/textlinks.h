#pragma once

#include <QStringView>
#include <QUrl>

#include <optional>

struct TextLink {
    int start = 0;
    int end = 0;
    QUrl url;
};

std::optional<TextLink> textLinkAt(QStringView line, int offset);
