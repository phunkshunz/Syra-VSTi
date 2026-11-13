// SYRA 2 — VÄVEN: tre acidslingor som flätas ihop, smittar varandra och löses upp i varandra.
// Ramverksfri C++17. Allt bestäms av takten (och ett frö), så samma ställe i låten låter likadant
// varje gång man spelar det, och jump/loop i värden landar rätt.
//
//   SÅR, BETSEL och LAKE: tre moduler med var sin slinga. SÅR är huvudrösten (den du redigerar).
//   FLÄTA      steg byts mellan slingorna: SÅR spelar ibland BETSELs steg, BETSEL LAKEs, LAKE SÅRs.
//   SMITTA     en moduls volym öppnar nästa moduls filter (SÅR -> BETSEL -> LAKE -> SÅR).
//   UPPLÖSNING modulerna tonar in och ut i en långsam cirkel, och den som tonar ut lånar allt fler
//              steg av den som tar över: slingorna försvinner i varandra.
//   MUTATION   slingorna skriver om sig själva lite varje takt. MINNE drar dem tillbaka mot originalet.
#pragma once
#include "SyraPattern.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace syra {

constexpr int kModules = 3;

inline uint32_t vavHash(uint32_t a, uint32_t b, uint32_t c = 0) {
    uint32_t x = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 0x165667B1u) * 0xC2B2AE35u;
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float vavRand(uint32_t a, uint32_t b, uint32_t c = 0) { return float(vavHash(a, b, c) & 0xFFFFFF) / 16777216.f; }

struct VavParams {
    float flata = 0.f, smitta = 0.f, upplosning = 0.f, mutation = 0.f, minne = 0.5f;
    int   cycleBars = 16;            // ett varv i UPPLÖSNINGEN
    std::array<bool, kModules> on { true, false, false };
    uint32_t seed = 303;
};

class Vav {
public:
    // Originalslingorna (det användaren har). Kopieras till de levande när de sätts.
    void setBase(int m, const Pattern& p) { base[size_t(m)] = p; evolved[size_t(m)] = p; }
    const Pattern& baseOf(int m) const { return base[size_t(m)]; }
    const Pattern& liveOf(int m) const { return live[size_t(m)]; }
    float volumeOf(int m) const { return vol[size_t(m)]; }

    void invalidate() { lastBar = -100; }

