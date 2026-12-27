#include "unitconversions.h"

#include <cmath>

QString UnitConversions::formatDuration(int seconds)
{
    if (seconds < 60)
        return QStringLiteral("%1s").arg(seconds);

    const int minutes = seconds / 60;
    if (minutes < 60)
        return QStringLiteral("%1min").arg(minutes);

    return QStringLiteral("%1h %2min").arg(minutes / 60).arg(minutes % 60);
}

QString UnitConversions::formatRA(double hours)
{
    const int totalSeconds = static_cast<int>(std::lround(std::abs(hours) * 3600.0));
    const int h = totalSeconds / 3600;
    const int m = (totalSeconds / 60) % 60;
    const int s = totalSeconds % 60;

    return QStringLiteral("%1h %2' %3\"")
        .arg(h)
        .arg(m, 2, 10, QLatin1Char('0'))
        .arg(s, 2, 10, QLatin1Char('0'));
}

QString UnitConversions::formatDec(double degrees)
{
    const int totalSeconds = static_cast<int>(std::lround(std::abs(degrees) * 3600.0));
    const int d = totalSeconds / 3600;
    const int m = (totalSeconds / 60) % 60;
    const int s = totalSeconds % 60;
    const QChar suffix = degrees < 0 ? QLatin1Char('S') : QLatin1Char('N');

    return QStringLiteral("%1° %2' %3\" %4")
        .arg(d)
        .arg(m, 2, 10, QLatin1Char('0'))
        .arg(s, 2, 10, QLatin1Char('0'))
        .arg(suffix);
}
