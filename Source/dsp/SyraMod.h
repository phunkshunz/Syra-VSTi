// SYRA 3 — MODULATION: tre modulatorer, SVEP (det klassiska acid-bygget) och PUMP (sidechain i takt).
// Ramverksfri C++17. Allt som är synkat räknas från låtens position (ppq), så samma ställe i låten
// låter likadant varje gång, och hopp/loop i värden landar rätt.
#pragma once
#include "SyraEngine.h"
#include <array>
#include <cmath>
#include <cstdint>

namespace syra {

enum class ModShape : int { Sinus = 0, Triangel, SagUpp, SagNer, Fyrkant, Slump, MjukSlump, Count };
enum class ModDest : int { Av = 0, Cutoff, Reso, EnvMod, Decay, Accent, Drive, Tonhojd, Dist, Delay, Syrahalt, Volym, Vibrato, Count };

inline const char* modShapeName(int i) {
    static const char* n[] = { "SINUS", "TRIANGEL", "SÅG UPP", "SÅG NER", "FYRKANT", "SLUMP", "MJUK SLUMP" };
    return n[std::clamp(i, 0, int(ModShape::Count) - 1)];
}
inline const char* modDestName(int i) {
    static const char* n[] = { "AV", "CUTOFF", "RESO", "ENV MOD", "DECAY", "ACCENT", "DRIVE", "TONHÖJD", "DIST", "DELAY", "SYRAHALT", "VOLYM", "VIBRATO" };
    return n[std::clamp(i, 0, int(ModDest::Count) - 1)];
}

// Takter: index -> längd i kvartsnoter (FRI = -1)
inline double modRateQuarters(int idx) {
    static const double q[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, -1.0 };
    return q[std::clamp(idx, 0, 9)];
}

struct ModSlot {
    int   shape  = 0;
    int   rate   = 4;       // 1 takt
    float hz     = 1.f;     // när rate = FRI
    int   dest   = 0;
    float amount = 0.f;     // -1..1
};

struct ModParams {
    std::array<ModSlot, 3> slot {};
    // SVEP: cutoff (och lite resonans/envelope) byggs upp över 8/16/32 takter
    float svep     = 0.f;   // -1..1 (negativ = stänger i stället för öppnar)
    int   svepLen  = 1;     // 0 = 8, 1 = 16, 2 = 32 takter
    int   svepForm = 0;     // 0 UPP (sedan om), 1 UPP/NER, 2 TRAPPA (öppnar i steg per takt)
    // PUMP: duckar ljudet på varje slag
    float pump     = 0.f;   // djup 0..1
    float pumpRel  = 0.4f;  // hur fort det kommer tillbaka
    int   pumpTakt = 0;     // 0 = 1/4, 1 = 1/8, 2 = 1/2
};

class SyraMod {
public:
    // Sätter modulatorernas värden för blockets position. ppq = låtens position, dtSec = blockets längd.
    void update(const ModParams& mp, double ppq, double dtSec, uint32_t seed) {
        for (int i = 0; i < 3; ++i) {
            const ModSlot& s = mp.slot[size_t(i)];
            double ph;
            long long cyc;
            const double q = modRateQuarters(s.rate);
            if (q > 0.0) { const double x = ppq / q; cyc = (long long) std::floor(x); ph = x - double(cyc); }
            else {
                freePh[size_t(i)] += dtSec * std::clamp(double(s.hz), 0.01, 40.0);
                cyc = (long long) std::floor(freePh[size_t(i)]);
                ph = freePh[size_t(i)] - double(cyc);
            }
            value[size_t(i)] = shapeAt(s.shape, ph, cyc, seed + uint32_t(i) * 7919u);
        }
        // SVEP
        const double bars = mp.svepLen == 0 ? 8.0 : (mp.svepLen == 2 ? 32.0 : 16.0);
        const double x = std::max(0.0, ppq) / (4.0 * bars);
        const double ph = x - std::floor(x);
        switch (mp.svepForm) {
            case 1: svepVal = float(ph < 0.5 ? ph * 2.0 : 2.0 - ph * 2.0); break;
            case 2: svepVal = float(std::floor(ph * bars) / (bars - 1.0)); break;
            default: svepVal = float(ph); break;
        }
        svepVal = std::clamp(svepVal, 0.f, 1.f);
    }

    float valueOf(int i) const { return value[size_t(i)]; }
    float svepValue() const { return svepVal; }

