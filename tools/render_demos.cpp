// SYRA — renderar WAV-prov från DSP-motorn (inget GUI behövs).
// Bygg: cmake -B build && cmake --build build && ./build/syra_render ut_mapp
#include "../Source/dsp/SyraEngine.h"
#include <cstdio>
#include <cstring>
#include <cctype>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

using namespace syra;

struct Step { int note = -1; bool acc = false, slide = false; };

// "0A 12S - 3AS": tal = halvton över grundton, A = accent, S = slide, - = paus
static std::vector<Step> parse(const std::string& s) {
    std::vector<Step> out; std::istringstream is(s); std::string t;
    while (is >> t) {
        Step st;
        if (t != "-") {
            size_t i = 0; std::string num;
            while (i < t.size() && (std::isdigit((unsigned char)t[i]) || t[i] == '-')) num += t[i++];
            st.note = std::stoi(num);
            for (; i < t.size(); ++i) { if (t[i] == 'A') st.acc = true; if (t[i] == 'S') st.slide = true; }
        }
        out.push_back(st);
    }
    return out;
}

static const char* P_KLASSISK = "0A 0 12S 12 0A 3 - 15AS 0 10S 12A 0 7S 0A 12 3S";
static const char* P_SQUELCH  = "0 - 0S 1 0A - 12S 0 - 0 3AS 5 0 - 12A 10S";
static const char* P_KULSPRUTA= "0A 0A 0A 12A 0 0 0A 0AS 3A 0 0A 0A 12AS 15A 0 0";
static const char* P_FRYGISK  = "0S 1 0 - 0A 13S 12 0 1A - 0 0S 7 6S 0A 1";
static const char* P_GLES     = "0 - - 0A - 7S 0 - - 0 - 12A - 0S 3 -";

struct Event { long sample; bool on; int note; int vel; };

struct Demo {
    std::string file;
    std::vector<std::string> patterns; // en per takt, loopas
    int bars = 8;
    float bpm = 132.f;
    int root = 40;
    SyraParams base;
    std::function<void(float, SyraParams&)> automate; // t = 0..1 över hela provet
};

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    std::ofstream f(path, std::ios::binary);
    const uint32_t n = uint32_t(L.size()), dataBytes = n * 6;
    auto w32 = [&](uint32_t v) { f.write((const char*)&v, 4); };
    auto w16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
    f.write("RIFF", 4); w32(36 + dataBytes); f.write("WAVE", 4);
    f.write("fmt ", 4); w32(16); w16(1); w16(2); w32(uint32_t(sr)); w32(uint32_t(sr * 6)); w16(6); w16(24);
    f.write("data", 4); w32(dataBytes);
    for (uint32_t i = 0; i < n; ++i) {
        for (float v : { L[i], R[i] }) {
            const int32_t q = int32_t(std::lround(double(clampf(v, -1.f, 1.f)) * 8388607.0));
            const char b3[3] = { char(q & 0xff), char((q >> 8) & 0xff), char((q >> 16) & 0xff) };
            f.write(b3, 3);
        }
    }
}

