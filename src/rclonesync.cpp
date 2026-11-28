#include "rclonesync.h"

#include <QDateTime>
#include <QStandardPaths>

RcloneSync::RcloneSync(QObject *parent)
    : QObject(parent),
      m_executable(QStandardPaths::findExecutable("rclone")) {
    if (available()) {
        refreshRemotes();
    } else {
        m_statusText = tr("rclone not found on PATH (local cloud folders still work).");
    }
}

RcloneSync::~RcloneSync() {
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}

void RcloneSync::refreshRemotes() {
    if (!available())
        return;
    QProcess probe;
    probe.start(m_executable, {"listremotes"});
    if (!probe.waitForFinished(3000) || probe.exitCode() != 0)
        return;

    const QString out = QString::fromUtf8(probe.readAllStandardOutput());
    QStringList found;
    for (const QString &line : out.split('\n', Qt::SkipEmptyParts)) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty())
            found.append(trimmed);
    }
    if (found != m_remotes) {
        m_remotes = found;
        emit remotesChanged();
    }
}

void RcloneSync::push(const QString &localDir, const QString &remoteTarget) {
    startSync(localDir, remoteTarget, tr("Push to cloud"));
}

void RcloneSync::pull(const QString &localDir, const QString &remoteTarget) {
    startSync(remoteTarget, localDir, tr("Pull from cloud"));
}

void RcloneSync::startSync(const QString &src, const QString &dst, const QString &label) {
    if (!available()) {
        m_statusText = tr("rclone is not installed.");
        emit stateChanged();
        emit syncFinished(false, m_statusText);
        return;
    }
    if (m_syncing)
        return;
    if (src.trimmed().isEmpty() || dst.trimmed().isEmpty()) {
        m_statusText = tr("Set a remote target (e.g. gdrive:MyJournal) first.");
        emit stateChanged();
        emit syncFinished(false, m_statusText);
        return;
    }

    m_syncing = true;
    m_statusText = tr("%1 in progress...").arg(label);
    emit stateChanged();

    m_process.disconnect(this);
    connect(&m_process, &QProcess::finished, this, [this, label](int code, QProcess::ExitStatus status) {
        m_syncing = false;
        const bool ok = (code == 0 && status == QProcess::NormalExit);
        if (ok) {
            m_statusText = tr("%1 completed at %2").arg(label, QDateTime::currentDateTime().toString("HH:mm"));
        } else {
            const QString err = QString::fromUtf8(m_process.readAllStandardError()).trimmed();
            m_statusText = tr("%1 failed: %2").arg(label, err.isEmpty() ? tr("exit code %1").arg(code) : err);
        }
        emit stateChanged();
        emit syncFinished(ok, m_statusText);
    });

    m_process.start(m_executable, {"sync", src, dst, "--create-empty-src-dirs"});
}
