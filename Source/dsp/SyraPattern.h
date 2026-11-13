// SYRA — 303-mönster, slumpgenerator och sekvenserarklocka (ramverksfri C++17)
#pragma once
#include <array>
#include <cmath>
#include <functional>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>

namespace syra {

struct Step {
    int  note  = 0;     // 0..12 halvtoner över grundton
    int  oct   = 0;     // -1, 0, +1
    bool on    = true;  // false = paus
    bool acc   = false; // accent
    bool slide = false; // glid till nästa steg
    bool lock  = false; // LÅS: slump och mutation rör inte steget
};

struct Pattern {
    std::array<Step, 16> s {};
    int length = 16;

    std::string toString() const {
        std::ostringstream o;
        o << length << '|';
        for (int i = 0; i < 16; ++i) {
            const Step& t = s[size_t(i)];
            o << t.note << ',' << t.oct << ',' << int(t.on) << ',' << int(t.acc) << ',' << int(t.slide);
            if (t.lock) o << ",1";   // bara låsta steg får ett sjätte fält, så gamla mönster sparas likadant
            if (i < 15) o << ';';
        }
        return o.str();
    }

    bool fromString(const std::string& str) {
        const auto bar = str.find('|');
        if (bar == std::string::npos) return false;
        Pattern p;
        try {
            p.length = std::clamp(std::stoi(str.substr(0, bar)), 1, 16);
            std::istringstream is(str.substr(bar + 1));
            std::string tok;
            int i = 0;
            while (std::getline(is, tok, ';') && i < 16) {
                int v[6] = { 0, 0, 1, 0, 0, 0 };
                std::istringstream ts(tok);
                std::string f;
                int k = 0;
                while (std::getline(ts, f, ',') && k < 6) v[k++] = std::stoi(f);
                Step& t = p.s[size_t(i++)];
                t.note = std::clamp(v[0], 0, 12); t.oct = std::clamp(v[1], -1, 1);
                t.on = v[2] != 0; t.acc = v[3] != 0; t.slide = v[4] != 0; t.lock = v[5] != 0;
            }
        } catch (...) { return false; }
        *this = p;
        return true;
    }

    // Kompakt notation för presets: "0A 12S - 3AS +7 -0" (+ = okt upp, - före siffra = okt ner, "-" ensamt = paus)
    static Pattern fromShort(const std::string& str, int len = 16) {
        Pattern p; p.length = len;
        std::istringstream is(str);
        std::string t;
        int i = 0;
        while (is >> t && i < 16) {
            Step st;
            if (t == "-" || t == ".") { st.on = false; }
            else {
                size_t k = 0;
                if (t[k] == '+') { st.oct = 1; ++k; }
                else if (t[k] == '-') { st.oct = -1; ++k; }
                std::string num;
                while (k < t.size() && std::isdigit((unsigned char) t[k])) num += t[k++];
                st.note = num.empty() ? 0 : std::clamp(std::stoi(num), 0, 12);
                for (; k < t.size(); ++k) { if (t[k] == 'A') st.acc = true; if (t[k] == 'S') st.slide = true; }
            }
            p.s[size_t(i++)] = st;
        }
        for (; i < 16; ++i) p.s[size_t(i)].on = false;
        return p;
    }
};

// ---------------------------------------------------------------------------
// Slump som låter som acid: skala, täthet, accent/slide-sannolikhet
// ---------------------------------------------------------------------------
enum class Scale : int { MollPenta = 0, Frygisk, Moll, Syra, Kromatisk, Count };

inline const std::vector<int>& scaleNotes(Scale sc) {
    static const std::vector<int> s[] = {
        { 0, 3, 5, 7, 10 },
        { 0, 1, 3, 5, 7, 8, 10 },
        { 0, 2, 3, 5, 7, 8, 10 },
        { 0, 3, 7, 10, 12 },
        { 0, 1, 3, 6, 7, 10, 11 },
    };
    return s[int(sc)];
}

struct PatternStyle {
    float density  = 0.75f;  // andel steg som spelar
    float rootP    = 0.45f;  // chans att ett spelat steg är grundtonen
    float accentP  = 0.30f;
    float slideP   = 0.25f;
    float octUpP   = 0.20f;
    float octDownP = 0.05f;
    Scale scale    = Scale::MollPenta;
    int   length   = 16;
};

inline void randomizePattern(Pattern& p, const PatternStyle& st, std::mt19937& rng) {
    std::uniform_real_distribution<float> u(0.f, 1.f);
    const auto& sc = scaleNotes(st.scale);
    p.length = std::clamp(st.length, 1, 16);
    int slideRun = 0;
    for (int i = 0; i < 16; ++i) {
        Step t;
        t.on = (i == 0) || u(rng) < st.density;
        t.note = (u(rng) < st.rootP) ? 0 : sc[size_t(std::uniform_int_distribution<int>(0, int(sc.size()) - 1)(rng))];
        const float r = u(rng);
        t.oct = r < st.octUpP ? 1 : (r < st.octUpP + st.octDownP ? -1 : 0);
        if (t.note == 12 && t.oct == 1) t.oct = 0;
        t.acc = u(rng) < st.accentP;
        t.slide = slideRun < 2 && u(rng) < st.slideP;
        if (p.s[size_t(i)].lock) t = p.s[size_t(i)];   // LÅS: steget behålls
        slideRun = t.slide ? slideRun + 1 : 0;
        p.s[size_t(i)] = t;
    }
    // första steget alltid grundton, så linjen landar
    if (! p.s[0].lock) { p.s[0].note = 0; p.s[0].oct = 0; }
}

// Ändrar bara några steg: samma linje, ny twist
inline void mutatePattern(Pattern& p, const PatternStyle& st, std::mt19937& rng, int changes = 3) {
    std::uniform_int_distribution<int> pick(1, std::max(1, p.length - 1));
    std::uniform_real_distribution<float> u(0.f, 1.f);
    const auto& sc = scaleNotes(st.scale);
    for (int c = 0; c < changes; ++c) {
        Step& real = p.s[size_t(pick(rng))];
        Step scratch = real;
        Step& t = real.lock ? scratch : real;   // LÅS: slumpen dras ändå, så olåsta steg blir som förut
        switch (std::uniform_int_distribution<int>(0, 4)(rng)) {
            case 0: t.note = sc[size_t(std::uniform_int_distribution<int>(0, int(sc.size()) - 1)(rng))]; break;
            case 1: t.acc = !t.acc; break;
            case 2: t.slide = !t.slide; break;
            case 3: t.oct = t.oct == 0 ? (u(rng) < 0.7f ? 1 : -1) : 0; break;
            default: t.on = !t.on; break;
        }
    }
}

inline void shiftPattern(Pattern& p, int dir) {
    const int n = p.length;
    if (n < 2) return;
    std::array<Step, 16> tmp = p.s;
    for (int i = 0; i < n; ++i) p.s[size_t((i + dir + n) % n)] = tmp[size_t(i)];
}

// ---------------------------------------------------------------------------
// Sekvenserarklocka: följer värdens ppq-position, swing, gate och slide.
// Skickar noteOn/noteOff på exakt sampel via callback.
// ---------------------------------------------------------------------------
struct SeqEvent { int offset; bool on; int note; int vel; };

class SeqClock {
public:
    void reset() { lastStep = -1; held = -1; heldSlide = false; offCountdown = -1; wasPlaying = false; }

