# POLAR 83: Experimental Phase Laboratory

Audio efekat za eksperimentalni zvučni dizajn: VST3, AU i Standalone. Prenosivo C++17 jezgro i JUCE 8 interfejs. Nastao iz projekta [ph830](https://github.com/Kowloyd/ph830), čije vintage jezgro koristi bez izmjena.

![Matrix](Documentation/gui_matrix.jpg)

## Status

| Šta | Stanje |
|---|---|
| Kompajliranje i svi automatski testovi | Prošlo na Linuxu (GCC); izvorni kod provjeren i Clangom |
| 30 minuta neprekidnog rada, svi moduli uključeni | Prošlo |
| Windows x64 | Kompajliran, testovi i pluginval (nivo 10) prošli; ima installer |
| Windows ARM64 | Kompajliran i testovi prošli |
| Provjera memorije (ASan, UBSan) | Prošla za DSP jezgro |
| macOS Universal, AU | **Još nije kompajliran**; pokreće se ručno u Actions |
| Rad u pravom DAW-u, slušni test | **Još nije urađen** |

## Tri režima

- **Vintage**: samo originalni PH-830. Modulacija i eksperimentalni moduli su isključeni.
- **Hybrid**: PH-830 je uvijek prvi, iza njega idu ostali moduli.
- **Experimental**: slobodan redoslijed pet modula, pet načina rutiranja, globalna povratna petlja.

## Moduli

| Modul | Opis |
|---|---|
| PH-830 | Osam all-pass stepena po kanalu, prema originalnoj šemi |
| Phase Matrix | Četiri fazne linije u 4x4 matrici povratnih sprega, šest konfiguracija |
| Phase Distortion | Fazna modulacija audio brzinom; mijenja spektar bez klipovanja |
| Resonator | 32 moda po kanalu, šest modela, decay do 60 s |
| Phase Freeze | Pamti faznu mrežu i miješa je sa živom |
| Spectral Freeze | Pamti i produžava zvuk; zamrznuti zvuk se čuva u presetu |
| Spatial Phase | Rotacija, širina, dekorelacija, mono bas |
| Motion | 4 LFO-a, envelope, transient, 16 koraka, Motion Recorder, 16 modulacijskih veza |
| Time Designer | 8 krivih, 1 do 120 s, 7 tipova krive, 6 režima |
| Phase Evolution | Kontrolisana generativna promjena; isti seed daje isti tok |

34 fabrička preseta u deset kategorija. Korisnički preseti su u `Documents/POLAR 83/Presets`.

## Instalacija na Windowsu

Actions, najnoviji uspješan Build, zatim jedan od paketa:
- `POLAR83-Windows-x64-Setup`: installer za VST3 i Standalone
- `POLAR83-Windows-x64` ili `POLAR83-Windows-ARM64`: fajlovi za ručno kopiranje

Installer nije digitalno potpisan, pa Windows SmartScreen može prikazati upozorenje.

## Audio demo

Jedanaest primjera u [Documentation/Demo](Documentation/Demo): prvo suvi zvuk, pa isti zvuk kroz plugin. Pravi ih `Tools/RenderDemo.cpp`.

## Brzi početak

1. Na stranici PRESETS učitaj `Struck Cathedral` i pusti jedan kratak udarac.
2. Na stranici TIME DESIGNER mijenjaj krive.
3. Desni klik na knob: **Modulate with** dodaje modulaciju.
4. Dupli klik na knob vraća početnu vrijednost.

## Build

Potrebno: CMake 3.22+, Visual Studio 2022 ili Xcode 14+. JUCE 8.0.4 se preuzima sam.

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Detalji: [uputstvo za build](Documentation/BuildInstructions/BUILD.md), [arhitektura](Documentation/Architecture/ARHITEKTURA.md), [DSP](Documentation/DSP/DSP.md), [testiranje](Documentation/Testing/TESTIRANJE.md), [originalni uređaj](Documentation/OriginalHardware/ANALIZA_KOLA.md).

## Prije objavljivanja

- JUCE ima vlastitu licencu (AGPLv3 ili komercijalna).
- "Roland" i "PH-830" su tuđe oznake. "PH-830" se pojavljuje u interfejsu kao naziv modula; za prodaju ga treba preimenovati ili provjeriti.
- `COMPANY_NAME`, `BUNDLE_ID` i `PLUGIN_MANUFACTURER_CODE` u `CMakeLists.txt` zamijeni svojim podacima.
- macOS verzija traži potpisivanje i notarizaciju.
