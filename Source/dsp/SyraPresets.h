// SYRA — makron och fabrikspresets (ramverksfri C++17)
// Presets heter som kemikalier, verkstäder och platser. Inga artist-, bolags- eller klubbnamn.
#pragma once
#include "SyraEngine.h"
#include "SyraPattern.h"
#include <string>
#include <vector>

namespace syra {

// ---------------------------------------------------------------------------
// Makron: en ratt som vrider flera saker samtidigt ("one knob"-känsla)
// ---------------------------------------------------------------------------
inline void applyMacros(SyraParams& p, float squelch, float dubb, float brann) {
    auto c = [](float x) { return clampf(x, 0.f, 1.f); };
    // SQUELCH: öppnar filtret, mer envelope och resonans, kortare decay
    p.cutoff    = c(p.cutoff + 0.22f * squelch);
    p.envMod    = c(p.envMod + 0.30f * squelch);
    p.resonance = c(p.resonance + 0.15f * squelch);
    p.decay     = c(p.decay - 0.12f * squelch);
    p.wow       = c(p.wow + 0.25f * squelch);
    // DUBB: delay, rum och sub, filtret mörknar lite
    p.delayMix      = c(p.delayMix + 0.40f * dubb);
    p.delayFeedback = clampf(p.delayFeedback + 0.30f * dubb, 0.f, 0.9f);
    p.roomMix       = c(p.roomMix + 0.30f * dubb);
    p.roomSize      = c(p.roomSize + 0.30f * dubb);
    p.subLevel      = c(p.subLevel + 0.20f * dubb);
    p.delayTone     = c(p.delayTone - 0.15f * dubb);
    // BRÄNN: pedaldist, filterdrive och dubbla röster
    p.distMix     = c(p.distMix + 0.65f * brann);
    p.distAmount  = c(p.distAmount + 0.40f * brann);
    p.filterDrive = c(p.filterDrive + 0.50f * brann);
    p.detune      = c(p.detune + 0.25f * brann);
}

struct SyraSound {
    SyraParams p;
    float squelch = 0.f, dubb = 0.f, brann = 0.f;
    float swing = 0.f, gate = 0.55f;
    int transpose = 0;
    bool seqOn = true;
    Pattern pat;
};

struct SyraPreset {
    std::string name;
    int bank = 0;
    SyraSound sound;
};

inline const std::vector<std::string>& bankNames() {
    static const std::vector<std::string> b = {
        "SYRABAD", "BETONGHALL", "KÄLLARMINIMAL", "KLIBBIGT GROOVE", "DUBBKAMMARE", "INDUSTRIRÖK",
        "LUTBAD", "FRÄTSÅR", "GUMMIBAS", "METALLROST", "RAVELAGER", "PRATANDE SYRA",
        // SYRA 2
        "DJÄVULSFISK", "GRUNDBAS", "SKRIKSYRA"
    };
    return b;
}

// Stil per bank – används av presets OCH av tärningarna i pluginet
inline PatternStyle bankStyle(int bank) {
    PatternStyle s;
    switch (bank) {
        case 0:  s = { 0.80f, 0.40f, 0.30f, 0.25f, 0.25f, 0.05f, Scale::MollPenta, 16 }; break;
        case 1:  s = { 0.85f, 0.60f, 0.35f, 0.15f, 0.15f, 0.05f, Scale::Frygisk,   16 }; break;
        case 2:  s = { 0.45f, 0.60f, 0.25f, 0.20f, 0.15f, 0.00f, Scale::Moll,      16 }; break;
        case 3:  s = { 0.60f, 0.40f, 0.30f, 0.35f, 0.20f, 0.05f, Scale::Syra,      16 }; break;
        case 4:  s = { 0.40f, 0.55f, 0.15f, 0.35f, 0.10f, 0.00f, Scale::Moll,      16 }; break;
        case 5:  s = { 0.90f, 0.40f, 0.50f, 0.10f, 0.20f, 0.10f, Scale::Kromatisk, 16 }; break;
        case 6:  s = { 0.55f, 0.50f, 0.20f, 0.30f, 0.15f, 0.05f, Scale::MollPenta, 16 }; break;
        case 7:  s = { 0.90f, 0.35f, 0.55f, 0.25f, 0.30f, 0.05f, Scale::Frygisk,   16 }; break;
        case 8:  s = { 0.80f, 0.55f, 0.30f, 0.45f, 0.10f, 0.15f, Scale::MollPenta, 16 }; break;
        case 9:  s = { 0.70f, 0.40f, 0.35f, 0.20f, 0.20f, 0.10f, Scale::Kromatisk, 16 }; break;
        case 10: s = { 0.85f, 0.35f, 0.40f, 0.30f, 0.30f, 0.05f, Scale::Syra,      16 }; break;
        case 12: s = { 0.80f, 0.40f, 0.40f, 0.30f, 0.25f, 0.05f, Scale::MollPenta, 16 }; break;   // DJÄVULSFISK
        case 13: s = { 0.70f, 0.65f, 0.30f, 0.20f, 0.10f, 0.10f, Scale::Frygisk,   16 }; break;   // GRUNDBAS: jackin, mycket grundton
        case 14: s = { 0.85f, 0.35f, 0.55f, 0.30f, 0.30f, 0.05f, Scale::Kromatisk, 16 }; break;   // SKRIKSYRA
        default: s = { 0.75f, 0.40f, 0.45f, 0.35f, 0.20f, 0.05f, Scale::Moll,      16 }; break;
    }
    return s;
}

// Grundljud per bank
inline SyraSound bankBase(int bank, int variant) {
    SyraSound s;
    SyraParams& p = s.p;
    p.distTone = 0.5f;
    switch (bank) {
        case 0: // SYRABAD – klassisk acid
            p.filterType = variant % 3 == 2 ? FilterType::Etsa : FilterType::Diod;
            p.cutoff = 0.42f; p.resonance = 0.78f; p.envMod = 0.60f; p.decay = 0.35f;
            p.accent = 0.75f; p.wow = 0.5f; p.syrahaltPH = 6.f;
            p.distMix = 0.15f; p.delayMix = 0.12f; p.roomMix = 0.10f; s.gate = 0.55f;
            break;
        case 1: // BETONGHALL – hård techno
            p.filterType = variant % 2 ? FilterType::Frata : FilterType::Diod;
            p.cutoff = 0.36f; p.resonance = 0.72f; p.envMod = 0.55f; p.decay = 0.25f;
            p.syrahaltPH = 4.5f; p.distMix = 0.45f; p.distAmount = 0.6f;
            p.roomMix = 0.18f; p.roomSize = 0.5f; p.subLevel = 0.18f; s.gate = 0.5f;
            break;
        case 2: // KÄLLARMINIMAL
            p.filterType = variant % 2 ? FilterType::Rota : FilterType::Etsa;
            p.cutoff = 0.38f; p.resonance = 0.6f; p.envMod = 0.45f; p.decay = 0.12f;
            p.syrahaltPH = 7.5f; p.delayMix = 0.18f; p.delayFeedback = 0.35f; p.roomMix = 0.12f;
            p.accent = 0.6f; p.wow = 0.3f; s.gate = 0.35f; s.swing = 0.12f;
            break;
        case 3: // KLIBBIGT GROOVE – klickig micro-groove
            p.filterType = variant % 2 ? FilterType::Diod : FilterType::Lut;
            p.waveform = 0.6f; p.cutoff = 0.4f; p.resonance = 0.65f; p.envMod = 0.5f; p.decay = 0.2f;
            p.subLevel = 0.25f; p.syrahaltPH = 8.f; p.roomMix = 0.12f; s.swing = 0.35f; s.gate = 0.45f;
            break;
        case 4: // DUBBKAMMARE – dubtechno
            p.filterType = variant % 2 ? FilterType::Lut : FilterType::Diod;
            p.waveform = 1.f; p.cutoff = 0.33f; p.resonance = 0.55f; p.envMod = 0.35f; p.decay = 0.6f;
            p.delayMix = 0.4f; p.delayFeedback = 0.6f; p.delayTone = 0.35f; p.roomMix = 0.3f; p.roomSize = 0.7f;
            p.syrahaltPH = 11.f; p.slideTime = 0.55f; s.gate = 0.5f;
            break;
        case 5: // INDUSTRIRÖK
            p.filterType = variant % 2 ? FilterType::Oxid : FilterType::Frata;
            p.cutoff = 0.38f; p.resonance = 0.7f; p.envMod = 0.6f; p.decay = 0.3f; p.filterDrive = 0.6f;
            p.syrahaltPH = 2.5f; p.distMix = 0.6f; p.distAmount = 0.75f; p.distTone = 0.6f; p.roomMix = 0.2f;
            s.gate = 0.6f;
            break;
        case 6: // LUTBAD – basiskt och runt
            p.filterType = variant % 2 ? FilterType::Etsa : FilterType::Diod;
            p.waveform = 0.3f; p.cutoff = 0.45f; p.resonance = 0.65f; p.decay = 0.5f;
            p.subLevel = 0.4f; p.syrahaltPH = 12.5f; s.gate = 0.6f;
            break;
        case 7: // FRÄTSÅR – surt och argt
            p.filterType = variant % 3 == 0 ? FilterType::Diod : (variant % 3 == 1 ? FilterType::Frata : FilterType::Korrosion);
            p.cutoff = 0.4f; p.resonance = 0.85f; p.envMod = 0.65f; p.decay = 0.3f;
            p.accent = 0.9f; p.wow = 0.9f; p.syrahaltPH = 1.f; s.gate = 0.55f;
            break;
        case 8: // GUMMIBAS – sub och slide
            p.filterType = variant % 2 ? FilterType::Oxid : FilterType::Diod;
            p.cutoff = 0.3f; p.resonance = 0.6f; p.envMod = 0.5f; p.decay = 0.3f;
            p.subLevel = 0.55f; p.subOctave = variant % 3 == 0 ? 2 : 1; p.slideTime = 0.5f;
            p.syrahaltPH = 8.5f; s.gate = 0.6f;
            break;
        case 9: // METALLROST
            p.filterType = variant % 2 ? FilterType::Oxid : FilterType::Korrosion;
            p.cutoff = 0.4f; p.resonance = 0.75f; p.envMod = 0.55f; p.decay = 0.3f;
            p.syrahaltPH = 5.f; p.delayMix = 0.15f; p.roomMix = 0.15f; s.gate = 0.5f;
            break;
        case 10: // RAVELAGER – 90-tals lager
            p.filterType = FilterType::Diod;
            p.doubleVoice = true; p.detune = 0.45f; p.width = 0.9f;
            p.cutoff = 0.42f; p.resonance = 0.8f; p.envMod = 0.6f; p.decay = 0.35f;
            p.distMix = 0.35f; p.delayMix = 0.25f; p.delayFeedback = 0.5f; p.roomMix = 0.25f; p.roomSize = 0.55f;
            p.syrahaltPH = 5.f; s.gate = 0.55f;
            break;
        case 12: // DJÄVULSFISK – Devil Fish-moddad 303: filter-FM, muffler, snabbt accentsvep
            p.filterType = variant % 3 == 2 ? FilterType::Etsa : FilterType::Diod;
            p.cutoff = 0.40f; p.resonance = 0.82f; p.envMod = 0.65f; p.decay = 0.3f;
            p.accent = 0.85f; p.wow = 0.65f; p.slideTime = 0.4f; p.syrahaltPH = 6.f;
            p.dfFilterFM = 0.18f + 0.05f * float(variant % 5); p.dfMuffler = 0.45f; p.dfSweep = 0.72f;
            p.dfAmpDecay = variant % 2 ? 0.55f : 1.f;
            p.distMix = 0.1f; p.delayMix = 0.14f; p.roomMix = 0.1f; s.gate = 0.55f;
            break;
        case 13: // GRUNDBAS – avskalad jackin-bas: kort syra ovanpå ett fett GRUND-lager
            p.filterType = variant % 2 ? FilterType::Etsa : FilterType::Diod;
            p.cutoff = 0.30f; p.resonance = 0.55f; p.envMod = 0.45f; p.decay = 0.18f;
            p.accent = 0.6f; p.wow = 0.3f; p.slideTime = 0.3f; p.syrahaltPH = 8.f;
            p.subLevel = 0.f;
            p.dfAmpDecay = 0.42f; p.dfMuffler = 0.3f;
            p.grund = 0.6f; p.grundTon = 0.15f * float(variant % 4); p.grundLen = variant % 3 == 0 ? 1.f : 0.45f;
            p.grundKnapp = 0.45f; p.grundDrive = 0.25f; p.grundOct = 1;
            p.roomMix = 0.06f; s.gate = 0.45f; s.swing = 0.12f;
            break;
        case 14: // SKRIKSYRA – FRÄTA 2 och KAVITATION, filter-FM och disten i botten
            p.filterType = variant % 3 == 0 ? FilterType::Kavitation : (variant % 3 == 1 ? FilterType::Frata2 : FilterType::Diod);
            p.cutoff = 0.38f; p.resonance = 0.86f; p.envMod = 0.7f; p.decay = 0.28f;
            p.accent = 0.9f; p.wow = 0.8f; p.syrahaltPH = 3.f;
            p.dfFilterFM = 0.45f; p.dfSweep = 0.85f; p.dfMuffler = 0.2f;
            p.distMix = 0.35f; p.distAmount = 0.65f; p.delayMix = 0.12f; p.roomMix = 0.12f;
            p.grund = 0.35f; p.grundLen = 0.6f; p.grundKnapp = 0.3f;
            s.gate = 0.5f;
            break;
        default: // PRATANDE SYRA – LUT
            p.filterType = variant % 4 == 3 ? FilterType::Diod : FilterType::Lut;
            p.cutoff = 0.4f; p.resonance = 0.7f; p.envMod = 0.7f; p.decay = 0.35f;
            p.accent = 0.8f; p.wow = 0.6f; p.slideTime = 0.45f; p.syrahaltPH = 6.5f;
            p.roomMix = 0.12f; s.gate = 0.55f;
            break;
    }
    return s;
}

inline const std::vector<SyraPreset>& factoryPresets() {
    static const std::vector<SyraPreset> list = [] {
        static const char* names[15][10] = {
            { "Syrabad", "Saltsyra", "Svavelsyra", "Ättika", "Citronsyra", "Myrsyra", "Fosforsyra", "Vinsyra", "Mjölksyra", "Kolsyra" },
            { "Betonghall", "Lastkaj", "Armeringsjärn", "Pålkran", "Gjuteri", "Valsverk", "Smedja", "Traverskran", "Stålbalk", "Nitpistol" },
            { "Källartrappa", "Torrboll", "Spikmatta", "Glödtråd", "Tändsticka", "Nålstick", "Knappnål", "Pipett", "Droppräknare", "Mikrometer" },
            { "Klister", "Tejprulle", "Gummisula", "Kåda", "Sirapsdroppe", "Flugpapper", "Kontaktlim", "Snigelspår", "Tuggummi", "Lackfärg" },
            { "Ekokammare", "Fuktkällare", "Dimbank", "Ångrör", "Bergrum", "Cistern", "Kondenstank", "Vattenspegel", "Brunnslock", "Grottsjö" },
            { "Rökgas", "Skorsten", "Koksverk", "Slaggvarp", "Sotlucka", "Rökrör", "Kolgruva", "Gnistgaller", "Brännugn", "Asklåda" },
            { "Lutbad", "Kaustiksoda", "Pottaska", "Kalkvatten", "Ammoniak", "Tvållut", "Bikarbonat", "Kalkbruk", "Lerbad", "Såpa" },
            { "Frätsår", "Brännblåsa", "Etsbad", "Kungsvatten", "Syraregn", "Svavelrök", "Frätpasta", "Batterisyra", "Avkalkare", "Ugnsrent" },
            { "Gummiboll", "Slangbella", "Studsmatta", "Bildäck", "Gummistövel", "Packning", "Tätningslist", "Hjulnav", "Fjädring", "Stötdämpare" },
            { "Rostflaga", "Ärg", "Kopparoxid", "Järnspån", "Zinkbad", "Galvanisering", "Svetsloppa", "Mässingsrör", "Blyplåt", "Tennsoldat" },
            { "Lagerlokal", "Truckgaffel", "Lastpall", "Hallgolv", "Lysrör", "Nödutgång", "Rökmaskin", "Stroboskop", "Högtalarstack", "Gryningsljus" },
            { "Gurgel", "Viskning", "Hesta", "Vokal", "Mungiga", "Gnäll", "Kvack", "Tjatter", "Morr", "Läspning" },
            { "Djävulsfisk", "Svavelfena", "Helvetesgap", "Gälbrand", "Bottenfisk", "Fiskfjäll", "Svanssvep", "Djuphavsljus", "Ålgrop", "Hajtand" },
            { "Grundbas", "Källargolv", "Gjutform", "Fundament", "Pålning", "Bärlinje", "Plintar", "Bjälklag", "Grundmur", "Dränering" },
            { "Skriksyra", "Fluorvätesyra", "Pikrinsyra", "Klorsulfon", "Supersyra", "Rykande Svavel", "Nitrersyra", "Perklorsyra", "Brännkula", "Frätskrik" },
        };
        // första presetet i varje bank har en handskriven linje
        static const char* hand[15] = {
            "0A 0 +0S 12 0A 3 - 3AS 0 10S 12A 0 7S 0A +0 3S",
            "0A 0 0 1A 0 0 - 0AS 1 0A 0 0 +0A 0 1S 0",
            "0 - - 0A - 7S 0 - - 0 - +0A - 0S 3 -",
            "0 - 0S 3 0A - 7S 0 - 0 3AS 5 0 - +0A 10S",
            "0S - - 0 - - 7S - 0 - - 5S - - 3 -",
            "0A 0A 1 0A 6 0A 0 1AS 0A 0 6 0A 0 1A +0A 0",
            "0 - 0S 7 - 0 5S - 0 - 3S 0 - 7 0 -",
            "0A 0A 0A +0A 0 0 0A 0AS 3A 0 0A 0A +0AS +3A 0 0",
            "-0S 0 -0 0S 7 -0S 0 - -0 0S 3 0 -0S 0 10 -",
            "0A 1 0 6S 0 - 0A 11S 0 1 - 0A 6 7S 0A -",
            "0A 0 +0 0 0A 0 +0S +3 0A 0 +0 0 0A 7S +0 10",
            "0S 3 0A 5S 7 0AS 3 0 10S 7A 0 3S 0A 5 7S 0",
            "0A 0 +0S 3 0 10A 0S 7 0A +0 3S 0 0A 7S 10 0",
            "0A - 0 0 - 0A 1 - 0A - 0 0S 1 - 0A 0",
            "0A +0A 1S 0A 6 +0AS 0A 11 0A 1 +0A 0S 6A 0 +1AS 0",
        };
        std::vector<SyraPreset> out;
        for (int b = 0; b < int(bankNames().size()); ++b) {
            for (int v = 0; v < 10; ++v) {
                SyraPreset pr;
                pr.name = names[b][v];
                pr.bank = b;
                SyraSound s = bankBase(b, v);
                std::mt19937 rng(uint32_t(9001 + b * 131 + v * 17));
                std::uniform_real_distribution<float> j(-1.f, 1.f);
                auto jit = [&](float& x, float amt) { x = clampf(x + j(rng) * amt, 0.f, 1.f); };
                if (v > 0) {
                    jit(s.p.cutoff, 0.08f); jit(s.p.resonance, 0.07f); jit(s.p.envMod, 0.10f);
                    jit(s.p.decay, 0.08f); jit(s.p.accent, 0.08f); jit(s.p.wow, 0.15f);
                    jit(s.p.slideTime, 0.12f); jit(s.p.filterDrive, 0.10f);
                    s.p.syrahaltPH = clampf(s.p.syrahaltPH + j(rng) * 1.2f, 0.f, 14.f);
                    s.squelch = std::max(0.f, j(rng) * 0.25f);
                    s.dubb    = std::max(0.f, j(rng) * 0.20f);
                    s.brann   = std::max(0.f, j(rng) * 0.20f);
                    if (v % 4 == 3) s.p.waveform = 1.f - s.p.waveform;
                    if (b != 10 && v % 5 == 4) { s.p.doubleVoice = true; s.p.detune = 0.3f; }
                    randomizePattern(s.pat, bankStyle(b), rng);
                } else {
                    s.pat = Pattern::fromShort(hand[b]);
                }
                pr.sound = s;
                out.push_back(pr);
            }
        }
        return out;
    }();
    return list;
}

} // namespace syra
