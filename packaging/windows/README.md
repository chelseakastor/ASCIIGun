# ASCIIGun on Windows x64

Extract the entire ZIP and run ASCIIGun.exe. Keep the DLLs and subdirectories next to it. The unsigned portable build includes Qt 6.12.1 and DejaVu Sans Mono Regular and Bold. No separate Qt installation is required. Language and resolution are saved in the user profile.

Распакуй весь ZIP и запусти ASCIIGun.exe. Оставь рядом все DLL и папки. Устанавливать Qt отдельно не нужно. Переключатель RU / EN находится на верхней панели.

## Build from source

Use the Qt 6 MinGW 64-bit command prompt from the repository root. The release was cross-compiled with MinGW-w64 GCC 16.2.0 and Qt 6.12.1.

```bat
mkdir build
cd build
qmake ..\ASCIIGun.pro
mingw32-make -j4 release
windeployqt --release --compiler-runtime --include-plugins qjpeg,qsvg,qsvgicon,qoffscreen,qwebp release\ASCIIGun.exe
```

Include the platform plugins, image formats, icon engine, Russian Qt translation and runtime libraries. Keep the application LICENSE, NOTICE, font license and the relevant dependency notices with the distribution. See [third-party notices](THIRD-PARTY.txt) for the versions and sources used in the published ZIP.
