#pragma once

#include <QDir>
#include <QString>

inline constexpr const char *runThroughCtest = "Run through ctest, which gives the tests throwaway settings and an offscreen screen";

inline bool isInsideTestHome(const char *variable)
{
    const QString home = QDir::cleanPath(QStringLiteral(KEEK_TEST_HOME));
    const QString path = QDir::cleanPath(qEnvironmentVariable(variable));
    return path.startsWith(home + u'/');
}

inline bool isTestEnvironment()
{
    return qEnvironmentVariable("QT_QPA_PLATFORM").startsWith(QStringLiteral("offscreen")) && isInsideTestHome("XDG_CONFIG_HOME")
        && isInsideTestHome("XDG_DATA_HOME") && isInsideTestHome("XDG_CACHE_HOME") && isInsideTestHome("XDG_STATE_HOME");
}
