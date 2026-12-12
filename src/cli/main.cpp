#include "keek_config.h"
#include "keek_version.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QEventLoop>
#include <QTextStream>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace
{
enum ExitCode {
    Ok = 0,
    UsageError = 1,
    DaemonUnreachable = 2,
    DaemonError = 3,
};

constexpr int callTimeoutMs = 3000;

void printUsage(QTextStream &out)
{
    out << "Usage: keek [command] [arguments]\n"
           "\n"
           "With no command, opens the Keek window.\n"
           "\n"
           "Commands:\n"
           "  show <paths>        Show the popup for these files\n"
           "  toggle <paths>      Show the popup, or hide it if it shows that file\n"
           "  hide                Hide the popup\n"
           "  next                Show the next file\n"
           "  previous            Show the previous file\n"
           "  pin [on|off|toggle] Keep the popup open when it loses focus (default: on)\n"
           "  state               Print the current state as JSON\n"
           "  screenshot <file>   Save what the popup is drawing to an image file\n"
           "  screenshot --window <file>\n"
           "                      Save what the Keek window is drawing to an image file\n"
           "  quit                Stop the daemon\n"
           "\n"
           "Exit codes: 0 success, 1 usage error, 2 keekd not reachable, 3 keekd reported an error\n";
}

int usageError(const QString &message)
{
    QTextStream err(stderr);
    err << "keek: " << message << "\n\n";
    printUsage(err);
    return UsageError;
}

QStringList absolutePaths(const QStringList &paths)
{
    QStringList result;
    result.reserve(paths.size());
    for (const QString &path : paths) {
        result.append(QDir::cleanPath(QDir::current().absoluteFilePath(path)));
    }
    return result;
}

QDBusMessage methodCall(const QString &method, const QVariantList &arguments)
{
    QDBusMessage message =
        QDBusMessage::createMethodCall(QStringLiteral(KEEK_DBUS_SERVICE), QStringLiteral(KEEK_DBUS_PATH), QStringLiteral(KEEK_DBUS_INTERFACE), method);
    message.setArguments(arguments);
    return message;
}

int call(const QString &method, const QVariantList &arguments = {}, QString *reply = nullptr)
{
    const QDBusMessage response = QDBusConnection::sessionBus().call(methodCall(method, arguments), QDBus::Block, callTimeoutMs);
    if (response.type() != QDBusMessage::ErrorMessage) {
        if (reply && !response.arguments().isEmpty()) {
            *reply = response.arguments().constFirst().toString();
        }
        return Ok;
    }

    QTextStream err(stderr);
    switch (QDBusError(response).type()) {
    case QDBusError::ServiceUnknown:
    case QDBusError::Disconnected:
        err << "keek: keekd is not running\n";
        return DaemonUnreachable;
    case QDBusError::NoReply:
    case QDBusError::Timeout:
    case QDBusError::TimedOut:
        err << "keek: keekd did not answer\n";
        return DaemonUnreachable;
    default:
        err << "keek: " << response.errorMessage() << '\n';
        return DaemonError;
    }
}

int quitDaemon()
{
    QTextStream err(stderr);
    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString service = QStringLiteral(KEEK_DBUS_SERVICE);
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered(service)) {
        err << "keek: keekd is not running\n";
        return DaemonUnreachable;
    }

    QDBusServiceWatcher watcher(service, bus, QDBusServiceWatcher::WatchForUnregistration);
    QEventLoop loop;
    QObject::connect(&watcher, &QDBusServiceWatcher::serviceUnregistered, &loop, &QEventLoop::quit);

    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(callTimeoutMs);

    bus.call(methodCall(u"Quit"_s, {}), QDBus::NoBlock);
    if (bus.interface()->isServiceRegistered(service)) {
        loop.exec();
    }
    if (bus.interface()->isServiceRegistered(service)) {
        err << "keek: keekd did not stop\n";
        return DaemonError;
    }
    return Ok;
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(u"keek"_s);
    app.setApplicationVersion(QStringLiteral(KEEK_VERSION));

    QStringList arguments = app.arguments().mid(1);
    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN");
    if (arguments.isEmpty()) {
        return call(u"OpenWindow"_s, {token});
    }

    QTextStream out(stdout);
    const QString command = arguments.takeFirst();

    if (command == "--help"_L1 || command == "-h"_L1 || command == "help"_L1) {
        printUsage(out);
        return Ok;
    }
    if (command == "--version"_L1 || command == "-v"_L1) {
        out << "keek " KEEK_VERSION "\n";
        return Ok;
    }

    if (command == "show"_L1 || command == "toggle"_L1) {
        if (arguments.isEmpty()) {
            return usageError(u"%1 needs at least one path"_s.arg(command));
        }
        return call(command == "show"_L1 ? u"Show"_s : u"Toggle"_s, {absolutePaths(arguments), token});
    }

    if (command == "screenshot"_L1) {
        const bool window = !arguments.isEmpty() && arguments.constFirst() == "--window"_L1;
        if (window) {
            arguments.removeFirst();
        }
        if (arguments.size() != 1) {
            return usageError(u"screenshot needs exactly one file"_s);
        }
        return call(window ? u"ScreenshotWindow"_s : u"Screenshot"_s, {absolutePaths(arguments).constFirst()});
    }

    if (command == "pin"_L1) {
        const QString mode = arguments.value(0, u"on"_s);
        if (arguments.size() > 1 || (mode != "on"_L1 && mode != "off"_L1 && mode != "toggle"_L1)) {
            return usageError(u"pin takes on, off or toggle"_s);
        }
        if (mode == "toggle"_L1) {
            return call(u"TogglePinned"_s);
        }
        return call(u"SetPinned"_s, {mode == "on"_L1});
    }

    const QStringList simpleCommands = {u"hide"_s, u"next"_s, u"previous"_s, u"state"_s, u"quit"_s};
    if (!simpleCommands.contains(command)) {
        return usageError(u"unknown command %1"_s.arg(command));
    }
    if (!arguments.isEmpty()) {
        return usageError(u"%1 takes no arguments"_s.arg(command));
    }

    if (command == "hide"_L1) {
        return call(u"Hide"_s);
    }
    if (command == "next"_L1) {
        return call(u"Next"_s);
    }
    if (command == "previous"_L1) {
        return call(u"Previous"_s);
    }
    if (command == "state"_L1) {
        QString json;
        const int result = call(u"State"_s, {}, &json);
        if (result == Ok) {
            out << json << '\n';
        }
        return result;
    }
    return quitDaemon();
}
