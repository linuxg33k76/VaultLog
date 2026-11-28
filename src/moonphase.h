#pragma once

#include <QDateTime>
#include <QString>

struct MoonInfo {
    QString phaseName;
    QString emoji;
    int illumination = 0; // 0..100
    double cycleFraction = 0.0; // 0.0 (New) .. 0.5 (Full) .. 1.0
};

class MoonPhase {
public:
    static MoonInfo calculate(const QDateTime &dateTime);
};
