# SYRA — Phunkshunz AUDIO / MASKINHALLEN SPECIALUTGÅVA

Acidmaskin: 303-kärna med diodstegsfilter, sex egna filter, inbyggd 16-stegs sekvenserare, makron och pH-ratten **SYRAHALT**. Specialutgåva: egen giftgrön panel där accentfärgen följer pH-ratten som ett pH-papper.

VST3 + AU (Mac, Universal), VST3 (Windows), VST3 + LV2 (Linux). Byggs i GitHub Actions — zip-filerna ligger som artefakter under **Actions → senaste körningen** (inga publika releaser, SYRA säljs via Payhip).

## Nytt i SYRA 2.0
- **DJÄVUL** (Devil Fish-moddarna): FILTER-FM (ljudet modulerar sitt eget filter i ljudtakt), ACC-SVEP (hur fort accenterna laddar filtret), MUFFLER (mjuk klippning efter VCA:n) och VCA-DECAY (korta, plockiga toner).
- **GRUND**: ett eget sub-baslager efter disten (sinus/triangel/rund fyrkant, längd, knäpp, värme, 0/-1/-2 oktaver).
- **LÅS** per steg: slump, MUTERA, KNUFF, RENSA och VÄVENs mutation rör inte låsta steg.
- **MIDI UT**: sekvenserarens toner ut som MIDI (SÅR kanal 1, BETSEL 2, LAKE 3). **DRA UT MIDI**: dra mönstret som en MIDI-fil till värden.
- **30 nya ljud** i bankerna DJÄVULSFISK, GRUNDBAS och SKRIKSYRA (150 totalt).
- **Licenslås** som i de andra maskinerna (egen nyckel eller bundle-nyckel).
- Alla nya rattar i vila = exakt samma ljud som SYRA 1.9 (testat sampel för sampel på alla 120 gamla ljud).

## Innehåll
- `Source/dsp/` — ljudmotorn, ramverksfri C++17
  - `SyraFilters.h` — **DIOD** (303), **ETSA**, **FRÄTA**, **KORROSION**, **RÖTA**, **LUT**, **OXID**
  - `SyraFX.h` — PEDALDIST, DUBDELAY, RUM, decimering (4x översampling)
  - `SyraEngine.h` — rösten: accent + wow, slide, sub, dubbla röster, SYRAHALT
  - `SyraPattern.h` — 303-mönster, slump i stil, sekvenserarklocka (värdsynk, swing, gate, slide)
  - `SyraPresets.h` — makron (SQUELCH, DUBB, BRÄNN) och 120 fabrikspresets i 12 banker
- `Source/PluginProcessor.*` — JUCE-pluginet: parametrar, MIDI, sekvenserare, presets, egna presets (`.syra`, delat MASKINHALLEN-format)
- `Source/PluginEditor.*` — panelen: skop, pH-remsa, makron, filterbrickor, stegsekvenserare, KAST/KNUFF, tärningar, SV|EN
- `tests/engine_test.cpp` — körs i Actions före paketering
- `tools/` — WAV-renderare för att lyssna utan DAW (`-DSYRA_TOOLS=ON`)

## Bygga lokalt
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Launch Control (STYRET)

Koppla in din Novation Launch Control (eller XL) med USB. Klart: ingen MIDI-routing och ingen mappning. Den MASKINHALLEN-maskin du senast öppnade eller klickade i styrs, och det står LAUNCH CONTROL uppe i panelen.

| | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Övre rattar | CUTOFF | RESO | ENV | DECAY | ACCENT | DRIV | SYRAHALT | SQUELCH |
| Nedre rattar | PEDALDIST | DUBDELAY | ÅTERKOPPLING | RUM | SLIDE | WOW | BRÄNN | DUBB |
| Pads | MUTERA | VÄNSTER | HÖGER | NYA SLINGOR | BETSEL på/av | LAKE på/av | DUBBLA RÖSTER | SEKVENSERARE på/av |

XL: tredje rattraden och faders = FLÄTA, SMITTA, UPPLÖSNING, MUTATION, MINNE, SUB, DETUNE, GATE.
Rattarna plockar upp: en ratt gör inget förrän den passerar värdet i SYRA, så inget hoppar. Använd fabriksmall 1 (håll FACTORY och tryck pad 1).
