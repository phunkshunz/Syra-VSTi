// SYRA 3 — effekter: 12 distmodeller, KOMP (före/efter disten) och fem omflyttbara effektplatser
// (CHORUS, FLANGER, FAS, DELAY, RUM, EQ, LIMIT). Ramverksfri C++17.
// Inga namn på riktiga pedaler eller märken: modellerna heter efter vad de gör.
#pragma once
#include "SyraFX.h"
#include <array>
#include <vector>

namespace syra {

// ---------------------------------------------------------------------------
// DISTMODELLER (körs översamplat, en per kanal)
// ---------------------------------------------------------------------------
enum class DistType : int { Pedal = 0, Kisel, Germanium, Ror, Overdrive, OpKlipp, Fuzz, Mixerbord, Band, Vikare, Kross, Likriktare, Count };

inline const char* distTypeName(int i) {
    static const char* n[] = { "PEDAL", "KISEL", "GERMANIUM", "RÖR", "OVERDRIVE", "OP-KLIPP", "FUZZ", "MIXERBORD", "BAND", "VIKARE", "KROSS", "LIKRIKTARE" };
    return n[std::clamp(i, 0, int(DistType::Count) - 1)];
}

struct DistModels {
    PedalDist pedal;
    OnePoleHP hp, hpTight;
    OnePoleLP tone, band, mid, crossLP;
    float fs = 176400.f, lastTone = -1.f;
    float holdV = 0.f, holdC = 0.f, gateEnv = 0.f, tapeZ = 0.f;

    void prepare(float fsOS) {
        fs = fsOS;
        pedal.prepare(fsOS);
        hp.setHz(30.f, fs); hpTight.setHz(160.f, fs); band.setHz(9000.f, fs); mid.setHz(700.f, fs); crossLP.setHz(5000.f, fs);
        hp.reset(); hpTight.reset(); tone.reset(); band.reset(); mid.reset(); crossLP.reset();
        lastTone = -1.f; holdV = holdC = gateEnv = tapeZ = 0.f;
    }

