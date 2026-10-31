// SYRA — snabbtest av ljudmotorn, körs i GitHub Actions före paketering.
// Kollar att alla filter, alla presets och sekvenseraren ger ljud utan NaN eller skenande nivåer.
#include "../Source/dsp/SyraPresets.h"
#include <cstdio>

using namespace syra;

static int fails = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FEL: %s\n", what); ++fails; }
}

static float runSound(const SyraSound& s, double bpm, int bars, bool& finite) {
    SyraEngine eng; eng.prepare(44100); eng.setTempo(bpm);
    SyraParams p = s.p;
    applyMacros(p, s.squelch, s.dubb, s.brann);
    eng.setParams(p);
    SeqClock clk; clk.reset();
    std::vector<SeqEvent> ev;
    std::vector<float> L(256), R(256);
    double ppq = 0.0;
    float peak = 0.f;
    finite = true;
    const long total = long(bars * 4 * 60.0 / bpm * 44100);
    for (long pos = 0; pos < total; pos += 256) {
        ev.clear();
        clk.process(256, 44100, bpm, ppq, true, s.pat, 36, s.swing, s.gate, ev);
        int done = 0;
        for (const auto& e : ev) {
            if (e.offset > done) { eng.process(L.data() + done, R.data() + done, e.offset - done); done = e.offset; }
            if (e.on) eng.noteOn(e.note, e.vel); else eng.noteOff(e.note);
        }
        if (done < 256) eng.process(L.data() + done, R.data() + done, 256 - done);
        for (int i = 0; i < 256; ++i) {
            if (!std::isfinite(L[size_t(i)]) || !std::isfinite(R[size_t(i)])) finite = false;
            peak = std::max(peak, std::max(std::fabs(L[size_t(i)]), std::fabs(R[size_t(i)])));
        }
        ppq += 256 * bpm / 60.0 / 44100;
    }
    return peak;
}

int main() {
    // 1. Alla filter, låg och full resonans, alla pH-ändar
    for (int f = 0; f < int(FilterType::Count); ++f)
        for (float reso : { 0.f, 1.f })
            for (float ph : { 0.f, 7.f, 14.f }) {
                SyraSound s = factoryPresets()[0].sound;
                s.p.filterType = FilterType(f);
                s.p.resonance = reso;
                s.p.syrahaltPH = ph;
                bool finite;
                const float pk = runSound(s, 130.0, 2, finite);
                char what[96];
                std::snprintf(what, sizeof what, "filter %s reso %.0f pH %.0f (peak %.3f)", filterName(FilterType(f)), reso, ph, pk);
                check(finite, what);
                check(pk > 0.01f && pk <= 1.0f, what);
            }

    // 2. Alla fabrikspresets
    for (const auto& pr : factoryPresets()) {
        bool finite;
        const float pk = runSound(pr.sound, 128.0, 2, finite);
        check(finite && pk > 0.01f && pk <= 1.0f, pr.name.c_str());
    }

    // 3. Mönster sparas och läses tillbaka exakt
    for (const auto& pr : factoryPresets()) {
        Pattern back;
        check(back.fromString(pr.sound.pat.toString()) && back.toString() == pr.sound.pat.toString(), "mönster-sparning");
    }

    // 4. Sekvenseraren: 16 steg på en takt ger rätt antal toner
    {
        Pattern p = Pattern::fromShort("0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0");
        SeqClock clk; clk.reset();
        std::vector<SeqEvent> ev;
        const double bpm = 120.0;
        const int n = int(4 * 60.0 / bpm * 44100);   // exakt en takt
        clk.process(n, 44100, bpm, 0.0, true, p, 36, 0.f, 0.5f, ev);
        int ons = 0;
        for (auto& e : ev) if (e.on) ++ons;
        check(ons == 16, "16 toner per takt");
    }

    std::printf("%s (%d fel)\n", fails ? "TESTET MISSLYCKADES" : "Allt OK", fails);
    return fails ? 1 : 0;
}
