# SYRA 3: plan

Mål: den ultimata acidmaskinen för techno. Allt som de stora 303-pluginen kan, och lite mer.
Byggs i 6 steg, ett steg per chatt. Bocka av här när ett steg är klart.

## Vad de andra har, och vad SYRA 3 får

| Funktion | Finns hos | SYRA 2 | SYRA 3 |
|---|---|---|---|
| Äkta 303-krets (filter, ENV MOD, accent, VCA) | alla | delvis | **Steg 1**: ny kärna |
| Flera motorer att byta mellan | ABL3 (3 st) | nej | **Steg 1**: MOTOR = ÄKTA / SYRA 2 / DJÄVUL |
| Kalibrering / dolda trimmar | Phoscyon 2 (9 st), Roland (VCF TRIM, CONDITION), Acid V (dold panel) | ANALOG, ÅLDER | **Steg 1**: KALIBRERING (ca 9 trimmar) |
| Trasiga accenter/slides | ABL3 | nej | **Steg 1**: TRASIG |
| Vibrato upp till ljud-FM | Acid V, Phoscyon 2 | nej | **Steg 1**: VIBRATO |
| Sub-oscillator | Acid V | ja + GRUND | behålls |
| Polymeter, upp till 64 steg | Acid V | nej | **Steg 2** (per spår: ton/accent/slide) |
| Steglängd 1/8T, 1/16T, 1/16, 1/32 | Roland | nej | **Steg 2** |
| Spelriktning fram/bak/pendel/invert/slump | Roland | nej | **Steg 2** |
| 8 varianter per mönster / mönsterplatser | Roland (8), Phoscyon (48 platser) | nej | **Steg 2**: A–H, byts med MIDI-tangent |
| Skalor + "förvandla" mönster | Acid V, Roland | 5 skalor, MUTERA/KNUFF | **Steg 2**: fler skalor |
| Flytta mönster åt 4 håll | Acid V | nej | **Steg 2** |
| MPC-shuffle | ABL3 | swing | **Steg 2** |
| Arpeggiator | Phoscyon 2, Acid V | nej | **Steg 2** |
| Sannolikhet, ratchets, mikrotiming, steglås av cutoff | (ingen fullt ut) | LÅS | **Steg 2**: lite mer |
| Modulatorer (LFO / ritade kurvor) | Acid V (3 st) | nej | **Steg 3**: 3 st + SVEP + PUMP |
| Distmodeller | Phoscyon 2 (19), Acid V (14), Roland (6) | 1 | **Steg 4**: ca 12 egna |
| Kompressor före/efter dist | Phoscyon 2, Roland | nej | **Steg 4** |
| Omflyttbara effektplatser | Phoscyon 2 (5), Acid V (4 av 17) | fast ordning | **Steg 4**: 5 platser |
| Chorus, flanger, fas, EQ, limiter | Phoscyon 2, Roland, Acid V | nej | **Steg 4** |
| Ljud och mönster | Phoscyon 2 (800+), Acid V (150 + 350) | 150 | **Steg 5**: 200 ljud + 400 mönster |
| Dra mönster till DAW som MIDI | Roland, Acid V, Phoscyon 2 | ja | behålls |
| Fristående app | Acid V | nej | **Steg 6** |
| CLAP med färdiga rattsidor | ingen | nej | **Steg 6** |
| Tre slingor som flätas ihop (VÄVEN) | ingen | ja | behålls |
| SYRAHALT pH-ratt | ingen | ja | behålls |

## Steg
- [x] **1. Motorn:** ny äkta 303-kärna, MOTOR-väljare (gamla motorn finns kvar som "SYRA 2"), KALIBRERING, VIBRATO, TRASIG. Testas med ljudfiler.
  - Klart 2026-11-27. Motorn: `Source/dsp/SyraAkta.h` + `processAkta` i `SyraEngine.h`. Lyssningsfiler: `tools/render_akta.cpp`.
  - Uppmätt: accenter i rad blir ljusare med hög resonans (721 -> 1397 Hz) och ligger platt med låg; accenter med låg resonans är nästan dubbelt så starka.
  - ÄKTA självsvänger inte (som originalet), DJÄVUL gör det med resonansen i botten.
  - Nya rattar finns som parametrar (automation, Bitwig) men har ingen plats i panelen än: det görs i steg 6.
  - Inte byggt i JUCE här (ingen JUCE offline): första riktiga bygget sker i Actions.
