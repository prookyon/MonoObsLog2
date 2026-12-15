#include "unitconversions.h"

QString UnitConversions::formatDuration(int seconds)
{
    if (seconds < 60)
        return QStringLiteral("%1s").arg(seconds);

    const int minutes = seconds / 60;
    if (minutes < 60)
        return QStringLiteral("%1min").arg(minutes);

    return QStringLiteral("%1h %2min").arg(minutes / 60).arg(minutes % 60);
}
