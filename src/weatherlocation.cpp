#include "weatherlocation.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>
#include <cmath>

WeatherLocation::WeatherLocation(QObject *parent) : QObject(parent) {}

void WeatherLocation::incrementBusy() {
    if (m_activeRequests++ == 0)
        emit busyChanged();
}

void WeatherLocation::decrementBusy() {
    if (m_activeRequests > 0 && --m_activeRequests == 0)
        emit busyChanged();
}

void WeatherLocation::detectLocation() {
    incrementBusy();
    QNetworkRequest req(QUrl("https://ipwho.is/"));
    req.setHeader(QNetworkRequest::UserAgentHeader, "MyJournal/0.1");
    req.setTransferTimeout(8000);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        decrementBusy();

        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(tr("Location detection failed: %1").arg(reply->errorString()));
            return;
        }

        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        if (!obj.value("success").toBool(true) || !obj.contains("latitude") || !obj.contains("longitude")) {
            emit errorOccurred(tr("Could not determine location from IP."));
            return;
        }

        const QString city = obj.value("city").toString();
        const QString region = obj.value("region_code").toString().isEmpty()
                                   ? obj.value("region").toString()
                                   : obj.value("region_code").toString();
        const QString country = obj.value("country_code").toString();

        QStringList parts;
        if (!city.isEmpty()) parts << city;
        if (!region.isEmpty() && region != city) parts << region;
        else if (!country.isEmpty()) parts << country;

        const QString label = parts.isEmpty() ? tr("Current Location") : parts.join(", ");
        emit locationDetected(label, obj.value("latitude").toDouble(), obj.value("longitude").toDouble());
    });
}

void WeatherLocation::searchLocations(const QString &query) {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        emit locationSearchResults({});
        return;
    }

    incrementBusy();
    QUrl url("https://nominatim.openstreetmap.org/search");
    QUrlQuery q;
    q.addQueryItem("format", "json");
    q.addQueryItem("limit", "6");
    q.addQueryItem("q", trimmed);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "MyJournal/0.1 (desktop journaling app)");
    req.setTransferTimeout(8000);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        decrementBusy();

        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(tr("Location search failed: %1").arg(reply->errorString()));
            return;
        }

        const QJsonArray arr = QJsonDocument::fromJson(reply->readAll()).array();
        QVariantList results;
        for (const QJsonValue &val : arr) {
            const QJsonObject item = val.toObject();
            QVariantMap map;
            map.insert("label", item.value("display_name").toString());
            map.insert("latitude", item.value("lat").toString().toDouble());
            map.insert("longitude", item.value("lon").toString().toDouble());
            results.append(map);
        }
        emit locationSearchResults(results);
    });
}

void WeatherLocation::fetchWeather(double latitude, double longitude, const QDateTime &dateTime) {
    incrementBusy();

    const QDate targetDate = dateTime.isValid() ? dateTime.date() : QDate::currentDate();
    const qint64 daysAgo = targetDate.daysTo(QDate::currentDate());
    const bool useArchive = daysAgo > 5;

    QUrl url(useArchive
                 ? QStringLiteral("https://archive-api.open-meteo.com/v1/archive")
                 : QStringLiteral("https://api.open-meteo.com/v1/forecast"));

    QUrlQuery q;
    q.addQueryItem("latitude", QString::number(latitude, 'f', 4));
    q.addQueryItem("longitude", QString::number(longitude, 'f', 4));
    q.addQueryItem("timezone", "auto");

    const bool isToday = (daysAgo == 0);
    if (isToday) {
        q.addQueryItem("current", "temperature_2m,weather_code");
    } else {
        const QString dayStr = targetDate.toString("yyyy-MM-dd");
        q.addQueryItem("start_date", dayStr);
        q.addQueryItem("end_date", dayStr);
        q.addQueryItem("hourly", "temperature_2m,weather_code");
    }
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "MyJournal/0.1");
    req.setTransferTimeout(8000);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, isToday, dateTime] {
        reply->deleteLater();
        decrementBusy();

        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(tr("Weather lookup failed: %1").arg(reply->errorString()));
            return;
        }

        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        double tempC = 0.0;
        int code = -1;

        if (isToday && obj.contains("current")) {
            const QJsonObject cur = obj.value("current").toObject();
            tempC = cur.value("temperature_2m").toDouble();
            code = cur.value("weather_code").toInt(-1);
        } else if (obj.contains("hourly")) {
            const QJsonObject hourly = obj.value("hourly").toObject();
            const QJsonArray temps = hourly.value("temperature_2m").toArray();
            const QJsonArray codes = hourly.value("weather_code").toArray();
            const int hourIdx = std::clamp(dateTime.time().hour(), 0, std::max(0, static_cast<int>(temps.size()) - 1));
            if (!temps.isEmpty())
                tempC = temps.at(hourIdx).toDouble();
            if (hourIdx < codes.size())
                code = codes.at(hourIdx).toInt(-1);
        }

        if (code < 0) {
            emit errorOccurred(tr("No weather data available for this date."));
            return;
        }

        const QString desc = formatWeather(code, tempC, QStringLiteral("C"));
        emit weatherFetched(desc, tempC, code);
    });
}