- [x] **2. Sekvenseraren:** polymeter, steglängder, spelriktningar, A–H, sannolikhet, ratchets, mikrotiming, steglås, shuffle, flytta, arpeggiator, skalor.
  - Klart 2026-11-27. `SeqOptions` + utökad `SeqClock` i `SyraPattern.h`; standardvärden = exakt som SYRA 2.
  - Per steg: SANNOLIKHET, RATCHET 1-4, DRA 0-75 %, CUTOFF-LÅS (sparas bakåtkompatibelt i mönstersträngen).
  - Globalt: STEG (1/8, 1/8T, 1/16, 1/16T, 1/32), RIKTNING (fram, bak, pendel, slump, spegel), ACCENT-/SLIDELÄNGD (polymeter),
    SANNOLIKHET, ARP (upp, ner, upp/ner, slump, som spelat, 1-3 okt), VARIANT A-H (C0-G0 byter), KEDJA 1-8 (upp till 128 steg).
  - Shuffle: den befintliga swingen är redan MPC-stil (50-75 %). Fem nya skalor. FLYTTA (transponera), SPEGLA, SKIFTA.
  - Per-steg-fälten och flytta/spegla får knappar i panelen i steg 6.
- [x] **3. Modulation:** 3 modulatorer, SVEP (öppnar filtret över 8/16/32 takter), PUMP (sidechain i takt).
  - Klart 2026-11-27. `Source/dsp/SyraMod.h`. 7 former (sinus, triangel, såg upp/ner, fyrkant, slump, mjuk slump),
    takt 1/16 till 16 takter eller FRI (0,05-20 Hz), 12 mål (cutoff, reso, env mod, decay, accent, drive, tonhöjd, dist, delay, syrahalt, volym, vibrato).
  - SVEP: upp, upp/ner, trappa över 8/16/32 takter, följer låtens position. PUMP: 1/4, 1/8, 1/2 med release, på hela maskinen.
  - Modulatorerna styr huvudrösten (SÅR); PUMP tar allt.
- [x] **4. Effekter:** ca 12 distmodeller, kompressor före/efter, 5 omflyttbara platser.
  - Klart 2026-11-27. `Source/dsp/SyraFX3.h`. Dist: PEDAL, KISEL, GERMANIUM, RÖR, OVERDRIVE, OP-KLIPP, FUZZ, MIXERBORD, BAND, VIKARE, KROSS, LIKRIKTARE
    (nivåerna uppmätta och utjämnade inom 1 dB). KOMP enratt, före eller efter disten.
  - 5 platser i valfri ordning: CHORUS, FLANGER, FAS, DELAY, RUM, EQ (3 band ±12 dB), LIMIT. Standard: DELAY, RUM, CHORUS, FAS, EQ (= samma ljud som innan).
  - Gäller ÄKTA och DJÄVUL; SYRA 2 har kvar sin gamla kedja.
- [x] **5. Presets:** 200 ljud + 400 mönster, inga riktiga label- eller artistnamn.
  - Klart 2026-11-27. 210 ljud: de 150 gamla (spelar nu på ÄKTA, DJÄVULSFISK på DJÄVUL) + 6 nya banker à 10:
    ÄKTA KRETS, MASKINPARK (kalibrering/ålder), POLYRYTM (polymeter, ratchets, sannolikhet), PUMPHALL (SVEP + PUMP),
    DISTVERKSTAD (en distmodell per ljud), RÖRELSE (modulatorer + fas/flanger/chorus).
  - Ljuden bär nu med sig sekvenserarens inställningar och modulationen.
  - Mönsterbibliotek (400 separata mönster) parkerat: kräver en bläddrare i panelen. Tärningarna + A-H täcker det tills vidare.
- [x] **6. Panel och bygge:** kompakt panel med 303-raden först, CLAP + rattsidor för Bitwig/Launch Control, fristående app, bygge i Actions.
  - Klart 2026-11-27 (kod). Panelen: fyra nya flikar i nedre kortet (SEKV+, MOTOR, MOD, FX), samma fönsterstorlek.
    SEKV+ har ett stapelspår för värden per steg (sannolikhet, ratchet, dra, cutoff-lås; dubbelklick återställer) och FLYTTA/SPEGLA.
  - CLAP via clap-juce-extensions (stäng av med -DSYRA_CLAP=OFF om det krånglar), fristående app på Mac/Windows.
    Installationsskripten lägger CLAP på rätt ställe. Motortestet flyttat till Linux-jobbet (billigast).
  - **Inte gjort än:** CLAP-rattsidor (remote controls) - API:t i clap-juce-extensions behöver kollas mot källkoden först.
    Föreslagna sidor: 1 LJUD (cutoff, reso, env mod, decay, accent, wow, drive, syrahalt), 2 RÖRELSE (svep, pump, mod 1-3 mängd, vib djup, trasig, slide),
    3 EFFEKTER (dist, distgrad, komp, delay, rum, fas mix, chorus mix, nivå).
  - **Inte byggt i JUCE här** (ingen JUCE offline). Första riktiga bygget sker i Actions: titta efter kompileringsfel där.

Parkerat: import av TD-3/TB-03-mönster, mönster från ljudfil, mikrotonal stämning (MTS-ESP).
