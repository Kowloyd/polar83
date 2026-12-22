> Preuzeto iz projekta ph830. Jezgro u `Source/OriginalPH830` je isto. U POLAR 83 nisu na panelu: EXT CV ulazi (zamjenjuje ih modulacijska matrica) i REMOTE pedala.

# Faza 1: analiza dokumentacije, Roland PH-830

Izvori: servisne bilješke (novembar 1978, 7 strana, oznaka "PROVISIONAL"), šema 354-034 i fotografija prednje ploče.

Oznake pouzdanosti:
- **A** – pročitano iz originalne dokumentacije
- **B** – inženjersko tumačenje (izvedeno, prilagođeno mjerenju ili teško čitljiva vrijednost)
- **C** – odluka digitalne implementacije

Oznake komponenti su za lijevi kanal (ploča ET-36). Desni kanal (ET-37) ima isto kolo.

## Tok signala

```mermaid
flowchart LR
  IN[Input] --> SW6[Input level<br/>-20 / 0 / +20] --> A1[Ulazni pojačavač]
  A1 -->|dry| MIX[Mikser]
  A1 -->|68k| SUM[IC201 sabirač]
  SUM --> AP["8 all-pass stepena<br/>IC202-IC205"]
  AP --> C230[C230] -->|wet| MIX
  C230 --> RES[Resonance 10k] --> LP[39k / 470p / 27k] --> SUM
  MIX --> OUT[Output level 0 / -20] --> O[Output]
  LFO[LFO] --> CVB[EXT CV BOTH] --> CVL[EXT CV LEFT] --> INT[Intensity] --> SUMCV[IC6 + Shift Frequency]
  SUMCV --> EXP["Q213-Q216<br/>4 LED"] -.svjetlo.-> AP
```

Desni kanal prima LFO kroz EXT CV BOTH i EXT CV RIGHT, zatim kroz inverter (IC6). Između audio kanala nema nikakve veze, pa je nema ni u kodu (A).

## Blokovi

### 1. Input level (SW6, Q201–Q207)
- **Oznake su nominalni nivo izvora, a ne pojačanje (A, iz ožičenja prekidača).** Položaj -20 dB vodi na 5,6k ulaz pojačavača sa 56k u povratnoj sprezi: **+20 dB pojačanja**. Položaj +20 dB vodi na djelitelj 47k/5,6k: **-20,2 dB**.
- Razvojni prompt navodi "+20 / 0 / -20 dB" bez smjera. Kod slijedi šemu.
- Nelinearnost: ograničenje izlaza na oko ±13 V (B). Ispod 85 % tog nivoa kolo je linearno.

### 2. Fazni stepeni (IC202–IC205)
- Osam jednakih stepena: 10k/10k na invertujućem ulazu, 0,01 µF i LDR paralelno sa 560k na neinvertujućem (A).
- Prenosna funkcija: `H(s) = (s - w) / (s + w)`, `w = 1 / (C * (R_LDR || 560k))`.
- **Podešavanje 3-2 potvrđuje: pri 1 kHz svaki par stepena okreće fazu za 180°, dakle 90° po stepenu. Stepeni nisu razmaknuti po frekvenciji (A).**
- 560k daje donju granicu 28,4 Hz, u skladu sa oznakom 30 Hz na ploči.
- Ukupno okretanje je 1440°, pa nastaju četiri useka: na 0,199 / 0,668 / 1,497 / 5,027 puta podešena frekvencija.

### 3. Resonance (VR201, IC201)
- Signal poslije C230 ide na potenciometar 10k, pa kroz 39k i 27k sa 470 pF prema masi (A).
- Povratna sprega je pozitivna. Najveće pojačanje petlje je 47/66 = **0,712**, zato original ne može da samoosciluje. To objašnjava opis "intense but controlled".
- NF filter u petlji: 21,2 kHz.

### 4. Mikser i uključivanje faze (SW5, PH205, PH206)
- PHASE SHIFT: dry 0,701, wet 0,691 × 0,940 = 0,649. Skoro jednak odnos daje useke od oko -25 dB.
- NORMAL: samo dry, pojačanje 1.
- PH205 i PH206 su optički prekidači, pa je prelaz bez klika.
- **R231 je na skenu nejasan.** Uzeto je 47k (B), jer bi 4,7k spustilo wet na 0,287 i usjeke na samo oko 7,5 dB.

