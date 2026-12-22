#pragma once

#include <QList>
#include <QString>
#include <QStringList>

struct TableContent {
    QList<QStringList> records;
    QChar delimiter = u',';
    bool truncated = false;
};

struct TableLimits {
    qsizetype cells = 500000;
    int columns = 1000;
};

TableContent parseTable(QStringView text, bool textTruncated, TableLimits limits = {});
bool isNumber(QStringView text);
bool startsWithHeader(const QList<QStringList> &records);
