# SYRA — Phunkshunz AUDIO / MASKINHALLEN SPECIALUTGÅVA

Acidmaskin: 303-kärna med diodstegsfilter, sex egna filter, inbyggd 16-stegs sekvenserare, makron och pH-ratten **SYRAHALT**. Specialutgåva: egen giftgrön panel där accentfärgen följer pH-ratten som ett pH-papper.

VST3 + AU (Mac, Universal), VST3 (Windows), VST3 + LV2 (Linux). Byggs i GitHub Actions — zip-filerna ligger som artefakter under **Actions → senaste körningen** (inga publika releaser, SYRA säljs via Payhip).

## Nytt i SYRA 3 (under arbete, gren syra3, se PLAN-SYRA3.md)
- **MOTOR**: ÄKTA (ny 303-krets, standard), SYRA 2 (gamla motorn, sampel för sampel som förut) och DJÄVUL (ÄKTA med större omfång, kan självsvänga).
- **ÄKTA** modellerar kretsen: högpass i resonansslingan (resonansen tar inte basen, och blir svagare med låg cutoff), utgångsstegets högpass och tonsänk, ENV MOD som sänker botten, accentens gimmick-krets som styrs av resonansen (smäll vid låg, sväll och "wow" vid hög), resonanssignal till VCA:n, olinjär VCA, slide kring 60 ms.
- **Analogt**: komponenttoleranser per maskin, värmedrift som tar tonhöjd och filter tillsammans, nätdel som dyker lite på stora accenter, ett svagt brusgolv som får resonansen att andas.
- **KALIBRERING** (9 dolda trimmar), **VIBRATO** (0,2-800 Hz, blir FM i toppen), **TRASIG** (accenter och slides som slår fel).
- **SEKVENSERARE**: polymeter (accent/slide i egna längder), steglängd 1/8 till 1/32 med trioler, fram/bak/pendel/slump/spegel,
  sannolikhet, ratchets, dra och cutoff-lås per steg, arpeggiator, varianter A-H (C0-G0) och kedja upp till 128 steg.
- **MODULATION**: tre modulatorer (7 former, synkade eller fria, 12 mål), SVEP över 8/16/32 takter och PUMP i takt.
- **EFFEKTER**: 12 distmodeller, KOMP före/efter, fem omflyttbara platser (chorus, flanger, fas, delay, rum, EQ, limit).
- **210 ljud** (sex nya banker), **CLAP** och **fristående app**. Panelen har flikarna SEKV+, MOTOR, MOD och FX.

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