    // Lägger modulationen på ljudets parametrar (före SYRAHALT och makron är redan inräknade)
    void apply(SyraParams& p, const ModParams& mp) const {
        auto add = [](float& v, float d) { v = clampf(v + d, 0.f, 1.f); };
        for (int i = 0; i < 3; ++i) {
            const ModSlot& s = mp.slot[size_t(i)];
            const float m = value[size_t(i)] * clampf(s.amount, -1.f, 1.f);
            if (s.dest == 0 || m == 0.f) continue;
            switch (ModDest(s.dest)) {
                case ModDest::Cutoff:   add(p.cutoff, 0.5f * m); break;
                case ModDest::Reso:     add(p.resonance, 0.5f * m); break;
                case ModDest::EnvMod:   add(p.envMod, 0.5f * m); break;
                case ModDest::Decay:    add(p.decay, 0.5f * m); break;
                case ModDest::Accent:   add(p.accent, 0.5f * m); break;
                case ModDest::Drive:    add(p.filterDrive, 0.5f * m); break;
                case ModDest::Tonhojd:  p.tune = clampf(p.tune + 12.f * m, -24.f, 24.f); break;
                case ModDest::Dist:     add(p.distMix, 0.5f * m); break;
                case ModDest::Delay:    add(p.delayMix, 0.5f * m); break;
                case ModDest::Syrahalt: p.syrahaltPH = clampf(p.syrahaltPH - 7.f * m, 0.f, 14.f); break;
                case ModDest::Volym:    p.volume = std::max(0.f, p.volume * (1.f + 0.8f * m)); break;
                case ModDest::Vibrato:  add(p.vibDepth, 0.5f * m); break;
                default: break;
            }
        }
        if (mp.svep != 0.f) {
            const float sv = clampf(mp.svep, -1.f, 1.f);
            const float t = sv > 0.f ? svepVal : 1.f - svepVal;
            const float a = std::fabs(sv);
            // det klassiska bygget: cutoff öppnar, resonans och envelope följer med lite
            p.cutoff = clampf(p.cutoff + a * (0.85f * t - 0.35f), 0.f, 1.f);
            p.envMod = clampf(p.envMod + a * 0.25f * (t - 0.5f), 0.f, 1.f);
            p.resonance = clampf(p.resonance + a * 0.12f * t, 0.f, 1.f);
        }
    }

    // PUMP: förstärkning för ett sampel på position ppq. 1 = ingen duckning.
    static float pumpGain(const ModParams& mp, double ppq) {
        if (mp.pump <= 0.f) return 1.f;
        const double beat = mp.pumpTakt == 1 ? 0.5 : (mp.pumpTakt == 2 ? 2.0 : 1.0);
        const double x = std::max(0.0, ppq) / beat;
        const float ph = float(x - std::floor(x));
        // snabbt ner (2 % av slaget, ungefär när kicken slår), sedan tillbaka med en kurva som RELEASE styr
        const float atk = 0.02f;
        float env;
        if (ph < atk) env = ph / atk;
        else {
            const float r = (ph - atk) / (1.f - atk);
            const float k = 1.5f + 10.f * (1.f - clampf(mp.pumpRel, 0.f, 1.f));
            env = std::exp(-k * r) * (1.f - r);   // når 0 vid slagets slut
        }
        return 1.f - clampf(mp.pump, 0.f, 1.f) * clampf(env, 0.f, 1.f);
    }

private:
    static float hash01(long long a, uint32_t seed) {
        uint64_t x = uint64_t(a) * 0x9E3779B97F4A7C15ull + uint64_t(seed) * 0xBF58476D1CE4E5B9ull;
        x ^= x >> 31; x *= 0x94D049BB133111EBull; x ^= x >> 29;
        return float(uint32_t(x) >> 8) * (1.f / 8388608.f) - 1.f;   // -1..1
    }
    static float shapeAt(int shape, double ph, long long cyc, uint32_t seed) {
        const float p = float(ph);
        switch (ModShape(shape)) {
            case ModShape::Triangel: return 1.f - 4.f * std::fabs(p - 0.5f);
            case ModShape::SagUpp:   return 2.f * p - 1.f;
            case ModShape::SagNer:   return 1.f - 2.f * p;
            case ModShape::Fyrkant:  return p < 0.5f ? 1.f : -1.f;
            case ModShape::Slump:    return hash01(cyc, seed);
            case ModShape::MjukSlump: {
                const float a = hash01(cyc, seed), b = hash01(cyc + 1, seed);
                const float t = p * p * (3.f - 2.f * p);
                return a + (b - a) * t;
            }
            default: return std::sin(2.f * kPi * p);
        }
    }
    std::array<float, 3> value {};
    std::array<double, 3> freePh {};
    float svepVal = 0.f;
};

} // namespace syra
