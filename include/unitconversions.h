#ifndef UNITCONVERSIONS_H
#define UNITCONVERSIONS_H

#include <QString>

namespace UnitConversions
{
    // Discard leftover seconds for durations of one minute or more.
    QString formatDuration(int seconds);
    // Format right ascension in hours as hours, minutes and seconds.
    QString formatRA(double hours);
    // Format declination in degrees as degrees, minutes, seconds and N/S.
    QString formatDec(double degrees);
}

#endif // UNITCONVERSIONS_H
