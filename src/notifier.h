#pragma once

#include <QDate>
#include <QObject>
#include <QString>
#include <QTime>
#include <QTimer>

class Notifier : public QObject {
    Q_OBJECT
public:
    explicit Notifier(QObject *parent = nullptr);

    void setReminder(bool enabled, const QString &hhmm);
    void setJournaledToday(bool journaled);

    Q_INVOKABLE bool sendNotification(const QString &title, const QString &body);

signals:
    void notificationError(const QString &message);

private:
    void checkReminder();

    QTimer m_timer;
    bool m_enabled = false;
    QTime m_reminderTime = QTime(20, 0);
    bool m_journaledToday = false;
    QDate m_lastNotifiedDate;
};