static void render(const Demo& d, const std::string& dir, int sr) {
    SyraEngine eng;
    eng.prepare(sr);
    eng.setTempo(d.bpm);
    eng.setParams(d.base);

    const double stepSec = 60.0 / d.bpm / 4.0;
    const long stepLen = long(stepSec * sr);
    std::vector<Event> ev;
    for (int bar = 0; bar < d.bars; ++bar) {
        auto pat = parse(d.patterns[size_t(bar) % d.patterns.size()]);
        for (int s = 0; s < 16; ++s) {
            const Step& st = pat[size_t(s) % pat.size()];
            if (st.note < 0) continue;
            const long start = long(bar * 16 + s) * stepLen;
            const int note = d.root + st.note;
            ev.push_back({ start, true, note, st.acc ? 127 : 80 });
            const long off = st.slide ? start + stepLen + stepLen / 8 : start + long(stepLen * 0.55);
            ev.push_back({ off, false, note, 0 });
        }
    }
    std::stable_sort(ev.begin(), ev.end(), [](const Event& a, const Event& b) {
        if (a.sample != b.sample) return a.sample < b.sample;
        return a.on < b.on; // offs före ons på samma sampel
    });

    const long total = long(d.bars) * 16 * stepLen + long(1.5 * sr); // + svans
    std::vector<float> L(static_cast<size_t>(total)), R(static_cast<size_t>(total));
    size_t ei = 0; long pos = 0;
    const int block = 32;
    while (pos < total) {
        while (ei < ev.size() && ev[ei].sample <= pos) {
            if (ev[ei].on) eng.noteOn(ev[ei].note, ev[ei].vel); else eng.noteOff(ev[ei].note);
            ++ei;
        }
        long n = std::min<long>(block, total - pos);
        if (ei < ev.size()) n = std::min<long>(n, std::max<long>(1, ev[ei].sample - pos));
        if (d.automate) {
            SyraParams p = d.base;
            d.automate(float(pos) / float(total - long(1.5 * sr)), p);
            eng.setParams(p);
        }
        eng.process(&L[size_t(pos)], &R[size_t(pos)], int(n));
        pos += n;
    }

    float peak = 0.f; double rms = 0.0; bool bad = false;
    for (size_t i = 0; i < L.size(); ++i) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { bad = true; L[i] = R[i] = 0.f; }
        peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
        rms += 0.5 * (double(L[i]) * L[i] + double(R[i]) * R[i]);
    }
    rms = std::sqrt(rms / double(L.size()));
    const float g = peak > 1e-6f ? 0.891f / peak : 1.f; // normalisera till -1 dBFS
    for (size_t i = 0; i < L.size(); ++i) { L[i] *= g; R[i] *= g; }
    writeWav(dir + "/" + d.file, L, R, sr);
    std::printf("%-38s peak %.3f  rms %.3f  %s\n", d.file.c_str(), peak, rms, bad ? "NaN!" : "ok");
}