    // Anropas varje block med takten (bar = takt sedan låtens start). MUTATIONEN tar ett steg per ny takt,
    // flätningen och volymerna räknas om varje gång (så rattarna svarar direkt), men samma takt ger alltid samma lån.
    // barPos = position i takter (kan ha decimaler: volymerna glider mjukt, lånen byts per takt)
    void update(double barPos, const VavParams& vp, const PatternStyle& style) {
        if (barPos < 0.0) barPos = 0.0;
        const long bar = long(std::floor(barPos));
        if (bar != lastBar) {
            const auto& sc = scaleNotes(style.scale);
            // ---- MUTATION: slingorna utvecklas (deterministiskt per takt), MINNE drar tillbaka
            if (bar != lastBar + 1) {
                // hopp i låten: bygg om utvecklingen från början så att samma takt alltid låter lika
                for (int m = 0; m < kModules; ++m) evolved[size_t(m)] = base[size_t(m)];
                for (long b = std::max(0L, bar - 32); b < bar; ++b) evolve(b, vp, sc);
            }
            evolve(bar, vp, sc);
            lastBar = bar;
        }

        // ---- UPPLÖSNING: tonar i en cirkel (cos), varje modul en tredjedel förskjuten
        int active = 0;
        for (bool b : vp.on) active += b ? 1 : 0;
        const double cyc = double(std::max(1, vp.cycleBars));
        const float phase  = float(std::fmod(double(bar), cyc) / cyc);          // per takt (lånen)
        const float phaseS = float(std::fmod(barPos, cyc) / cyc);               // mjukt (volymerna)
        std::array<float, kModules> fade {};
        for (int m = 0; m < kModules; ++m) {
            const float c  = 0.5f + 0.5f * std::cos(6.2831853f * (phase  - float(m) / 3.f));
            const float cs = 0.5f + 0.5f * std::cos(6.2831853f * (phaseS - float(m) / 3.f));
            fade[size_t(m)] = vp.on[size_t(m)] ? c : 0.f;
            vol[size_t(m)] = vp.on[size_t(m)] ? (1.f - vp.upplosning) + vp.upplosning * (0.08f + 0.92f * cs) : 0.f;
        }
        // ---- FLÄTA + UPPLÖSNINGENS lån: varje steg kan komma från nästa aktiva modul
        for (int m = 0; m < kModules; ++m) {
            Pattern p = evolved[size_t(m)];
            if (active > 1) {
                int donor = (m + 1) % kModules;
                while (!vp.on[size_t(donor)] && donor != m) donor = (donor + 1) % kModules;
                if (donor != m) {
                    const Pattern& d = evolved[size_t(donor)];
                    const float lend = vp.flata * 0.45f + vp.upplosning * (1.f - fade[size_t(m)]) * 0.8f;
                    for (int k = 0; k < 16; ++k) {
                        if (vavRand(vp.seed + uint32_t(m) * 7u, uint32_t(bar), uint32_t(k)) < lend) {
                            Step s = d.s[size_t(k)];
                            s.oct = p.s[size_t(k)].oct;            // tonen lånas men stannar i sitt register
                            p.s[size_t(k)] = s;
                        }
                    }
                }
            }
            live[size_t(m)] = p;
        }
    }

private:
    void evolve(long bar, const VavParams& vp, const std::vector<int>& sc) {
        if (vp.mutation <= 0.001f) {
            // ingen mutation: minnet för tillbaka allt efter hand
            for (int m = 0; m < kModules; ++m)
                for (int k = 0; k < 16; ++k)
                    if (vavRand(vp.seed ^ 0xABCDu, uint32_t(bar), uint32_t(m * 16 + k)) < 0.25f) evolved[size_t(m)].s[size_t(k)] = base[size_t(m)].s[size_t(k)];
            return;
        }
        for (int m = 0; m < kModules; ++m) {
            Pattern& p = evolved[size_t(m)];
            const uint32_t s0 = vp.seed + uint32_t(m) * 131u;
            // hur många steg som ändras den här takten
            const int changes = int(vp.mutation * 3.f + vavRand(s0, uint32_t(bar), 999u) * vp.mutation * 2.f);
            for (int c = 0; c < changes; ++c) {
                const int k = 1 + int(vavRand(s0, uint32_t(bar), uint32_t(c * 2)) * 14.99f);   // steg 0 är ankaret
                if (base[size_t(m)].s[size_t(k)].lock) continue;   // LÅS: steget muteras aldrig
                Step& t = p.s[size_t(k)];
                const float r = vavRand(s0, uint32_t(bar), uint32_t(c * 2 + 1));
                if (r < 0.30f)      t.note = sc[size_t(vavHash(s0, uint32_t(bar), uint32_t(c + 50)) % sc.size())];
                else if (r < 0.48f) t.acc = !t.acc;
                else if (r < 0.64f) t.slide = !t.slide;
                else if (r < 0.80f) t.oct = t.oct == 0 ? (r < 0.75f ? 1 : -1) : 0;
                else                t.on = !t.on;
            }
            // MINNE: några steg hittar hem igen
            for (int k = 0; k < 16; ++k)
                if (vavRand(s0 ^ 0x5151u, uint32_t(bar), uint32_t(k)) < vp.minne * 0.12f) p.s[size_t(k)] = base[size_t(m)].s[size_t(k)];
        }
    }

    std::array<Pattern, kModules> base {}, evolved {}, live {};
    std::array<float, kModules> vol { 1.f, 0.f, 0.f };
    long lastBar = -100;
};

} // namespace syra
