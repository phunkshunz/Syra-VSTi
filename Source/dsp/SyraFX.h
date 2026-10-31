// SYRA — effekter: pedaldist, decimering, dubdelay, rum
#pragma once
#include "SyraFilters.h"
#include <vector>

namespace syra {

struct OnePoleLP {
    float z = 0, a = 0;
    void setHz(float hz, float fs) { a = 1.f - std::exp(-2.f * kPi * hz / fs); }
    float process(float x) { z = flushDenorm(z + a * (x - z)); return z; }
    void reset() { z = 0; }
};
struct OnePoleHP {
    OnePoleLP lp;
    void setHz(float hz, float fs) { lp.setHz(hz, fs); }
    float process(float x) { return x - lp.process(x); }
    void reset() { lp.reset(); }
};

// Biquad (DF2T) – används för decimeringsfiltret
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void setLP(float fc, float fs, float Q) {
        const float w = 2.f * kPi * fc / fs, c = std::cos(w), s = std::sin(w), al = s / (2.f * Q);
        const float a0 = 1.f + al;
        b0 = (1.f - c) * 0.5f / a0; b1 = (1.f - c) / a0; b2 = b0;
        a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
    }
    float process(float x) {
        const float y = b0 * x + z1;
        z1 = flushDenorm(b1 * x - a1 * y + z2);
        z2 = flushDenorm(b2 * x - a2 * y);
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

// 6:e ordningens Butterworth före nedsampling
struct Decimator {
    Biquad bq[3];
    void prepare(float fsBase, float fsOS) {
        const float fc = 0.45f * fsBase;
        const float Qs[3] = { 0.5176f, 0.7071f, 1.9319f };
        for (int i = 0; i < 3; ++i) { bq[i].setLP(fc, fsOS, Qs[i]); bq[i].reset(); }
    }
    float process(float x) { return bq[2].process(bq[1].process(bq[0].process(x))); }
};

// ---------------------------------------------------------------------------
// PEDALDIST: gitarrpedal-stil. Högpass -> gain -> asymmetrisk diodklipp -> ton
// ---------------------------------------------------------------------------
struct PedalDist {
    OnePoleHP hp; OnePoleLP tone, post;
    float fs = 176400.f, lastTone = -1.f;
    void prepare(float fsOS) { fs = fsOS; hp.setHz(110.f, fs); post.setHz(16000.f, fs); lastTone = -1.f; hp.reset(); tone.reset(); post.reset(); }
    float process(float x, float amount, float toneP, float mix) {
        if (mix <= 0.0001f) return x;
        if (toneP != lastTone) { lastTone = toneP; tone.setHz(1000.f * std::pow(2.f, toneP * 3.8f), fs); }
        const float gain = 1.f + 90.f * amount * amount;
        float p = hp.process(x) * gain;
        // asymmetrisk "kiseldiod": positiv halva klipper hårdare
        float y = p > 0.f ? ftanh(p) : -ftanh(-p * 0.75f) / 0.75f * 0.85f;
        y = tone.process(y);
        y = post.process(y) * (0.55f + 0.25f * (1.f - amount));
        return x * (1.f - mix) + y * mix;
    }
};

// ---------------------------------------------------------------------------
// DUBDELAY: tempo-synkat ping-pong med tejpmättnad, filter i loopen och wobbel
// ---------------------------------------------------------------------------
struct DubDelay {
    std::vector<float> bufL, bufR;
    int pos = 0, size = 0;
    float fs = 44100.f, lfo = 0.f, lastTone = -1.f;
    OnePoleHP hpL, hpR; OnePoleLP lpL, lpR, timeSmooth;
    void prepare(float fsBase) {
        fs = fsBase; size = int(fs * 2.5f) + 4;
        bufL.assign(size_t(size), 0.f); bufR.assign(size_t(size), 0.f); pos = 0;
        hpL.setHz(180.f, fs); hpR.setHz(180.f, fs); timeSmooth.setHz(3.f, fs);
        hpL.reset(); hpR.reset(); lpL.reset(); lpR.reset(); timeSmooth.z = 0.25f * fs;
    }
    float read(const std::vector<float>& b, float d) const {
        float rp = float(pos) - d; while (rp < 0) rp += float(size);
        const int i0 = int(rp); const float fr = rp - float(i0);
        return b[size_t(i0)] * (1.f - fr) + b[size_t((i0 + 1) % size)] * fr;
    }
    void process(float inL, float inR, float timeSec, float feedback, float toneP,
                 float& outL, float& outR) {
        if (toneP != lastTone) {
            lastTone = toneP;
            lpL.setHz(900.f * std::pow(2.f, toneP * 2.6f), fs);
            lpR.a = lpL.a;
        }
        lfo += 0.31f / fs; if (lfo > 1.f) lfo -= 1.f;
        const float target = clampf(timeSec * fs, 8.f, float(size - 8));
        const float d = timeSmooth.process(target) + 0.0016f * fs * std::sin(2.f * kPi * lfo);
        const float wl = read(bufL, d), wr = read(bufR, d);
        const float fbL = ftanh(lpL.process(hpL.process(wr)) * feedback * 1.15f);
        const float fbR = ftanh(lpR.process(hpR.process(wl)) * feedback * 1.15f);
        bufL[size_t(pos)] = flushDenorm(0.5f * (inL + inR) + fbL);
        bufR[size_t(pos)] = flushDenorm(fbR);
        pos = (pos + 1) % size;
        outL = wl; outR = wr;
    }
};

// ---------------------------------------------------------------------------
// RUM: 8-linjers FDN (Householder), litet betong-/källarrum
// ---------------------------------------------------------------------------
struct Room {
    static constexpr int N = 8;
    std::vector<float> line[N];
    int len[N] {}, pos[N] {};
    float gain[N] {};
    OnePoleLP damp[N];
    float fs = 44100.f, lastSize = -1.f;
    void prepare(float fsBase) {
        fs = fsBase;
        for (int i = 0; i < N; ++i) { line[i].assign(size_t(fs * 0.12f), 0.f); pos[i] = 0; damp[i].reset(); damp[i].setHz(6500.f, fs); }
        lastSize = -1.f;
    }
    void setSize(float size) {
        if (std::fabs(size - lastSize) < 1e-4f) return;
        lastSize = size;
        static const float ms[N] = { 11.3f, 13.7f, 17.1f, 19.9f, 23.3f, 27.1f, 29.9f, 33.7f };
        const float rt60 = 0.25f + size * 1.8f;
        for (int i = 0; i < N; ++i) {
            len[i] = std::min(int(line[i].size()) - 1, int(ms[i] * 0.001f * fs * (0.55f + size)));
            gain[i] = std::pow(10.f, -3.f * float(len[i]) / (rt60 * fs));
        }
    }
    void process(float inL, float inR, float& outL, float& outR) {
        float y[N]; float sum = 0;
        for (int i = 0; i < N; ++i) {
            int rp = pos[i] - len[i]; if (rp < 0) rp += int(line[i].size());
            y[i] = damp[i].process(line[i][size_t(rp)]) * gain[i];
            sum += y[i];
        }
        sum *= 2.f / N;
        outL = outR = 0;
        for (int i = 0; i < N; ++i) {
            const float in = (i & 1) ? inR : inL;
            line[i][size_t(pos[i])] = flushDenorm(y[i] - sum + in * 0.5f);
            pos[i] = (pos[i] + 1) % int(line[i].size());
            if (i & 1) outR += y[i]; else outL += y[i];
        }
        outL *= 0.4f; outR *= 0.4f;
    }
};

} // namespace syra