    int currentStep() const { return shownStep; }

    // ppqStart: värdens position i kvartsnoter vid blockets första sampel
    void process(int numSamples, double sampleRate, double bpm, double ppqStart, bool playing,
                 const Pattern& pat, int rootNote, float swing, float gate, std::vector<SeqEvent>& out) {
        if (!playing) {
            if (wasPlaying) allOff(0, out);
            wasPlaying = false;
            lastStep = -1;
            shownStep = -1;
            return;
        }
        wasPlaying = true;
        const double ppqPerSample = bpm / 60.0 / sampleRate;
        const double samplesPerStep = sampleRate * 60.0 / bpm / 4.0;
        const double split = 1.0 + std::clamp(double(swing), 0.0, 0.6) * 0.5;
        const int len = std::clamp(pat.length, 1, 16);

        for (int i = 0; i < numSamples; ++i) {
            if (offCountdown > 0 && --offCountdown == 0 && held >= 0 && !heldSlide) {
                out.push_back({ i, false, held, 0 });
                held = -1;
            }
            const double x = (ppqStart + double(i) * ppqPerSample) * 4.0;
            if (x < 0.0) continue;
            const double pair = std::floor(x / 2.0);
            const double frac = x - 2.0 * pair;
            const long long stepAbs = (long long) (2.0 * pair) + (frac >= split ? 1 : 0);
            if (stepAbs == lastStep) continue;
            lastStep = stepAbs;
            const int idx = int(stepAbs % len);
            shownStep = idx;
            trigger(i, pat.s[size_t(idx)], rootNote, gate, samplesPerStep, out);
        }
    }

    void allOff(int offset, std::vector<SeqEvent>& out) {
        if (held >= 0) out.push_back({ offset, false, held, 0 });
        held = -1; heldSlide = false; offCountdown = -1;
    }

private:
    void trigger(int offset, const Step& st, int root, float gate, double sps, std::vector<SeqEvent>& out) {
        const int prev = held;
        const bool prevSlide = heldSlide;
        if (st.on) {
            const int note = std::clamp(root + st.note + 12 * st.oct, 0, 127);
            if (prev >= 0 && prevSlide && prev != note) {
                // legato: ny ton först, sedan släpp den gamla -> motorn glider
                out.push_back({ offset, true, note, st.acc ? 127 : 90 });
                out.push_back({ offset, false, prev, 0 });
            } else if (prev >= 0 && prevSlide && prev == note) {
                // samma ton med slide: håll kvar, ingen ny attack
            } else {
                if (prev >= 0) out.push_back({ offset, false, prev, 0 });
                out.push_back({ offset, true, note, st.acc ? 127 : 90 });
            }
            held = note;
            heldSlide = st.slide;
            offCountdown = st.slide ? -1 : std::max(1, int(sps * std::clamp(double(gate), 0.1, 0.95)));
        } else {
            if (prev >= 0) out.push_back({ offset, false, prev, 0 });
            held = -1; heldSlide = false; offCountdown = -1;
        }
    }

    long long lastStep = -1;
    int held = -1;
    bool heldSlide = false;
    int offCountdown = -1;
    bool wasPlaying = false;
    int shownStep = -1;
};

} // namespace syra
