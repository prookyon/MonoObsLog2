Sky Stats regression test uses an in-memory SQLite database and runs without opening a window.
It checks bin boundaries, poles, RA wrapping, cumulative exposure, invalid coordinates,
both magma and viridis color samples, legend consistency, hemisphere orientation (including missing location),
and refresh after deleting observations.
It also saves northern and southern sample renderings as `sky-stats-test.png` and
`sky-stats-south-test.png` in the test build directory.

`AstroCalcTests` guards the SuperNOVAS integration in `AstroCalc` with golden values captured
from SuperNOVAS 1.8.0. It pins transit, rise, set, azimuth and altitude for several observer
locations and targets, Moon illumination/RA/Dec around new, quarter and full moon in both
hemispheres, and local-time-to-UTC handling. It also checks geometric invariants such as objects
rising in the east, setting in the west, reaching their highest altitude at transit, and Moon
phase ranges. Any changed result fails with the expected and actual value. After an intentional
upgrade, inspect the diff and update the expected values from `AstroCalcTests --print-baseline`.

The code-only palette selection is `SkyExposurePalettes::ActivePalette` in
`include/skyexposurepalettes.h`. Both palettes use the full 256 RGB samples from
viridisLite, with linear RGB interpolation between samples (viridisLite itself
uses Lab spline interpolation). Magma is active by default.

From a Visual Studio developer PowerShell, using your Qt installation path:

```powershell
cmake -S . -B cmake-build-debug-msvc -G Ninja -DCMAKE_BUILD_TYPE=Debug -DQt6_DIR=Q:/Qt/6.11.2/msvc2022_64/lib/cmake/Qt6 -DMONOOBSLOG_BUILD_TESTS=ON
cmake --build cmake-build-debug-msvc --target SkyStatsTests AstroCalcTests
$env:PATH = 'Q:\Qt\6.11.2\msvc2022_64\bin;' + $env:PATH
$env:QT_PLUGIN_PATH = 'Q:\Qt\6.11.2\msvc2022_64\plugins'
$env:QT_QPA_FONTDIR = 'C:\Windows\Fonts'
ctest --test-dir cmake-build-debug-msvc --output-on-failure
```
