This is mainly so I remember myself how to build Qwt e.g. in case of new Qt version

- Open Qt command prompt
- run `vcvarsall.bat` - this can be found in Visual Studio install dir under `/VC/Auxiliary/Build/vcvarsall.bat`. It takes a parameter `x86_amd64`
- run `qmake qwt.pro`
- `set CL=/MP` - for much faster compiling
- run `nmake`
- wait ...