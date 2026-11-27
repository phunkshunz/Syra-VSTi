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
    // SYRA 3 (per steg)
    int  prob   = 100;  // SANNOLIKHET 0..100 %
    int  ratch  = 1;    // RATCHET: 1..4 slag i steget
    int  nudge  = 0;    // DRA: 0..75 % av ett steg senare
    int  cut    = -1;   // CUTOFF-LÅS: -1 = av, annars 0..100 %
    bool extras() const { return prob != 100 || ratch != 1 || nudge != 0 || cut != -1; }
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
            if (t.lock || t.extras()) o << ',' << int(t.lock);   // bara låsta steg får ett sjätte fält, så gamla mönster sparas likadant
            if (t.extras()) o << ',' << t.prob << ',' << t.ratch << ',' << t.nudge << ',' << t.cut;   // SYRA 3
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
                int v[10] = { 0, 0, 1, 0, 0, 0, 100, 1, 0, -1 };
                std::istringstream ts(tok);
                std::string f;
                int k = 0;
                while (std::getline(ts, f, ',') && k < 10) v[k++] = std::stoi(f);
                Step& t = p.s[size_t(i++)];
                t.note = std::clamp(v[0], 0, 12); t.oct = std::clamp(v[1], -1, 1);
                t.on = v[2] != 0; t.acc = v[3] != 0; t.slide = v[4] != 0; t.lock = v[5] != 0;
                t.prob = std::clamp(v[6], 0, 100); t.ratch = std::clamp(v[7], 1, 4);
                t.nudge = std::clamp(v[8], 0, 75); t.cut = std::clamp(v[9], -1, 100);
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
enum class Scale : int { MollPenta = 0, Frygisk, Moll, Syra, Kromatisk, Dorisk, Blues, HarmMoll, FrygDur, Mixolydisk, Count };

inline const char* scaleName(Scale sc) {
    static const char* n[] = { "MOLLPENTA", "FRYGISK", "MOLL", "SYRA", "KROMATISK", "DORISK", "BLUES", "HARM. MOLL", "FRYGISK DUR", "MIXOLYDISK" };
    return n[int(sc)];
}