### 5. LDR i upravljački napon (Q213–Q216, PH201–PH204)
- Svaki LED osvjetljava dva LDR-a. Struju LED-a daje jedna polovina PNP diferencijalnog para, pa je zavisnost eksponencijalna i zasićuje se na vrhu (A).
- Primijenjen je zakon `R ~ I^-gama`. Tri konstante su prilagođene podjelama na skali SHIFT FREQUENCY, sa fotografije (B). Srednje odstupanje je 0,09 oktave. Gama = 2,29 je zbirni eksponent za LED i LDR, a ne podatak proizvođača.
- Krajevi modela: 29,5 Hz i 10,05 kHz.
- Odnos dugmeta i CV-a izveden je iz otpornika oko IC6. Pri punom INTENSITY daje oko 1,2 oktave po voltu oko 1 kHz, blizu tvrdnje "1V/oct".
- **Vremenski odziv LDR-a nije naveden u dokumentaciji.** Uzeto je 6 ms pri osvjetljavanju i 18 ms pri zatamnjenju, sporije pri slabom svjetlu (B). Pri 10 Hz se zato opseg preleta sužava.

### 6. LFO (IC7, IC8, IC9)
- Integrator i Schmittov okidač. Provjera očitanih vrijednosti (C43 = 0,22 µF, R129 = 270k, R128 = 150 Ω, 27k/12k):

| Veličina | Izračunato | Uputstvo |
|---|---|---|
| Najveća brzina | 9,5 Hz | 10 Hz (90–110 ms) |
| Najmanja brzina | 0,0142 Hz | 0,016 Hz |
| Test 2-1, kratko spojen R129 | 39 ms | 35–40 ms |
| Trougao | 11,6 Vpp | 10 Vpp ±1 V (traženo uputstvom) |

- **Sinus** nastaje iz trougla diodnim ograničavačem (D7, D8) i zato nije savršen. R142 je pročitan kao 1,5k (B). C44 daje NF filter 34 Hz.
- **Testera** nastaje obrtanjem pojačanja IC9 (Q21) i raste jednom po ciklusu. C45 zaobljava ivicu (159 Hz).

### 7. Trigger (Q18)
- FET kratko spaja C43. **Trougao se vraća na 0 V, a ne na početak ciklusa, i nastavlja u smjeru u kom je već išao**, jer se komparator ne resetuje (B, iz topologije).
- Pražnjenje ide kroz 4,7k, oko 1 ms. Dužina impulsa kojim Q18 drži nulu zavisi od pobude i nije modelovana.

### 8. EXT CV, inverter i remote
- Utičnica BOTH zamjenjuje LFO na oba kanala. LEFT i RIGHT zamjenjuju izvor samo na svom kanalu (A, prekidni kontakti).
- Inverter djeluje i na vanjski CV desnog kanala (A).
- **"Left / Both / Right" bira kanal na koji djeluje REMOTE pedala. To nije režim obrade.** Bez pedale je faza aktivna na kanalima čiji je prekidač na PHASE SHIFT (A/B).

### 9. LED indikatori (BLOCK 2)
- Mjere signal poslije miksera, prije izlaznog prekidača (A). Prag crvene je oko 12,7 V (B). Prag zelene je izbor (C).

### 10. Nije modelovano
- Napajanje PS-39 i relej RL1, koji utišava izlaz pri uključenju. Ne utiču na zvuk u radu.

## Neslaganja i nejasna mjesta

| Mjesto | Problem | Postupak |
|---|---|---|
| Napon na TP-6 | Uputstvo traži -1,4 V, šema na istoj liniji piše -0,79 V | Ne utiče: model je kalibrisan na 1 kHz |
| INTENSITY i RESONANCE | Lista dijelova, šema i raspored ploča ne slažu se oko 10k/100k | INTENSITY bez uticaja na model; za RESONANCE uzeto 10k |
| R231, R142, R279 | Razmazano na skenu | Vidi gore |
| R303 / R118 | Različito izgledaju lijevo i desno | Razlika u CV odnosu je ispod 5 % |
| Izlazni atenuator | Nominalno -20 dB | Uzeto tačno 0,1 |
| Skala na fotografiji | Niska rezolucija, 40/60/6k/8k teško čitljivi | Potvrditi sa oštrijom fotografijom |

## Preciznost i oversampling
- Obrada je 64-bitna. Nelinearnost djeluje samo blizu naponskog ograničenja.
- Veći dio koristi od oversamplinga je tačnija faza na visokim frekvencijama. Pri 44,1 kHz najveće odstupanje odziva od analognog modela u kontrolnim tačkama iznosi 0,197 (1x), 0,051 (2x) i 0,012 (4x), linearno pojačanje, puna rezonanca.
- Ove brojke su iz simulacije. Nema mjerenja originalnog uređaja, pa se ne tvrdi da je replika identična.
