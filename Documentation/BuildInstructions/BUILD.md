# Build

## Windows (Visual Studio 2022, C++ desktop)
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
Kopirati `build/POLAR83_artefacts/Release/VST3/POLAR 83.vst3` u `C:\Program Files\Common Files\VST3`.
ARM64: `-A ARM64`. Runtime je ugrađen, pa Visual C++ Redistributable nije potreban.
Installer: Inno Setup 6 i `Packaging/windows.iss`.

## macOS (Xcode 14+)
```
cmake -S . -B build -G Xcode
cmake --build build --config Release
```
Podrazumijevano Universal. Samo Intel: `-DCMAKE_OSX_ARCHITECTURES=x86_64`. Samo Apple Silicon: `arm64`.
- VST3 ide u `~/Library/Audio/Plug-Ins/VST3`
- AU ide u `~/Library/Audio/Plug-Ins/Components`

## Opcije
| Opcija | Značenje |
|---|---|
| `POLAR83_BUILD_PLUGIN=OFF` | samo jezgro i testovi, bez JUCE-a |
| `POLAR83_BUILD_TESTS=OFF` | bez testova |
| `POLAR83_BUILD_DEMO=ON` | program koji renderuje audio demo |
| `POLAR83_JUCE_PATH=/putanja` | lokalna kopija JUCE 8.0.4 |

## GitHub Actions
- Slanje na `main`: test jezgra na Linuxu, Windows x64 sa installerom i Windows ARM64.
- macOS se **ne pokreće sam** na `main`: Actions, Build, Run workflow, označiti macOS.
- Oznaka `v1.0.0`: Windows i macOS paketi idu u nacrt GitHub Release-a.
