#ifndef UNITCONVERSIONS_H
#define UNITCONVERSIONS_H

#include <QString>

namespace UnitConversions
{
    // Discard leftover seconds for durations of one minute or more.
    QString formatDuration(int seconds);
}

#endif // UNITCONVERSIONS_H
