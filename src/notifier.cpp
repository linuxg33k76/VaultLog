#include "notifier.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QProcess>
#include <QStandardPaths>
#include <QVariantList>
#include <QVariantMap>

Notifier::Notifier(QObject *parent) : QObject(parent) {
    m_timer.setInterval(30000);
    connect(&m_timer, &QTimer::timeout, this, &Notifier::checkReminder);
    m_timer.start();
}

void Notifier::setReminder(bool enabled, const QString &hhmm) {
    m_enabled = enabled;
    const QTime parsed = QTime::fromString(hhmm.trimmed(), "HH:mm");
    if (parsed.isValid())
        m_reminderTime = parsed;
}

void Notifier::setJournaledToday(bool journaled) {
    m_journaledToday = journaled;
}

bool Notifier::sendNotification(const QString &title, const QString &body) {
    QDBusInterface iface(
        "org.freedesktop.Notifications",
        "/org/freedesktop/Notifications",
        "org.freedesktop.Notifications",
        QDBusConnection::sessionBus());

    if (iface.isValid()) {
        QDBusReply<uint> reply = iface.call(
            "Notify",
            QStringLiteral("MyJournal"),
            static_cast<uint>(0),
            QStringLiteral("myjournal"),
            title,
            body,
            QStringList{},
            QVariantMap{},
            5000);
        if (reply.isValid())
            return true;
    }

    const QString notifySend = QStandardPaths::findExecutable("notify-send");
    if (!notifySend.isEmpty()) {
        return QProcess::startDetached(notifySend, {"-a", "MyJournal", "-i", "myjournal", title, body});
    }

    emit notificationError(tr("No desktop notification service available."));
    return false;
}

void Notifier::checkReminder() {
    if (!m_enabled || m_journaledToday)
        return;

    const QDate today = QDate::currentDate();
    if (m_lastNotifiedDate == today)
        return;

    const QTime now = QTime::currentTime();
    if (now.hour() == m_reminderTime.hour() && now.minute() == m_reminderTime.minute()) {
        m_lastNotifiedDate = today;
        sendNotification(
            tr("Time to write in MyJournal"),
            tr("Keep your journaling streak alive — record a quick reflection for today."));
    }
}
