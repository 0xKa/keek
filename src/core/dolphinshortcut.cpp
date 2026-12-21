#include "dolphinshortcut.h"

#include "keek_config.h"
#include "logging.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QFileInfo>
#include <QProcess>

using namespace Qt::StringLiterals;

namespace
{
constexpr int dolphinIsOpen = 4;
constexpr const char *noticeDismissed = "SpaceNoticeDismissed";

KConfigGroup dolphinGroup()
{
    return KSharedConfig::openConfig(u"keekrc"_s, KConfig::SimpleConfig)->group(u"Dolphin"_s);
}

bool isNoticeDismissed()
{
    return dolphinGroup().readEntry(noticeDismissed, false);
}

void rememberDismissal()
{
    KConfigGroup group = dolphinGroup();
    group.writeEntry(noticeDismissed, true);
    group.sync();
}
}

DolphinShortcut::DolphinShortcut(QObject *parent)
    : QObject(parent)
    , m_script(qEnvironmentVariable("KEEK_SHORTCUT_SCRIPT", QStringLiteral(KEEK_SHORTCUT_SCRIPT)))
{
    refresh();
}

bool DolphinShortcut::isKnown() const
{
    return m_known;
}

bool DolphinShortcut::isBound() const
{
    return m_bound;
}

bool DolphinShortcut::isBusy() const
{
    return m_busy;
}

DolphinShortcut::Notice DolphinShortcut::notice() const
{
    return m_notice;
}

void DolphinShortcut::refresh()
{
    if (m_busy || !QFileInfo(m_script).isExecutable()) {
        return;
    }
    m_busy = true;
    Q_EMIT changed();
    readStatus();
}

void DolphinShortcut::bind()
{
    change(u"bind"_s);
}

void DolphinShortcut::unbind()
{
    change(u"unbind"_s);
}

void DolphinShortcut::retry()
{
    if (!m_lastChange.isEmpty()) {
        change(m_lastChange);
    }
}

void DolphinShortcut::dismiss()
{
    if (!m_bound) {
        rememberDismissal();
    }
    m_notice = Notice::None;
    Q_EMIT changed();
}

void DolphinShortcut::change(const QString &command)
{
    if (m_busy) {
        return;
    }
    m_lastChange = command;
    m_busy = true;
    Q_EMIT changed();
    run(command, [this, command](int exitCode, const QString &) {
        if (exitCode == dolphinIsOpen) {
            m_notice = Notice::DolphinOpen;
        } else if (exitCode != 0) {
            m_notice = Notice::Failed;
        } else if (command == "bind"_L1) {
            m_notice = Notice::Ready;
        } else {
            m_notice = Notice::None;
            rememberDismissal();
        }
        qCInfo(lcKeek).noquote() << command << "Space in Dolphin, exit code" << exitCode;
        readStatus();
    });
}

void DolphinShortcut::readStatus()
{
    run(u"status"_s, [this](int exitCode, const QString &output) {
        m_busy = false;
        m_known = exitCode == 0;
        m_bound = output == "bound"_L1;
        if (m_bound && m_notice == Notice::Offer) {
            m_notice = Notice::None;
        } else if (m_known && !m_bound && m_notice == Notice::None && !isNoticeDismissed()) {
            m_notice = Notice::Offer;
        }
        Q_EMIT changed();
    });
}

void DolphinShortcut::run(const QString &command, const std::function<void(int, const QString &)> &finished)
{
    auto *process = new QProcess(this);
    process->setStandardInputFile(QProcess::nullDevice());
    connect(process, &QProcess::finished, this, [process, finished](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();
        const QString problem = QString::fromUtf8(process->readAllStandardError()).trimmed();
        if (!problem.isEmpty()) {
            qCWarning(lcKeek).noquote() << problem;
        }
        finished(status == QProcess::NormalExit ? exitCode : -1, QString::fromUtf8(process->readAllStandardOutput()).trimmed());
    });
    connect(process, &QProcess::errorOccurred, this, [process, finished](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) {
            return;
        }
        process->deleteLater();
        qCWarning(lcKeek).noquote() << process->errorString();
        finished(-1, QString());
    });
    process->start(m_script, {command});
}
