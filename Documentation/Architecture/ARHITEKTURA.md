# Arhitektura

```mermaid
flowchart LR
  IN[Ulaz] --> SF[Spectral Freeze] --> SUM((+)) --> G[Graf rutiranja: pet slotova] --> M[Dry/Wet, širina] --> S[Zaštita] --> OUT[Izlaz]
  G -.globalna petlja.-> SUM
  MOD[Motion, Time Designer, Evolution] -.parametri.-> G
```

| Sloj | Folder | Zavisi od |
|---|---|---|
| DSP moduli | `Source/PhaseMatrix`, `Resonator`, ... | C++17 |
| Rutiranje | `Source/Routing` | DSP moduli |
| Kompletan procesor | `Source/Engine` | sve gore |
| Parametri | `Source/Parameters` | C++17 |
| Plugin | `Source/Plugin` | JUCE |
| Preseti | `Source/Presets` | fabrički: C++17; korisnički: JUCE |
| Interfejs | `Source/GUI` | JUCE |

## Parametri
Svi parametri su u jednoj tabeli, `ParamList.inc`. Iz nje nastaju host parametri, skale, tekst i modulacijska odredišta. **Novi parametar se dodaje na kraj**, jer redoslijed određuje automatizaciju.

## Kontrolni takt
Oko 0,7 ms (32, 64 ili 128 uzoraka, zavisno od frekvencije uzorkovanja). U svakom taktu, tim redom:

1. vrijednost sa panela
2. Motion Recorder (zamjenjuje)
3. Time Designer (zamjenjuje)
4. Evolution (dodaje)
5. modulacijska matrica (dodaje)
6. ograničenje i ublažavanje od 5 ms

Rezultat ne zavisi od veličine bafera u hostu.

## Niti
| Smjer | Način |
|---|---|
| Parametri ka audio niti | atomske vrijednosti |
| Krive, snimljeni pokreti, freeze | `Mailbox`, trostruki bafer bez zaključavanja |
| Audio ka interfejsu | `Telemetry`, atomske vrijednosti |

Audio nit ne alocira memoriju i ne zaključava. Test to provjerava brojanjem alokacija.

## Novi modul
Dodati vrijednost u `Module`, instancu u `RoutingEngine` i granu u `run()`. Graf, poravnanje kašnjenja i crtež toka signala rade sami.

## Kašnjenje
Konstantno je u svim režimima i rutiranjima: 0, 126 ili 138 uzoraka za 1x, 2x i 4x oversampling. Paralelne grane su međusobno poravnate.

## Ograničenja
- Svaki modul postoji jednom u grafu.
- Spectral Freeze ne čuva snimljeni zvuk u presetu.
- Motion Recorder: četiri parametra, 60 sekundi, 50 vrijednosti u sekundi.
