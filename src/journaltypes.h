#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <limits>

struct JournalEntry {
    QString id;          // Relative path from data root, e.g. Personal/2026/11/2026-11-28-01.md
    QString filePath;    // Absolute path to the .md file
    QString journal;     // Top-level journal folder name
    int entryNumber = 1;
    QDateTime dateTime;
    QString title;
    QString body;
    QString moonPhase;
    QString moonEmoji;
    int moonIllumination = 0;
    QString weather;
    double temperatureC = std::numeric_limits<double>::quiet_NaN();
    int weatherCode = -1;
    QString location;
    double latitude = std::numeric_limits<double>::quiet_NaN();
    double longitude = std::numeric_limits<double>::quiet_NaN();
    QStringList tags;
    QStringList assets;        // Relative paths inside the month directory, e.g. Assets/photo.jpg
    QString thumbnailPath;     // Absolute path to first image asset, if any
    bool isSyncConflict = false;
    QString conflictInfo;      // e.g. "20261223-210500 · ABC1234" parsed from Syncthing filename
};

struct StreakStats {
    int currentStreak = 0;
    int longestStreak = 0;
    int totalEntries = 0;
    int activeDays = 0;
    bool journaledToday = false;
};
