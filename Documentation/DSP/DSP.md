# DSP

## All-pass kao rotacija
Svaki novi all-pass stepen je normalizovana ljestvičasta struktura:

`y = k x + c s`, `s' = c x - k s`, `k² + c² = 1`

To je rotacija para (signal, stanje), pa je ukupna energija ista za **bilo koji** niz koeficijenata. Zato mreža ostaje stabilna i pri modulaciji audio brzinom. Između taktova koeficijenti idu tetivom kruga, a tetiva je uvijek unutar kruga.

## Phase Matrix
Četiri linije (A, B lijevo; C, D desno) sa do 12 stepena. Povratna matrica je pojačanje (najviše 0,98) puta ortogonalna ili kontraktivna matrica. Filteri i interpolacija kašnjenja u petlji imaju pojačanje do 1. `PhaseMatrix::response()` računa teorijski odziv; isti račun crta krivu u interfejsu, a test ga poredi sa stvarnim izlazom.

## Phase Distortion
Osam rotacija čiji ugao prati sam signal (Warp, Fold, Asymmetry) i oscilator do 2 kHz. Mijenja se samo faza, pa nema klipovanja. Nove komponente nastaju audio brzinom i zato modul radi sa oversamplingom.

## Resonator
Mod je opadajuća rotacija. Mode Feedback radi dvije stvari koje ne mogu stvoriti energiju: produžava decay i razmjenjuje energiju između susjednih modova. Razmjena gura energiju ka višim modovima, kao kod gonga. Poseban sklop drži glasnoću blizu ulazne na dugim tonovima, a repove ne dira.

## Freeze
- **Phase Freeze** pamti 13 brojeva koji opisuju mrežu i pokreće drugu mrežu paralelno sa živom.
- **Spectral Freeze** pamti amplitudni spektar (4096 tačaka) i sintetiše ga sa novim fazama. Spektar se čuva u presetu zajedno sa frekvencijom uzorkovanja i preračunava kada je ona drugačija.

## Globalna petlja
Regulator mjeri pojačanje modula i smanjuje povratnu spregu kada moduli pojačavaju. Uz to ide mekano ograničenje.

## Izlazna zaštita
`Off`, `Soft` (mekano savijanje iznad 0,8) i `Limiter` (granica 0,97, bez kašnjenja). Ispod granice limiter ne mijenja signal. NaN provjera radi uvijek.

## Evolution
Pomjera 20 odabranih parametara unutar ograničenih opsega oko vrijednosti sa panela. Complexity otvara listu od važnijih ka manje važnim, Stability vraća ka početku, Harmonicity zaokružuje frekvenciju rezonatora na čiste intervale.
