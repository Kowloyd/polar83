# Testiranje

```
ctest --test-dir build -C Release --output-on-failure
```

| Program | Šta provjerava |
|---|---|
| `polar83_original` | PH-830: odziv prema šemi, LFO, trigger, rezonanca |
| `polar83_modules` | svaki modul, poklapanje sa teorijom, aliasing, veličine bafera, klikovi, bypass |
| `polar83_stability` | 240 nasumičnih podešavanja na 6 frekvencija uzorkovanja, maksimalne povratne sprege, dug rad |
| `polar83_presets` | renderuje svih 34 preseta i pet namjena iz specifikacije |
| `polar83_integration` | parametri, čuvanje stanja, preseti, MIDI, transport, mono/stereo, alokacije, interfejs |

Dug test: `polar83_stability 30` obrađuje 30 minuta zvuka.
Slike interfejsa: `polar83_integration folder`.

## Izmjereno
30 minuta, svi moduli, 48 kHz, jedno jezgro radnog servera: 8,2 % realnog vremena, najsporiji blok od 512 uzoraka 4,9 ms od raspoloživih 10,7 ms, nema DC pomaka ni promjene nivoa. Brojke na drugom računaru biće drugačije.

## GitHub Actions
Windows x64: svi testovi i `pluginval` sa strogošću 10. Windows ARM64: svi testovi. DSP jezgro je lokalno prošlo i sa ASan i UBSan provjerom.

## Nije testirano
- rad u DAW-u (Logic, Reaper, Live, Cubase, Studio One)
- macOS i `auval`
- slušni test i poređenje sa stvarnim uređajem
