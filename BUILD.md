# General
Only tested build system is Cmake with MSVC and Vcpkg.

Building is only tested on Windows.

Some environment variables are needed, sample values:
```
setx VCPKG_ROOT "C:\Users\some_user\.vcpkg-clion\vcpkg"
setx QT_ROOT    "Q:\Qt\6.12.1\msvc2022_64"
setx QWT_ROOT   "C:\source_files\qwt-6.3.0"
```

# Dependencies

## Qt6
I am using the official Windows installer and select the MSVC version.
Also, the installation script in CMake uses the included windeployqt from there to create a clean package with all (Qt6) dependencies.

## libzip
Used for zipping backups. Downloaded from Vcpkg.

## supernovas
Used for all astrometric calculations (transit times, Moon positions, Sky plot positions etc.). ~~Download from Vcpkg.~~
Currently included from git repo to be able to use latest version with some fixes. Could be used via Vcpkg after repo is updated there. 
It's C package so need to wrap the include in `extern "C"`.

## OpenXLSX
Used for Excel export. Download from Vcpkg.

## Qwt
Used for the polar plot (Qt6 internal one does not directly support custom text labels - and various recommended workarounds I just could not get working on a polar plot )
~~Download from Vcpkg.~~

Building qwt with vcpkg is pain. It pulls the whole Msys2 / Qt6 and rebuilds it. Plus builds just broke after latest MSVC update.
So now I'm building it per Qwt Windows install instructions from source zip (using qmake / nmake) and just link to it in Cmake.
Point CMake at that build with environment variable mentioned above.

# Building deployment package
Build the **Release** configuration and install it to the default `deploy` folder:

`cmake --preset release-msvc`
`cmake --build --preset release-msvc`
`cmake --install build/release-msvc`

The install step copies the executable and linked runtime dependencies, then runs Qt6 deployment for Qt libraries, plugins, and compiler runtime files.

# Static companion website (WebObsLogView)

By default CMake looks for the `WebObsLogView` repository next to this repository (`../WebObsLogView`).
Point CMake at a different checkout with `-DWEBOBSLOG_DIR=/path/to/WebObsLogView` if needed; if it is
not found, the build still succeeds with a CMake warning and just skips the website files.

Only the deployable website files are included (`index.html`, `favicon.svg`, `settings.json`, `css/`,
`js/`, `vendor/`). The sample `data/observations.db`, tests, docs, and scripts are excluded.

- **Development builds:** every build syncs the latest website files into `website/` next to the built
  `MonoObsLog.exe` (via the `sync_website` target). Editing a website file and rebuilding is enough — no
  CMake reconfigure or C++ relink is required.
- **Deployment:** `cmake --install` copies the same files from `WEBOBSLOG_DIR` into `bin/website/` inside
  the install prefix (e.g. `deploy/bin/website/`), next to the installed executable.

In both cases the application can find the website at
`QCoreApplication::applicationDirPath() + "/website"`. Note that browsers block `fetch()` on `file://`
pages, so previewing locally requires serving that folder over HTTP (or opening the deployed URL).

