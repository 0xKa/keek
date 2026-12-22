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
#include <QFileInfo>
#include <QProcess>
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

enum class Report {
    Terminal,
    Desktop,
};

constexpr int callTimeoutMs = 3000;
constexpr int probeTimeoutMs = 3000;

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
           "  source [on|off|toggle]\n"
           "                      Show a Markdown or CSV file as source or formatted (default: on)\n"
           "  zoom <in|out|reset|percent>\n"
           "                      Zoom an image, a PDF, a text file or a table, such as zoom 150\n"
           "  search [--match-case] <text>\n"
           "                      Search the text file, PDF or table for this text\n"
           "  search --next|--previous|--close\n"
           "                      Go to another match, or close the search\n"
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

struct StartFailure {
    QString summary;
    QString detail;
};

bool isLibraryError(const QString &line)
{
    return line.contains("not found (required by"_L1) || line.contains("cannot open shared object file"_L1) || line.contains("symbol lookup error"_L1);
}

StartFailure probeDaemon()
{
    const QString path = QCoreApplication::applicationDirPath() + u"/keekd"_s;
    if (!QFileInfo(path).isExecutable()) {
        return {u"keekd is not installed next to keek"_s, path};
    }

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"QT_QPA_PLATFORM"_s, u"offscreen"_s);
    QProcess probe;
    probe.setProcessEnvironment(environment);
    probe.start(path, {u"--version"_s});
    if (!probe.waitForFinished(probeTimeoutMs)) {
        probe.kill();
        probe.waitForFinished();
        return {};
    }
    if (probe.exitStatus() == QProcess::NormalExit && probe.exitCode() == 0) {
        return {};
    }

    const QString detail = QString::fromLocal8Bit(probe.readAllStandardError()).trimmed().section(u'\n', 0, 0);
    if (isLibraryError(detail)) {
        return {u"keekd cannot start because the Qt or KDE libraries changed since Keek was built. Rebuild Keek and install it again."_s, detail};
    }
    return {u"keekd cannot start"_s, detail};
}

void notify(const StartFailure &failure)
{
    QDBusMessage message = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s,
                                                          u"/org/freedesktop/Notifications"_s,
                                                          u"org.freedesktop.Notifications"_s,
                                                          u"Notify"_s);
    const QString body = failure.detail.isEmpty() ? failure.summary : failure.summary + u"\n\n"_s + failure.detail;
    message.setArguments({u"Keek"_s,
                          0u,
                          QStringLiteral(KEEK_APP_ID),
                          u"Keek cannot show previews"_s,
                          body.toHtmlEscaped(),
                          QStringList{},
                          QVariantMap{{u"desktop-entry"_s, QStringLiteral(KEEK_APP_ID)}},
                          -1});
    QDBusConnection::sessionBus().call(message, QDBus::Block, callTimeoutMs);
}

bool isStartError(const QDBusError &error)
{
    return error.name().startsWith("org.freedesktop.DBus.Error.Spawn."_L1) || error.message().contains("Could not activate"_L1);
}

int daemonNotRunning(const QDBusError &error, Report report)
{
    QTextStream err(stderr);
    StartFailure failure = probeDaemon();
    if (failure.summary.isEmpty() && isStartError(error)) {
        failure = {u"keekd failed to start. Its log is in the user journal: journalctl --user -t keekd"_s, error.message()};
    }
    if (failure.summary.isEmpty()) {
        err << "keek: keekd is not running\n";
        return DaemonUnreachable;
    }

    err << "keek: " << failure.summary << '\n';
    if (!failure.detail.isEmpty()) {
        err << "keek: " << failure.detail << '\n';
    }
    if (report == Report::Desktop) {
        notify(failure);
    }
    return DaemonUnreachable;
}

int call(const QString &method, const QVariantList &arguments = {}, Report report = Report::Terminal, QString *reply = nullptr)
{
    const QDBusMessage response = QDBusConnection::sessionBus().call(methodCall(method, arguments), QDBus::Block, callTimeoutMs);
    if (response.type() != QDBusMessage::ErrorMessage) {
        if (reply && !response.arguments().isEmpty()) {
            *reply = response.arguments().constFirst().toString();
        }
        return Ok;
    }

    QTextStream err(stderr);
    const QDBusError error(response);
    if (error.type() == QDBusError::ServiceUnknown || isStartError(error)) {
        return daemonNotRunning(error, report);
    }
    switch (error.type()) {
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

int search(QStringList arguments)
{
    const QString option = arguments.value(0);
    if (arguments.size() == 1) {
        if (option == "--next"_L1) {
            return call(u"NextMatch"_s);
        }
        if (option == "--previous"_L1) {
            return call(u"PreviousMatch"_s);
        }
        if (option == "--close"_L1) {
            return call(u"CloseSearch"_s);
        }
    }
    const bool matchCase = option == "--match-case"_L1;
    if (matchCase) {
        arguments.removeFirst();
    }
    const bool literal = arguments.value(0) == "--"_L1;
    if (literal) {
        arguments.removeFirst();
    }
    if (arguments.size() != 1 || arguments.constFirst().isEmpty() || (!literal && arguments.constFirst().startsWith("--"_L1))) {
        return usageError(u"search needs one text, or --next, --previous or --close"_s);
    }
    return call(u"Search"_s, {arguments.constFirst(), matchCase});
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
        return call(u"OpenWindow"_s, {token}, Report::Desktop);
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
        return call(command == "show"_L1 ? u"Show"_s : u"Toggle"_s, {absolutePaths(arguments), token}, Report::Desktop);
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

    if (command == "source"_L1) {
        const QString mode = arguments.value(0, u"on"_s);
        if (arguments.size() > 1 || (mode != "on"_L1 && mode != "off"_L1 && mode != "toggle"_L1)) {
            return usageError(u"source takes on, off or toggle"_s);
        }
        if (mode == "toggle"_L1) {
            return call(u"ToggleSource"_s);
        }
        return call(u"SetSource"_s, {mode == "on"_L1});
    }

    if (command == "zoom"_L1) {
        if (arguments.size() != 1) {
            return usageError(u"zoom takes in, out, reset or a percentage"_s);
        }
        QString level = arguments.constFirst();
        if (level == "in"_L1) {
            return call(u"ZoomIn"_s);
        }
        if (level == "out"_L1) {
            return call(u"ZoomOut"_s);
        }
        if (level == "reset"_L1) {
            return call(u"SetZoom"_s, {0});
        }
        if (level.endsWith(u'%')) {
            level.chop(1);
        }
        bool isNumber = false;
        const int percent = level.toInt(&isNumber);
        if (!isNumber || percent <= 0) {
            return usageError(u"zoom takes in, out, reset or a percentage"_s);
        }
        return call(u"SetZoom"_s, {percent});
    }

    if (command == "search"_L1) {
        return search(arguments);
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
        const int result = call(u"State"_s, {}, Report::Terminal, &json);
        if (result == Ok) {
            out << json << '\n';
        }
        return result;
    }
    return quitDaemon();
}