int main(int argc, char** argv) {
#if defined(__SSE__) || defined(_M_X64)
    _mm_setcsr(_mm_getcsr() | 0x8040); // flush-to-zero / denormals-are-zero
#endif
    const std::string dir = argc > 1 ? argv[1] : ".";
    const int sr = 44100;
    std::vector<Demo> demos;

    auto sweep = [](float lo, float hi) {
        return [lo, hi](float t, SyraParams& p) {
            p.cutoff = lo + (hi - lo) * (0.5f - 0.5f * std::cos(2.f * kPi * t));
        };
    };

    // --- 1. Ett prov per filter (torrt, lätt rum, cutoff-svep upp och ner) ---
    struct F { FilterType t; const char* file; const char* pat; };
    const F filters[] = {
        { FilterType::Diod,      "01_filter_DIOD.wav",      P_KLASSISK },
        { FilterType::Etsa,      "02_filter_ETSA.wav",      P_SQUELCH },
        { FilterType::Frata,     "03_filter_FRATA.wav",     P_KULSPRUTA },
        { FilterType::Korrosion, "04_filter_KORROSION.wav", P_FRYGISK },
        { FilterType::Rota,      "05_filter_ROTA.wav",      P_KLASSISK },
        { FilterType::Lut,       "06_filter_LUT.wav",       P_SQUELCH },
        { FilterType::Oxid,      "07_filter_OXID.wav",      P_FRYGISK },
    };
    for (const auto& f : filters) {
        Demo d; d.file = f.file; d.patterns = { f.pat }; d.bars = 8;
        d.base.filterType = f.t;
        d.base.resonance = 0.78f; d.base.envMod = 0.55f; d.base.decay = 0.3f;
        d.base.roomMix = 0.12f; d.base.roomSize = 0.3f; d.base.subLevel = 0.1f;
        d.automate = sweep(0.25f, 0.72f);
        demos.push_back(d);
    }

    // --- 2. SYRAHALT pH-lägen, samma linje genom diodfiltret ---
    const float phs[] = { 0.f, 3.5f, 7.f, 10.5f, 14.f };
    const char* phFiles[] = { "10_pH_00_frätande.wav", "11_pH_03-5_sur.wav", "12_pH_07_neutral.wav",
                              "13_pH_10-5_basisk.wav", "14_pH_14_lut.wav" };
    for (int i = 0; i < 5; ++i) {
        Demo d; d.file = phFiles[i]; d.patterns = { P_KLASSISK, P_KLASSISK, P_FRYGISK, P_KLASSISK };
        d.base.syrahaltPH = phs[i];
        d.base.roomMix = 0.1f;
        d.automate = sweep(0.3f, 0.62f);
        demos.push_back(d);
    }

    // --- 3. Accent-wow: 4 takter wow=0, sedan 4 takter wow=1 ---
    {
        Demo d; d.file = "20_accent_wow_av_sedan_pa.wav"; d.patterns = { P_KULSPRUTA };
        d.base.cutoff = 0.33f; d.base.accent = 0.9f; d.base.resonance = 0.75f;
        d.automate = [](float t, SyraParams& p) { p.wow = t < 0.5f ? 0.f : 1.f; };
        demos.push_back(d);
    }

    // --- 4. Fullkedja: dubbla röster + pedaldist + dubdelay + rum + sub, pH 4.5 ---
    {
        Demo d; d.file = "30_fullkedja_DIOD_pH4-5.wav"; d.bars = 16;
        d.patterns = { P_KLASSISK, P_KLASSISK, P_KULSPRUTA, P_FRYGISK };
        d.base.doubleVoice = true; d.base.detune = 0.4f; d.base.width = 0.9f;
        d.base.distMix = 0.55f; d.base.distAmount = 0.55f; d.base.distTone = 0.45f;
        d.base.delayMix = 0.3f; d.base.delayFeedback = 0.55f; d.base.delayBeats = 0.75f;
        d.base.roomMix = 0.2f; d.base.roomSize = 0.45f; d.base.subLevel = 0.2f;
        d.base.syrahaltPH = 4.5f; d.base.wow = 0.8f;
        d.automate = [](float t, SyraParams& p) {
            p.cutoff = 0.25f + 0.47f * (0.5f - 0.5f * std::cos(2.f * kPi * t * 2.f));
        };
        demos.push_back(d);
    }
    // --- 5. Dubbig variant: LUT, basiskt pH, fyrkant, långt delay ---
    {
        Demo d; d.file = "31_dubb_LUT_pH12_fyrkant.wav"; d.bars = 16; d.bpm = 124.f;
        d.patterns = { P_GLES, P_GLES, P_SQUELCH, P_GLES };
        d.base.filterType = FilterType::Lut; d.base.waveform = 1.f;
        d.base.doubleVoice = true; d.base.detune = 0.3f;
        d.base.delayMix = 0.4f; d.base.delayFeedback = 0.6f; d.base.delayBeats = 0.75f;
        d.base.roomMix = 0.25f; d.base.roomSize = 0.6f; d.base.syrahaltPH = 12.f; d.base.slideTime = 0.6f;
        d.automate = sweep(0.33f, 0.68f);
        demos.push_back(d);
    }
    // --- 6. Slide + sub 2 okt ner, OXID ---
    {
        Demo d; d.file = "32_slide_sub2okt_OXID.wav"; d.bars = 8;
        d.patterns = { "0S 12S 0S 7S 0A 12S 3S 0 0S 15AS 12S 0 10S 0AS 12S 0S" };
        d.base.filterType = FilterType::Oxid; d.base.slideTime = 0.55f;
        d.base.subLevel = 0.4f; d.base.subOctave = 2; d.base.distMix = 0.3f;
        d.base.roomMix = 0.15f;
        d.automate = sweep(0.3f, 0.65f);
        demos.push_back(d);
    }

    for (const auto& d : demos) render(d, dir, sr);
    return 0;
}
