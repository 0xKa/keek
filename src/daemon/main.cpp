#include "controller.h"
#include "dbusservice.h"
#include "jsonlog.h"
#include "keek_config.h"
#include "keek_version.h"
#include "logging.h"

#include <QCommandLineParser>
#include <QFile>
#include <QGuiApplication>
#include <QLibraryInfo>
#include <QQuickStyle>

using namespace Qt::StringLiterals;

namespace
{
void ensureControlsStyle()
{
    if (!qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE") || QGuiApplication::platformName() == "offscreen"_L1) {
        return;
    }
    if (QFile::exists(QLibraryInfo::path(QLibraryInfo::QmlImportsPath) + u"/org/kde/breeze/qmldir"_s)) {
        QQuickStyle::setStyle(u"org.kde.breeze"_s);
    }
}
}

int main(int argc, char **argv)
{
    installJsonLog();

    QGuiApplication app(argc, argv);
    ensureControlsStyle();
    app.setApplicationName(u"keekd"_s);
    app.setApplicationVersion(QStringLiteral(KEEK_VERSION));
    app.setDesktopFileName(QStringLiteral(KEEK_APP_ID));
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(u"Keek preview daemon"_s);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    Controller controller;
    if (!controller.isReady()) {
        qCCritical(lcKeek) << "The popup could not be loaded";
        return 1;
    }

    QObject::connect(&controller, &Controller::stopRequested, &app, &QCoreApplication::quit, Qt::QueuedConnection);

    DBusService service(&controller);
    QString error;
    if (!service.registerOnBus(&error)) {
        qCCritical(lcKeek).noquote() << error;
        return 1;
    }

    qCInfo(lcKeek) << "ready";
    return app.exec();
}
