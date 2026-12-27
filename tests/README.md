Sky Stats regression test uses an in-memory SQLite database and runs without opening a window.
It checks bin boundaries, poles, RA wrapping, cumulative exposure, invalid coordinates,
both magma and viridis color samples, legend consistency, hemisphere orientation (including missing location),
and refresh after deleting observations.
It also saves northern and southern sample renderings as `sky-stats-test.png` and
`sky-stats-south-test.png` in the test build directory.

The code-only palette selection is `SkyExposurePalettes::ActivePalette` in
`include/skyexposurepalettes.h`. Both palettes use the full 256 RGB samples from
viridisLite, with linear RGB interpolation between samples (viridisLite itself
uses Lab spline interpolation). Magma is active by default.

From a Visual Studio developer PowerShell, using your Qt installation path:

```powershell
cmake -S . -B cmake-build-debug-msvc -G Ninja -DCMAKE_BUILD_TYPE=Debug -DQt6_DIR=Q:/Qt/6.11.2/msvc2022_64/lib/cmake/Qt6 -DMONOOBSLOG_BUILD_TESTS=ON
cmake --build cmake-build-debug-msvc --target SkyStatsTests
$env:PATH = 'Q:\Qt\6.11.2\msvc2022_64\bin;' + $env:PATH
$env:QT_PLUGIN_PATH = 'Q:\Qt\6.11.2\msvc2022_64\plugins'
$env:QT_QPA_FONTDIR = 'C:\Windows\Fonts'
ctest --test-dir cmake-build-debug-msvc --output-on-failure
```