    // amount, toneP, mix: 0..1
    float process(float x, int type, float amount, float toneP, float mix) {
        if (mix <= 0.0001f) return x;
        if (type == 0) return pedal.process(x, amount, toneP, mix);
        if (toneP != lastTone) { tone.setHz(700.f * std::pow(20.f, clampf(toneP, 0.f, 1.f)), fs); lastTone = toneP; }
        const float a = clampf(amount, 0.f, 1.f);
        float y = hp.process(x);
        float comp = 1.f;   // nivåkompensation (uppmätt så att alla modeller ligger nära varandra)
        switch (DistType(type)) {
            case DistType::Kisel: {           // hård symmetrisk diodklipp
                const float g = 1.f + 60.f * a * a;
                y = clampf(y * g, -1.f, 1.f); y = y - y * y * y * 0.15f;
                comp = 0.8f; break;
            }
            case DistType::Germanium: {       // mjuk, osymmetrisk, sväller
                const float g = 1.f + 25.f * a;
                const float u = y * g;
                y = u >= 0.f ? ftanh(u * 0.7f) : ftanh(u * 1.3f) * 0.8f;
                comp = 0.83f; break;
            }
            case DistType::Ror: {             // triod: bias ger jämna övertoner
                const float g = 1.f + 18.f * a;
                const float u = y * g + 0.25f;
                y = (ftanh(u) - ftanh(0.25f)) * 1.1f;
                comp = 0.71f; break;
            }
            case DistType::Overdrive: {       // mellanregister lyfts före en mjuk klipp
                const float m = mid.process(y);
                const float u = (hpTight.process(y) + m * 0.6f) * (1.f + 35.f * a);
                y = ftanh(u) * 0.85f + y * 0.15f;
                comp = 0.79f; break;
            }
            case DistType::OpKlipp: {         // op-amp-klipp: hård, rå, lite ful
                const float g = 1.f + 120.f * a * a;
                y = clampf(hpTight.process(y) * g, -0.85f, 0.85f) / 0.85f;
                comp = 0.64f; break;
            }
            case DistType::Fuzz: {            // nästan fyrkant, med grind som stryper svansen
                gateEnv += (std::fabs(y) - gateEnv) * 0.0005f;
                const float g = 1.f + 200.f * a;
                const float gate = clampf(gateEnv * 60.f, 0.f, 1.f);
                y = ftanh(y * g) * gate;
                comp = 0.7f; break;
            }
            case DistType::Mixerbord: {       // ett mixerbord som körs i rött: tjockt men snällt
                const float g = 1.f + 8.f * a;
                const float u = y * g;
                y = u / (1.f + std::fabs(u)) * (1.f + 0.3f * a);
                comp = 1.32f; break;
            }
            case DistType::Band: {            // bandmättnad: mjuk kompression och tappad diskant
                const float g = 1.f + 10.f * a;
                const float u = y * g;
                tapeZ += (u - tapeZ) * 0.35f;   // lite tröghet (hysteres-likt)
                y = band.process(ftanh(tapeZ * 0.9f + u * 0.1f));
                comp = 0.93f; break;
            }
            case DistType::Vikare: {          // vågvikare: övertoner viks tillbaka in
                const float g = 1.f + 8.f * a;
                y = std::sin(y * g * 1.6f);
                comp = 0.81f; break;
            }
            case DistType::Kross: {           // bitkross + sänkt samplingstakt
                const float bits = 12.f - 9.f * a;
                const float steps = std::exp2(bits);
                const float rate = std::max(1.f, 1.f + a * a * 60.f);
                if ((holdC -= 1.f) <= 0.f) { holdC += rate; holdV = std::round(clampf(y * 1.5f, -1.f, 1.f) * steps) / steps; }
                y = crossLP.process(holdV);
                comp = 2.5f; break;
            }
            case DistType::Likriktare: {      // likriktare: oktav upp och sur fuzz
                const float g = 1.f + 20.f * a;
                const float u = ftanh(y * g);
                y = (std::fabs(u) * 2.f - 0.8f) * 0.7f + u * 0.3f;
                comp = 0.86f; break;
            }
            default: break;
        }
        y = tone.process(y) * comp;
        return x * (1.f - mix) + y * mix;
    }
};

// ---------------------------------------------------------------------------
// KOMP: enrattskompressor (översamplad, före eller efter disten)
// ---------------------------------------------------------------------------
struct OneKnobComp {
    float env = 0.f, atk = 0.f, rel = 0.f;
    void prepare(float fs) { atk = 1.f - std::exp(-1.f / (0.003f * fs)); rel = 1.f - std::exp(-1.f / (0.08f * fs)); env = 0.f; }
    float process(float x, float k) {
        if (k <= 0.0001f) return x;
        const float lvl = std::fabs(x);
        env += (lvl - env) * (lvl > env ? atk : rel);
        env = flushDenorm(env);
        const float thrDb = -6.f - 24.f * k, ratio = 2.f + 6.f * k;
        const float lvlDb = 20.f * std::log10(env + 1e-6f);
        const float over = std::max(0.f, lvlDb - thrDb);
        const float grDb = -over * (1.f - 1.f / ratio);
        const float makeDb = -thrDb * (1.f - 1.f / ratio) * 0.45f;
        return x * std::pow(10.f, (grDb + makeDb) / 20.f);
    }
};

// ---------------------------------------------------------------------------
// Effektplatser (vanlig takt, stereo)
// ---------------------------------------------------------------------------
enum class FxType : int { Av = 0, Chorus, Flanger, Fas, Delay, Rum, Eq, Limit, Count };

inline const char* fxTypeName(int i) {
    static const char* n[] = { "AV", "CHORUS", "FLANGER", "FAS", "DELAY", "RUM", "EQ", "LIMIT" };
    return n[std::clamp(i, 0, int(FxType::Count) - 1)];
}

struct ModDelayLine {
    std::vector<float> buf; int pos = 0, size = 0;
    void prepare(int n) { size = n; buf.assign(size_t(n), 0.f); pos = 0; }
    void push(float x) { buf[size_t(pos)] = x; pos = (pos + 1) % size; }
    float read(float delaySamples) const {
        const float d = clampf(delaySamples, 1.f, float(size - 2));
        float rp = float(pos) - d; while (rp < 0.f) rp += float(size);
        const int i0 = int(rp); const float f = rp - float(i0);
        const float a = buf[size_t(i0 % size)], b = buf[size_t((i0 + 1) % size)];
        return a + (b - a) * f;
    }
};

struct Chorus {
    ModDelayLine dl[2]; float ph = 0.f, fs = 44100.f;
    void prepare(float f) { fs = f; dl[0].prepare(int(fs * 0.05f)); dl[1].prepare(int(fs * 0.05f)); ph = 0.f; }
    void process(float& L, float& R, float rate, float depth, float mix) {
        if (mix <= 0.0001f) { dl[0].push(L); dl[1].push(R); return; }
        ph += (0.1f + 4.f * rate * rate) / fs; if (ph >= 1.f) ph -= 1.f;
        const float base = 0.007f * fs, dep = (0.0005f + 0.006f * depth) * fs;
        dl[0].push(L); dl[1].push(R);
        const float wl = dl[0].read(base + dep * std::sin(2.f * kPi * ph));
        const float wr = dl[1].read(base + dep * std::sin(2.f * kPi * (ph + 0.25f)));
        L = L * (1.f - 0.5f * mix) + wl * mix * 0.7f;
        R = R * (1.f - 0.5f * mix) + wr * mix * 0.7f;
    }
};

struct Flanger {
    ModDelayLine dl[2]; float ph = 0.f, fs = 44100.f, fbL = 0.f, fbR = 0.f;
    void prepare(float f) { fs = f; dl[0].prepare(int(fs * 0.02f)); dl[1].prepare(int(fs * 0.02f)); ph = 0.f; fbL = fbR = 0.f; }
    void process(float& L, float& R, float rate, float depth, float fb, float mix) {
        if (mix <= 0.0001f) { dl[0].push(L); dl[1].push(R); fbL = fbR = 0.f; return; }
        ph += (0.03f + 2.f * rate * rate) / fs; if (ph >= 1.f) ph -= 1.f;
        const float lfoL = 0.5f + 0.5f * std::sin(2.f * kPi * ph), lfoR = 0.5f + 0.5f * std::sin(2.f * kPi * (ph + 0.5f));
        const float minD = 0.0006f * fs, rng = (0.0005f + 0.006f * depth) * fs;
        const float k = clampf(fb, 0.f, 1.f) * 0.85f;
        dl[0].push(L + fbL * k); dl[1].push(R + fbR * k);
        const float wl = dl[0].read(minD + rng * lfoL), wr = dl[1].read(minD + rng * lfoR);
        fbL = flushDenorm(ftanh(wl)); fbR = flushDenorm(ftanh(wr));
        L = L * (1.f - 0.5f * mix) + wl * mix * 0.6f;
        R = R * (1.f - 0.5f * mix) + wr * mix * 0.6f;
    }
};

struct Phaser {
    float z[2][6] {}, fbS[2] {}, ph = 0.f, fs = 44100.f;
    void prepare(float f) { fs = f; for (auto& c : z) for (auto& v : c) v = 0.f; fbS[0] = fbS[1] = 0.f; ph = 0.f; }
    void process(float& L, float& R, float rate, float depth, float fb, float mix) {
        if (mix <= 0.0001f) return;
        ph += (0.03f + 3.f * rate * rate) / fs; if (ph >= 1.f) ph -= 1.f;
        float* io[2] = { &L, &R };
        for (int c = 0; c < 2; ++c) {
            const float lfo = 0.5f + 0.5f * std::sin(2.f * kPi * (ph + 0.25f * float(c)));
            const float hz = 200.f * std::pow(2.f, lfo * (1.f + 4.f * depth));
            const float t = std::tan(kPi * std::min(hz, 0.45f * fs) / fs);
            const float a = (t - 1.f) / (t + 1.f);
            float x = *io[c] + fbS[c] * clampf(fb, 0.f, 1.f) * 0.8f;
            for (int k = 0; k < 6; ++k) { const float y = a * x + z[c][k]; z[c][k] = flushDenorm(x - a * y); x = y; }
            fbS[c] = flushDenorm(x);
            *io[c] = *io[c] * (1.f - 0.5f * mix) + x * mix * 0.5f;   // torr + fasvriden = rörliga hack i spektrumet
        }
    }
};

struct Eq3 {
    Biquad lo[2], mi[2], hi[2]; float fs = 44100.f, last[3] = { -1.f, -1.f, -1.f };
    void prepare(float f) { fs = f; for (int c = 0; c < 2; ++c) { lo[c].reset(); mi[c].reset(); hi[c].reset(); } last[0] = last[1] = last[2] = -1.f; }
    static void shelf(Biquad& b, float f0, float gainDb, float fs, bool high) {
        const float A = std::pow(10.f, gainDb / 40.f), w = 2.f * kPi * f0 / fs, c = std::cos(w), s = std::sin(w);
        const float al = s / 2.f * std::sqrt(2.f), sA = 2.f * std::sqrt(A) * al;
        float b0, b1, b2, a0, a1, a2;
        if (!high) { b0 = A * ((A + 1) - (A - 1) * c + sA); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - sA);
                     a0 = (A + 1) + (A - 1) * c + sA; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - sA; }
        else       { b0 = A * ((A + 1) + (A - 1) * c + sA); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - sA);
                     a0 = (A + 1) - (A - 1) * c + sA; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - sA; }
        b.b0 = b0 / a0; b.b1 = b1 / a0; b.b2 = b2 / a0; b.a1 = a1 / a0; b.a2 = a2 / a0;
    }
    static void peak(Biquad& b, float f0, float gainDb, float q, float fs) {
        const float A = std::pow(10.f, gainDb / 40.f), w = 2.f * kPi * f0 / fs, al = std::sin(w) / (2.f * q), c = std::cos(w);
        const float a0 = 1.f + al / A;
        b.b0 = (1.f + al * A) / a0; b.b1 = -2.f * c / a0; b.b2 = (1.f - al * A) / a0; b.a1 = -2.f * c / a0; b.a2 = (1.f - al / A) / a0;
    }
    // gains 0..1, 0,5 = 0 dB, ±12 dB
    void process(float& L, float& R, float gl, float gm, float gh) {
        if (gl != last[0]) { for (auto& b : lo) shelf(b, 110.f, (gl - 0.5f) * 24.f, fs, false); last[0] = gl; }
        if (gm != last[1]) { for (auto& b : mi) peak(b, 900.f, (gm - 0.5f) * 24.f, 0.8f, fs); last[1] = gm; }
        if (gh != last[2]) { for (auto& b : hi) shelf(b, 5500.f, (gh - 0.5f) * 24.f, fs, true); last[2] = gh; }
        L = hi[0].process(mi[0].process(lo[0].process(L)));
        R = hi[1].process(mi[1].process(lo[1].process(R)));
    }
};

struct Limiter {
    float env = 1.f, rel = 0.f;
    void prepare(float fs) { env = 1.f; rel = 1.f - std::exp(-1.f / (0.12f * fs)); }
    void process(float& L, float& R, float amount) {
        if (amount <= 0.0001f) return;
        const float drive = std::pow(10.f, 18.f * amount / 20.f), ceil = 0.89f;
        L *= drive; R *= drive;
        const float pk = std::max(std::fabs(L), std::fabs(R));
        const float want = pk > ceil ? ceil / pk : 1.f;
        env = want < env ? want : env + (want - env) * rel;
        L *= env; R *= env;
        L = ftanh(L / ceil) * ceil; R = ftanh(R / ceil) * ceil;   // mjuk säkerhetsgräns
    }
};

} // namespace syra
