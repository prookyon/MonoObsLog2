#include "astrocalc.h"
extern "C"
{
#include "novas.h"
}
#include <QDate>
#include <QDateTime>
#include <QTime>
#include <QTimeZone>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace
{
    constexpr double angleTolerance = 1e-5;
    constexpr double illuminationTolerance = 1e-4;

    struct ObjectCase
    {
        const char *name;
        QDateTime time;
        double lat;
        double lon;
        double raHours;
        double decDegrees;
        QDateTime expectedTransit;
        QDateTime expectedRise;
        QDateTime expectedSet;
        double expectedAzimuth;
        double expectedAltitude;
    };

    struct MoonCase
    {
        const char *name;
        QDateTime time;
        double lat;
        double lon;
        double expectedIllumination;
        double expectedRa;
        double expectedDec;
        double minIllumination;
        double maxIllumination;
    };

    QDateTime utc(int year, int month, int day, int hour, int minute, int second = 0)
    {
        return QDateTime(QDate(year, month, day), QTime(hour, minute, second), QTimeZone::UTC);
    }

    std::string describe(const QDateTime &time)
    {
        return time.isValid() ? time.toString(Qt::ISODate).toStdString() : std::string("invalid");
    }

    void require(bool condition, const std::string &message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    void requireNear(double actual, double expected, double tolerance, const std::string &label)
    {
        if (!std::isfinite(actual) || std::fabs(actual - expected) > tolerance)
        {
            std::ostringstream message;
            message << label << ": expected " << std::setprecision(12) << expected
                    << ", got " << actual << " (tolerance " << tolerance << ')';
            throw std::runtime_error(message.str());
        }
    }

    void requireEqualTime(const QDateTime &actual, const QDateTime &expected, const std::string &label)
    {
        if (actual != expected)
            throw std::runtime_error(label + ": expected " + describe(expected) + ", got " + describe(actual));
    }

    void printObjectCase(const std::string &name, const ObjectInfo &info)
    {
        std::cout << "Object: " << name << '\n'
                  << "  transit " << describe(info.transitTime)
                  << " rise " << describe(info.riseTime)
                  << " set " << describe(info.setTime) << '\n'
                  << std::fixed << std::setprecision(12)
                  << "  az " << info.azimuth << " el " << info.altitude << '\n';
    }

    void printMoonCase(const std::string &name, double illumination, double ra, double dec)
    {
        std::cout << "Moon: " << name << '\n'
                  << std::fixed << std::setprecision(12)
                  << "  illum " << illumination << " ra " << ra << " dec " << dec << '\n';
    }

    void checkObjectGolden(const ObjectCase &testCase, const ObjectInfo &info)
    {
        const std::string name = testCase.name;
        requireEqualTime(info.transitTime, testCase.expectedTransit, name + " transit");
        requireEqualTime(info.riseTime, testCase.expectedRise, name + " rise");
        requireEqualTime(info.setTime, testCase.expectedSet, name + " set");
        requireNear(info.azimuth, testCase.expectedAzimuth, angleTolerance, name + " azimuth");
        requireNear(info.altitude, testCase.expectedAltitude, angleTolerance, name + " altitude");
    }

    void checkObjectInvariants(const ObjectCase &testCase, const ObjectInfo &info)
    {
        const std::string name = testCase.name;
        require(info.transitTime.isValid() && info.riseTime.isValid() && info.setTime.isValid(),
                name + ": expected valid transit, rise and set times");
        const auto atRise = AstroCalc::getObjectInfo(info.riseTime, testCase.lat, testCase.lon,
                                                     testCase.raHours, testCase.decDegrees);
        const auto atSet = AstroCalc::getObjectInfo(info.setTime, testCase.lat, testCase.lon,
                                                    testCase.raHours, testCase.decDegrees);
        const auto atTransit = AstroCalc::getObjectInfo(info.transitTime, testCase.lat, testCase.lon,
                                                        testCase.raHours, testCase.decDegrees);
        require(std::fabs(atRise.altitude) < 2.5, name + ": rise time altitude near horizon");
        require(std::fabs(atSet.altitude) < 2.5, name + ": set time altitude near horizon");
        require(atRise.azimuth > 0.0 && atRise.azimuth < 180.0, name + ": rises in eastern half");
        require(atSet.azimuth > 180.0 && atSet.azimuth < 360.0, name + ": sets in western half");
        require(atTransit.altitude > atRise.altitude + 10.0 && atTransit.altitude > atSet.altitude + 10.0,
                name + ": object is higher at transit than at rise or set");
        requireNear(atTransit.altitude, 90.0 - std::fabs(testCase.lat - testCase.decDegrees), 2.0,
                    name + " transit altitude near expected culmination");
    }

    void checkMoonGolden(const MoonCase &testCase, double illumination, double ra, double dec)
    {
        const std::string name = testCase.name;
        requireNear(illumination, testCase.expectedIllumination, illuminationTolerance, name + " illumination");
        requireNear(ra, testCase.expectedRa, angleTolerance, name + " RA");
        requireNear(dec, testCase.expectedDec, angleTolerance, name + " Dec");
    }

    void checkMoonInvariants(const MoonCase &testCase, double illumination, double ra, double dec)
    {
        const std::string name = testCase.name;
        require(std::isfinite(illumination) && std::isfinite(ra) && std::isfinite(dec),
                name + ": moon values must be finite");
        require(illumination >= 0.0 && illumination <= 100.0, name + ": illumination within 0-100%");
        require(illumination >= testCase.minIllumination && illumination <= testCase.maxIllumination,
                name + ": illumination matches expected lunar phase range");
        require(ra >= 0.0 && ra < 360.0, name + ": RA within 0-360 degrees");
        require(dec >= -90.0 && dec <= 90.0, name + ": Dec within -90 to +90 degrees");
    }
}

int main(int argc, char **argv)
{
    const bool printBaseline = argc > 1 && std::string(argv[1]) == "--print-baseline";
    try
    {
        std::cout << "SuperNOVAS " << SUPERNOVAS_MAJOR_VERSION << '.'
                  << SUPERNOVAS_MINOR_VERSION << '.' << SUPERNOVAS_PATCHLEVEL
                  << SUPERNOVAS_RELEASE_STRING << '\n';
        const ObjectCase objectCases[] = {
            {"Vega from northern mid-latitude", utc(2026, 3, 20, 21, 30), 45.0, 7.0982, 18.615649, 38.783689,
             utc(2026, 3, 21, 6, 14), utc(2026, 3, 21, 20, 34), utc(2026, 3, 21, 15, 57),
             35.879002979332, 4.501842708664},
            {"Sirius from northern mid-latitude", utc(2026, 1, 15, 22, 0), 50.7374, 7.0982, 6.752481, -16.716116,
             utc(2026, 1, 15, 22, 36), utc(2026, 1, 16, 17, 59), utc(2026, 1, 16, 3, 13),
             170.579095502027, 22.045859162798},
            {"Sirius from southern mid-latitude", utc(2026, 1, 15, 10, 0), -33.8688, 151.2093, 6.752481, -16.716116,
             utc(2026, 1, 15, 13, 1), utc(2026, 1, 16, 6, 13), utc(2026, 1, 15, 19, 49),
             78.829119276044, 45.878871685772},
            {"RA wrap near 24h", utc(2026, 9, 23, 12, 0), 40.0, 0.0, 23.999, 0.0,
             utc(2026, 9, 23, 23, 49), utc(2026, 9, 23, 17, 47), utc(2026, 9, 24, 5, 56),
             3.135549195418, -49.807816680916},
            {"Equator meridian", utc(2026, 9, 22, 12, 0), 0.0, 0.0, 12.0, 0.0,
             utc(2026, 9, 23, 11, 55), utc(2026, 9, 23, 5, 54), utc(2026, 9, 22, 17, 57),
             261.665239863645, 88.966746599377},
        };
        for (const auto &testCase : objectCases)
        {
            const auto info = AstroCalc::getObjectInfo(testCase.time, testCase.lat, testCase.lon,
                                                       testCase.raHours, testCase.decDegrees);
            if (printBaseline)
            {
                printObjectCase(testCase.name, info);
                continue;
            }
            checkObjectGolden(testCase, info);
            checkObjectInvariants(testCase, info);
        }

        const MoonCase moonCases[] = {
            {"New moon northern", utc(2024, 1, 11, 11, 57), 50.7374, 7.0982,
             0.264962250383, 292.935142929713, -27.722713310743, 0.0, 1.0},
            {"First quarter northern", utc(2024, 1, 18, 3, 53), 50.7374, 7.0982,
             49.642985418282, 24.716393760691, 10.287579237926, 40.0, 60.0},
            {"Full moon northern", utc(2024, 1, 25, 17, 54), 50.7374, 7.0982,
             99.856681273351, 129.113920735410, 23.030024788003, 99.0, 100.0},
            {"Full moon southern", utc(2024, 1, 25, 17, 54), -33.8688, 151.2093,
             99.786527246655, 127.777854555764, 24.320956048051, 99.0, 100.0},
            {"Moon late 2026", utc(2026, 12, 28, 0, 0), 50.7374, 7.0982,
             78.464763027415, 152.820304391998, 9.747273440632, 0.0, 100.0},
        };
        for (const auto &testCase : moonCases)
        {
            double illumination = 0.0;
            double ra = 0.0;
            double dec = 0.0;
            AstroCalc::moonInfoForDate(testCase.time, testCase.lat, testCase.lon,
                                       &illumination, &ra, &dec);
            if (printBaseline)
            {
                printMoonCase(testCase.name, illumination, ra, dec);
                continue;
            }
            checkMoonGolden(testCase, illumination, ra, dec);
            checkMoonInvariants(testCase, illumination, ra, dec);
        }

        if (!printBaseline)
        {
            const auto objectUtc = AstroCalc::getObjectInfo(utc(2026, 1, 15, 22, 0), 50.7374, 7.0982,
                                                            6.752481, -16.716116);
            const QDateTime objectLocal(QDate(2026, 1, 16), QTime(0, 0),
                                        QTimeZone::fromSecondsAheadOfUtc(2 * 3600));
            const auto objectFromLocal = AstroCalc::getObjectInfo(objectLocal, 50.7374, 7.0982,
                                                                  6.752481, -16.716116);
            require(objectFromLocal.transitTime == objectUtc.transitTime &&
                        objectFromLocal.riseTime == objectUtc.riseTime &&
                        objectFromLocal.setTime == objectUtc.setTime &&
                        objectFromLocal.azimuth == objectUtc.azimuth &&
                        objectFromLocal.altitude == objectUtc.altitude,
                    "getObjectInfo converts local time to UTC");

            double utcIllumination = 0.0, utcRa = 0.0, utcDec = 0.0;
            AstroCalc::moonInfoForDate(utc(2024, 1, 25, 17, 54), 50.7374, 7.0982,
                                       &utcIllumination, &utcRa, &utcDec);
            const QDateTime moonLocal(QDate(2024, 1, 26), QTime(3, 54),
                                      QTimeZone::fromSecondsAheadOfUtc(10 * 3600));
            double localIllumination = 0.0, localRa = 0.0, localDec = 0.0;
            AstroCalc::moonInfoForDate(moonLocal, 50.7374, 7.0982,
                                       &localIllumination, &localRa, &localDec);
            require(localIllumination == utcIllumination && localRa == utcRa && localDec == utcDec,
                    "moonInfoForDate converts local time to UTC");
        }
        std::cout << "AstroCalc tests passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "AstroCalc test failure: " << error.what() << '\n';
        return 1;
    }
}
