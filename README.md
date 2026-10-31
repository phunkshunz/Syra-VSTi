# SYRA — Phunkshunz AUDIO / MASKINHALLEN

Acidmaskin: 303-kärna med diodstegsfilter och sex egna filter. **Steg 1: DSP-motorn** (inget GUI än).

## Innehåll
- `Source/dsp/SyraFilters.h` — filterbanken: **DIOD** (303-diodstege), **ETSA** (vass 24 dB-stege), **FRÄTA** (vikning + hårt mättad diodstege), **KORROSION** (stege med kamfilter i återkopplingen), **RÖTA** (sample-and-hold + bitröta), **LUT** (formantpar som "pratar" med envelopet), **OXID** (MS-20-aktigt skrik).
- `Source/dsp/SyraFX.h` — PEDALDIST, DUBDELAY (ping-pong, tejpmättnad, wobbel), RUM (8-linjers FDN), decimering.
- `Source/dsp/SyraEngine.h` — rösten: polyBLEP såg/fyrkant, accent med **wow** (upprepade accenter laddar upp filtret), **slide** via överlappande MIDI-toner, **sub** (1 eller 2 okt), **dubbla röster** (detune + stereobredd), och **SYRAHALT** pH-ratten.
- `tools/render_demos.cpp` — renderar WAV-prov utan GUI.

Allt körs med 4x översampling. Motorn är header-only och ramverksoberoende — plugin-skalet i steg 2 anropar bara `prepare / setParams / noteOn / noteOff / process`.

## SYRAHALT (pH 0–14)
- **pH 7** = neutral 303.
- **Lägre pH (surare)**: mer resonans, envelope, accent, wow, filterdrive och pedaldist.
- **Högre pH (basiskt)**: rundare, lägre cutoff, längre decay, mer sub, mer dubdelay och rum.

## Bygga och rendera
```
cmake -B build
cmake --build build
./build/syra_render wav
```