inline const std::vector<int>& scaleNotes(Scale sc) {
    static const std::vector<int> s[] = {
        { 0, 3, 5, 7, 10 },
        { 0, 1, 3, 5, 7, 8, 10 },
        { 0, 2, 3, 5, 7, 8, 10 },
        { 0, 3, 7, 10, 12 },
        { 0, 1, 3, 6, 7, 10, 11 },
        { 0, 2, 3, 5, 7, 9, 10 },     // DORISK
        { 0, 3, 5, 6, 7, 10 },        // BLUES
        { 0, 2, 3, 5, 7, 8, 11 },     // HARMONISK MOLL
        { 0, 1, 4, 5, 7, 8, 10 },     // FRYGISK DUR
        { 0, 2, 4, 5, 7, 9, 10 },     // MIXOLYDISK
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

// FLYTTA upp/ner: transponera alla toner (halvtoner), oktaven följer med, låsta steg rörs inte
inline void transposePattern(Pattern& p, int semis) {
    for (auto& t : p.s) {
        if (t.lock) continue;
        int abs = t.note + 12 * t.oct + semis;
        abs = std::clamp(abs, -12, 24);
        int oct = abs < 0 ? -1 : (abs > 12 ? 1 : 0);
        int note = abs - 12 * oct;
        if (note > 12) { note -= 12; oct = std::min(1, oct + 1); }
        t.note = std::clamp(note, 0, 12); t.oct = oct;
    }
}

// Spegla: toner runt grundtonen (upp blir ner)
inline void invertPattern(Pattern& p) {
    for (auto& t : p.s) {
        if (t.lock || t.note == 0) continue;
        const int abs = -(t.note + 12 * t.oct);
        int oct = abs < 0 ? -1 : (abs > 12 ? 1 : 0);
        t.note = std::clamp(abs - 12 * oct, 0, 12); t.oct = oct;
    }
}

// ---------------------------------------------------------------------------
// Sekvenserarklocka: följer värdens ppq-position, swing, gate och slide.
// Skickar noteOn/noteOff på exakt sampel via callback.
// ---------------------------------------------------------------------------
struct SeqEvent { int offset; bool on; int note; int vel; float cut = -1.f; };

// SYRA 3: allt utöver 303-sekvenseraren. Standardvärdena = exakt som SYRA 2.
struct SeqOptions {
    int   rate      = 2;     // 0 = 1/8, 1 = 1/8T, 2 = 1/16, 3 = 1/16T, 4 = 1/32
    int   direction = 0;     // 0 FRAM, 1 BAK, 2 PENDEL, 3 SLUMP, 4 SPEGEL (tonerna speglas)
    int   accLen    = 0;     // POLYMETER: accentspårets längd, 0 = följ mönstret
    int   slideLen  = 0;     // POLYMETER: slidespårets längd, 0 = följ mönstret
    float chance    = 1.f;   // SANNOLIKHET för alla steg (gånger stegets egen)
    int   arp       = 0;     // ARP: 0 av, 1 UPP, 2 NER, 3 UPP/NER, 4 SLUMP, 5 SOM SPELAT
    int   arpOct    = 1;     // 1..3 oktaver
    const std::vector<int>* held = nullptr;   // tangenter som hålls (för ARP, i spelordning)
    const Pattern* chain = nullptr;           // A-H: mönstren som kedjas (nullptr = bara 'pat')
    int   chainStart = 0, chainCount = 1;     // vilken variant kedjan börjar på och hur många
    uint32_t seed   = 1;
};

inline int seqStepsPerQuarter(int rate) {
    static const int r[] = { 2, 3, 4, 6, 8 };
    return r[std::clamp(rate, 0, 4)];
}

inline uint32_t seqHash(long long a, uint32_t seed) {
    uint64_t x = uint64_t(a) * 0x9E3779B97F4A7C15ull + seed * 0xBF58476D1CE4E5B9ull;
    x ^= x >> 31; x *= 0x94D049BB133111EBull; x ^= x >> 29;
    return uint32_t(x);
}

class SeqClock {
public:
    void reset() { lastStep = -1; held = -1; heldSlide = false; offCountdown = -1; wasPlaying = false; nPend = 0; arpPos = 0; }

    int currentStep() const { return shownStep; }
    int currentVariant() const { return shownVar; }

    // SYRA 2-anropet (oförändrat beteende)
    void process(int numSamples, double sampleRate, double bpm, double ppqStart, bool playing,
                 const Pattern& pat, int rootNote, float swing, float gate, std::vector<SeqEvent>& out) {
        static const SeqOptions def;
        process(numSamples, sampleRate, bpm, ppqStart, playing, pat, rootNote, swing, gate, out, def);
    }

    // ppqStart: värdens position i kvartsnoter vid blockets första sampel
    void process(int numSamples, double sampleRate, double bpm, double ppqStart, bool playing,
                 const Pattern& pat, int rootNote, float swing, float gate, std::vector<SeqEvent>& out,
                 const SeqOptions& o) {
        if (!playing) {
            if (wasPlaying) allOff(0, out);
            wasPlaying = false;
            lastStep = -1;
            shownStep = -1;
            nPend = 0;
            return;
        }
        wasPlaying = true;
        const int spq = seqStepsPerQuarter(o.rate);
        const double ppqPerSample = bpm / 60.0 / sampleRate;
        const double samplesPerStep = sampleRate * 60.0 / bpm / double(spq);
        const double split = 1.0 + std::clamp(double(swing), 0.0, 0.6) * 0.5;
        const int len = std::clamp(pat.length, 1, 16);
        const int nChain = o.chain ? std::clamp(o.chainCount, 1, 8) : 1;
        const int total = len * nChain;

        for (int i = 0; i < numSamples; ++i) {
            if (offCountdown > 0 && --offCountdown == 0 && held >= 0 && !heldSlide) {
                out.push_back({ i, false, held, 0 });
                held = -1;
            }
            // väntande slag (DRA och RATCHET)
            for (int k = 0; k < nPend; ) {
                if (--pend[k].countdown <= 0) {
                    const Pend p = pend[k];
                    pend[k] = pend[--nPend];
                    fire(i, p.note, p.acc, p.slide, p.on, p.cut, p.len, out);
                    if (p.ratLeft > 0 && nPend < kMaxPend) {
                        Pend q = p; q.countdown = p.interval; q.ratLeft = p.ratLeft - 1;
                        if (q.ratLeft > 0) q.slide = false;
                        else q.slide = p.finalSlide;
                        pend[nPend++] = q;
                    }
                } else ++k;
            }
            const double x = (ppqStart + double(i) * ppqPerSample) * double(spq);
            if (x < 0.0) continue;
            const double pair = std::floor(x / 2.0);
            const double frac = x - 2.0 * pair;
            const long long stepAbs = (long long) (2.0 * pair) + (frac >= split ? 1 : 0);
            if (stepAbs == lastStep) continue;
            lastStep = stepAbs;
            playStep(i, stepAbs, pat, len, total, rootNote, gate, samplesPerStep, out, o);
        }
    }

    void allOff(int offset, std::vector<SeqEvent>& out) {
        if (held >= 0) out.push_back({ offset, false, held, 0 });
        held = -1; heldSlide = false; offCountdown = -1; nPend = 0;
    }

private:
    struct Pend { int countdown, note; bool acc, slide, finalSlide, on; float cut; int len, ratLeft, interval; };
    static constexpr int kMaxPend = 8;

    int position(long long c, int total, const SeqOptions& o) const {
        const long long t = total;
        switch (o.direction) {
            case 1: return int(t - 1 - c % t);
            case 2: { if (t < 2) return 0; const long long per = 2 * t - 2, k = c % per; return int(k < t ? k : per - k); }
            case 3: return int(seqHash(c, o.seed) % uint32_t(t));
            default: return int(c % t);
        }
    }

    void playStep(int offset, long long c, const Pattern& pat, int len, int total, int root, float gate,
                  double sps, std::vector<SeqEvent>& out, const SeqOptions& o) {
        const int pos = position(c, total, o);
        const int pi = pos / len, idx = pos % len;
        const int var = o.chain ? (std::clamp(o.chainStart, 0, 7) + pi) % 8 : 0;
        const Pattern& P = o.chain ? o.chain[var] : pat;
        shownStep = idx; shownVar = var;
        Step st = P.s[size_t(idx)];
        // POLYMETER: accent och slide går i egna längder
        if (o.accLen > 0)   st.acc   = P.s[size_t(c % std::clamp(o.accLen, 1, 16))].acc;
        if (o.slideLen > 0) st.slide = P.s[size_t(c % std::clamp(o.slideLen, 1, 16))].slide;
        // SANNOLIKHET
        if (st.on && (st.prob < 100 || o.chance < 1.f)) {
            const float pr = float(st.prob) * 0.01f * std::clamp(o.chance, 0.f, 1.f);
            if (float(seqHash(c, o.seed ^ 0x5bd1e995u) >> 8) * (1.f / 16777216.f) >= pr) st.on = false;
        }
        int semis = st.note + 12 * st.oct;
        if (o.direction == 4) semis = -semis;   // SPEGEL
        int note = root + semis;
        // ARP: tonerna kommer från tangenterna, rytmen (paus, accent, slide) från mönstret
        if (o.arp > 0 && o.held && !o.held->empty() && st.on) note = arpNote(*o.held, o, c);
        note = std::clamp(note, 0, 127);
        const float cut = st.cut >= 0 ? float(st.cut) * 0.01f : -1.f;
        const int r = std::clamp(st.ratch, 1, 4);
        const int interval = std::max(1, int(sps / r));
        const int hitLen = r > 1 ? std::max(1, int(interval * std::clamp(double(gate), 0.1, 0.95))) : std::max(1, int(sps * std::clamp(double(gate), 0.1, 0.95)));
        const int delay = st.nudge > 0 ? int(sps * st.nudge * 0.01) : 0;
        if (delay > 0 && nPend < kMaxPend) {
            pend[nPend++] = { delay, note, st.acc, r > 1 ? false : st.slide, st.slide, st.on, cut, hitLen, r - 1, interval };
            return;
        }
        fire(offset, note, st.acc, r > 1 ? false : st.slide, st.on, cut, hitLen, out);
        if (r > 1 && st.on && nPend < kMaxPend)
            pend[nPend++] = { interval, note, st.acc, r > 2 ? false : st.slide, st.slide, true, cut, hitLen, r - 2, interval };
    }

    int arpNote(const std::vector<int>& keys, const SeqOptions& o, long long c) {
        std::vector<int> k = keys;
        if (o.arp != 5) std::sort(k.begin(), k.end());
        const int n = int(k.size()), oc = std::clamp(o.arpOct, 1, 3), T = n * oc;
        int i = arpPos++;
        int idx;
        switch (o.arp) {
            case 2: idx = T - 1 - i % T; break;
            case 3: { if (T < 2) { idx = 0; break; } const int per = 2 * T - 2, q = i % per; idx = q < T ? q : per - q; break; }
            case 4: idx = int(seqHash(c, o.seed ^ 0x27d4eb2du) % uint32_t(T)); break;
            default: idx = i % T; break;
        }
        return k[size_t(idx % n)] + 12 * (idx / n);
    }

    void fire(int offset, int note, bool acc, bool slide, bool on, float cut, int len, std::vector<SeqEvent>& out) {
        const int prev = held;
        const bool prevSlide = heldSlide;
        if (on) {
            if (prev >= 0 && prevSlide && prev != note) {
                // legato: ny ton först, sedan släpp den gamla -> motorn glider
                out.push_back({ offset, true, note, acc ? 127 : 90, cut });
                out.push_back({ offset, false, prev, 0 });
            } else if (prev >= 0 && prevSlide && prev == note) {
                // samma ton med slide: håll kvar, ingen ny attack
            } else {
                if (prev >= 0) out.push_back({ offset, false, prev, 0 });
                out.push_back({ offset, true, note, acc ? 127 : 90, cut });
            }
            held = note;
            heldSlide = slide;
            offCountdown = slide ? -1 : len;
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
    int shownStep = -1, shownVar = 0;
    Pend pend[kMaxPend] {};
    int nPend = 0;
    int arpPos = 0;
};

} // namespace syra
