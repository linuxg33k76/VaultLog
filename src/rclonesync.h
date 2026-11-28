#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

class RcloneSync : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool syncing READ syncing NOTIFY stateChanged)
    Q_PROPERTY(QStringList remotes READ remotes NOTIFY remotesChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)

public:
    explicit RcloneSync(QObject *parent = nullptr);
    ~RcloneSync() override;

    bool available() const { return !m_executable.isEmpty(); }
    bool syncing() const { return m_syncing; }
    QStringList remotes() const { return m_remotes; }
    QString statusText() const { return m_statusText; }

    Q_INVOKABLE void refreshRemotes();
    Q_INVOKABLE void push(const QString &localDir, const QString &remoteTarget);
    Q_INVOKABLE void pull(const QString &localDir, const QString &remoteTarget);

signals:
    void stateChanged();
    void remotesChanged();
    void syncFinished(bool ok, const QString &message);

private:
    void startSync(const QString &src, const QString &dst, const QString &label);

    QString m_executable;
    QStringList m_remotes;
    bool m_syncing = false;
    QString m_statusText;
    QProcess m_process;
};
