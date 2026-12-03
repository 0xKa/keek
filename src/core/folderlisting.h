#pragma once

#include <QCollator>
#include <QFileInfoList>
#include <QString>
#include <QStringList>

QCollator naturalCollator();
QFileInfoList sortedEntries(const QString &folder, bool includeHidden);
QStringList browsableSiblings(const QString &path);
