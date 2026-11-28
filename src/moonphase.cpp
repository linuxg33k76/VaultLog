#include "moonphase.h"

#include <QTimeZone>
#include <cmath>

namespace {
constexpr double kSynodicMonthDays = 29.53058867;
constexpr double kPi = 3.14159265358979323846;
} // namespace

MoonInfo MoonPhase::calculate(const QDateTime &dateTime) {
    const QDateTime dt = dateTime.isValid() ? dateTime.toUTC() : QDateTime::currentDateTimeUtc();
    // Reference astronomical new moon: 2000-01-06 18:14:00 UTC.
    const QDateTime reference(QDate(2000, 1, 6), QTime(18, 14, 0), QTimeZone::UTC);
    const double daysSinceRef = static_cast<double>(reference.secsTo(dt)) / 86400.0;

    double cycle = std::fmod(daysSinceRef / kSynodicMonthDays, 1.0);
    if (cycle < 0.0)
        cycle += 1.0;

    const double illuminationFrac = 0.5 * (1.0 - std::cos(2.0 * kPi * cycle));
    const int illumination = static_cast<int>(std::lround(illuminationFrac * 100.0));

    // Divide the 29.53-day cycle into 8 equal phase buckets centered on the 4 principal phases.
    const int bucket = static_cast<int>(std::floor(cycle * 8.0 + 0.5)) % 8;

    MoonInfo info;
    info.illumination = illumination;
    info.cycleFraction = cycle;

    switch (bucket) {
    case 0:
        info.phaseName = QStringLiteral("New Moon");
        info.emoji = QStringLiteral("🌑");
        break;
    case 1:
        info.phaseName = QStringLiteral("Waxing Crescent");
        info.emoji = QStringLiteral("🌒");
        break;
    case 2:
        info.phaseName = QStringLiteral("First Quarter");
        info.emoji = QStringLiteral("🌓");
        break;
    case 3:
        info.phaseName = QStringLiteral("Waxing Gibbous");
        info.emoji = QStringLiteral("🌔");
        break;
    case 4:
        info.phaseName = QStringLiteral("Full Moon");
        info.emoji = QStringLiteral("🌕");
        break;
    case 5:
        info.phaseName = QStringLiteral("Waning Gibbous");
        info.emoji = QStringLiteral("🌖");
        break;
    case 6:
        info.phaseName = QStringLiteral("Last Quarter");
        info.emoji = QStringLiteral("🌗");
        break;
    case 7:
    default:
        info.phaseName = QStringLiteral("Waning Crescent");
        info.emoji = QStringLiteral("🌘");
        break;
    }

    return info;
}
