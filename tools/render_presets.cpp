// SYRA — renderar fabrikspresets genom samma sekvenserarklocka som pluginet använder.
// ./syra_presets ut_mapp [alla]   (utan "alla": första presetet i varje bank)
#include "../Source/dsp/SyraPresets.h"
#include <cstdio>
#include <fstream>
#include <string>
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

using namespace syra;

static void writeWav24(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    std::ofstream f(path, std::ios::binary);
    const uint32_t n = uint32_t(L.size()), dataBytes = n * 6;
    auto w32 = [&](uint32_t v) { f.write((const char*) &v, 4); };
    auto w16 = [&](uint16_t v) { f.write((const char*) &v, 2); };
    f.write("RIFF", 4); w32(36 + dataBytes); f.write("WAVE", 4);
    f.write("fmt ", 4); w32(16); w16(1); w16(2); w32(uint32_t(sr)); w32(uint32_t(sr * 6)); w16(6); w16(24);
    f.write("data", 4); w32(dataBytes);
    for (uint32_t i = 0; i < n; ++i)
        for (float v : { L[i], R[i] }) {
            const int32_t q = int32_t(std::lround(double(clampf(v, -1.f, 1.f)) * 8388607.0));
            const char b3[3] = { char(q & 0xff), char((q >> 8) & 0xff), char((q >> 16) & 0xff) };
            f.write(b3, 3);
        }
}

// Kör en preset som pluginet gör: klocka -> MIDI-händelser -> motor
static std::pair<float, bool> renderPreset(const SyraPreset& pr, const std::string& file, int sr, double bpm, int bars) {
    SyraEngine eng; eng.prepare(sr); eng.setTempo(bpm);
    SyraParams p = pr.sound.p;
    applyMacros(p, pr.sound.squelch, pr.sound.dubb, pr.sound.brann);
    eng.setParams(p);
    SeqClock clk; clk.reset();
    const int block = 256;
    const long total = long(bars * 4 * 60.0 / bpm * sr) + sr;
    std::vector<float> L(static_cast<size_t>(total)), R(static_cast<size_t>(total));
    std::vector<SeqEvent> ev;
    double ppq = 0.0;
    const int root = 36 + pr.sound.transpose;
    long pos = 0;
    while (pos < total) {
        const int n = int(std::min<long>(block, total - pos));
        ev.clear();
        const bool playing = pos < total - sr;
        clk.process(n, sr, bpm, ppq, playing, pr.sound.pat, root, pr.sound.swing, pr.sound.gate, ev);
        int done = 0;
        for (const auto& e : ev) {
            if (e.offset > done) { eng.process(&L[size_t(pos + done)], &R[size_t(pos + done)], e.offset - done); done = e.offset; }
            if (e.on) eng.noteOn(e.note, e.vel); else eng.noteOff(e.note);
        }
        if (n > done) eng.process(&L[size_t(pos + done)], &R[size_t(pos + done)], n - done);
        pos += n;
        ppq += n * bpm / 60.0 / sr;
    }
    float peak = 0; bool bad = false;
    for (size_t i = 0; i < L.size(); ++i) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { bad = true; L[i] = R[i] = 0; }
        peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
    }
    if (!file.empty()) writeWav24(file, L, R, sr);
    return { peak, bad };
}

int main(int argc, char** argv) {
#if defined(__SSE__) || defined(_M_X64)
    _mm_setcsr(_mm_getcsr() | 0x8040);
#endif
    const std::string dir = argc > 1 ? argv[1] : ".";
    const bool all = argc > 2 && std::string(argv[2]) == "alla";
    const auto& ps = factoryPresets();
    int bad = 0;
    for (size_t i = 0; i < ps.size(); ++i) {
        const auto& pr = ps[i];
        const bool write = all || (i % 10 == 0);
        char fn[256];
        std::snprintf(fn, sizeof fn, "%s/%03zu_%s_%s.wav", dir.c_str(), i + 1, bankNames()[size_t(pr.bank)].c_str(), pr.name.c_str());
        auto r = renderPreset(pr, write ? std::string(fn) : std::string(), 44100, 128.0, write ? 8 : 2);
        if (r.second || r.first < 0.01f) { ++bad; std::printf("PROBLEM %s peak %.3f %s\n", pr.name.c_str(), r.first, r.second ? "NaN" : ""); }
    }
    std::printf("%zu presets kontrollerade, %d problem\n", ps.size(), bad);
    return bad ? 1 : 0;
}