QString WeatherLocation::formatTemperature(double tempC, const QString &unit) {
    if (unit.compare("F", Qt::CaseInsensitive) == 0) {
        const double tempF = tempC * 9.0 / 5.0 + 32.0;
        return QString("%1°F").arg(QString::number(tempF, 'f', 1));
    }
    return QString("%1°C").arg(QString::number(tempC, 'f', 1));
}

QString WeatherLocation::formatWeather(int code, double tempC, const QString &unit) {
    return QString("%1 %2, %3")
        .arg(emojiForWmoCode(code), describeWmoCode(code), formatTemperature(tempC, unit));
}

QString WeatherLocation::convertWeatherDisplay(const QString &weatherText, double tempC, const QString &unit) {
    if (weatherText.isEmpty())
        return {};
    const bool wantF = (unit.compare("F", Qt::CaseInsensitive) == 0);
    if (!std::isnan(tempC)) {
        static const QRegularExpression tempRe(R"re(-?\d+(?:\.\d+)?\s*°\s*[CFcf])re");
        if (tempRe.match(weatherText).hasMatch()) {
            QString out = weatherText;
            out.replace(tempRe, formatTemperature(tempC, unit));
            return out;
        }
    }
    static const QRegularExpression anyTempRe(R"re((-?\d+(?:\.\d+)?)\s*°\s*([CFcf]))re");
    const auto m = anyTempRe.match(weatherText);
    if (m.hasMatch()) {
        const double val = m.captured(1).toDouble();
        const bool isF = m.captured(2).toUpper() == "F";
        if (isF == wantF)
            return weatherText;
        const double c = isF ? (val - 32.0) * 5.0 / 9.0 : val;
        QString out = weatherText;
        out.replace(m.capturedStart(), m.capturedLength(), formatTemperature(c, unit));
        return out;
    }
    return weatherText;
}

QString WeatherLocation::describeWmoCode(int code) {
    if (code == 0) return QObject::tr("Clear");
    if (code == 1) return QObject::tr("Mainly Clear");
    if (code == 2) return QObject::tr("Partly Cloudy");
    if (code == 3) return QObject::tr("Overcast");
    if (code == 45 || code == 48) return QObject::tr("Foggy");
    if (code >= 51 && code <= 57) return QObject::tr("Drizzle");
    if (code >= 61 && code <= 67) return QObject::tr("Rain");
    if (code >= 71 && code <= 77) return QObject::tr("Snow");
    if (code >= 80 && code <= 82) return QObject::tr("Showers");
    if (code >= 85 && code <= 86) return QObject::tr("Snow Showers");
    if (code >= 95) return QObject::tr("Thunderstorm");
    return QObject::tr("Fair");
}

QString WeatherLocation::emojiForWmoCode(int code) {
    if (code == 0 || code == 1) return QStringLiteral("☀️");
    if (code == 2) return QStringLiteral("⛅");
    if (code == 3) return QStringLiteral("☁️");
    if (code == 45 || code == 48) return QStringLiteral("🌫️");
    if (code >= 51 && code <= 57) return QStringLiteral("🌦️");
    if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return QStringLiteral("🌧️");
    if ((code >= 71 && code <= 77) || (code >= 85 && code <= 86)) return QStringLiteral("❄️");
    if (code >= 95) return QStringLiteral("⛈️");
    return QStringLiteral("🌤️");
}
