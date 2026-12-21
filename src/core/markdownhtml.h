#pragma once

#include <QString>
#include <QUrl>

QString withoutFrontMatter(const QString &markdown);
QString markdownToHtml(const QString &markdown, const QUrl &base);
QString localImagePath(const QUrl &image);
