#pragma once

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantList>

class WeatherLocation : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit WeatherLocation(QObject *parent = nullptr);

    bool busy() const { return m_activeRequests > 0; }

    Q_INVOKABLE void detectLocation();
    Q_INVOKABLE void searchLocations(const QString &query);
    Q_INVOKABLE void fetchWeather(double latitude, double longitude, const QDateTime &dateTime);

    static QString describeWmoCode(int code);
    static QString emojiForWmoCode(int code);
    static QString formatTemperature(double tempC, const QString &unit);
    static QString formatWeather(int code, double tempC, const QString &unit);
    static QString convertWeatherDisplay(const QString &weatherText, double tempC, const QString &unit);

signals:
    void busyChanged();
    void locationDetected(const QString &label, double latitude, double longitude);
    void locationSearchResults(const QVariantList &results);
    void weatherFetched(const QString &description, double temperatureC, int weatherCode);
    void errorOccurred(const QString &message);

private:
    void incrementBusy();
    void decrementBusy();

    QNetworkAccessManager m_nam;
    int m_activeRequests = 0;
};
