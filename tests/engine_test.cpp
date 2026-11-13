// SYRA — snabbtest av ljudmotorn, körs i GitHub Actions före paketering.
// Kollar att alla filter, alla presets och sekvenseraren ger ljud utan NaN eller skenande nivåer.
#include "../Source/dsp/SyraPresets.h"
#include "../Source/dsp/SyraVav.h"
#include <cstdio>
#include <cmath>
#include <string>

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

    // SYRA 2: ÅLDER. Helt åldrad maskin med alla filter: ändliga värden, ljud, och tyst efter släppt ton.
    {
        for (int ft = 0; ft < int(FilterType::Count); ++ft) {
            SyraEngine eng; eng.prepare(44100); eng.setTempo(130);
            SyraParams p; p.age = 1.f; p.analog = 1.f; p.filterType = FilterType(ft); p.resonance = 0.95f; p.accent = 1.f;
            eng.setParams(p);
            std::vector<float> L(441), R(441);
            bool finite = true; float pk = 0.f;
            for (int k = 0; k < 40; ++k) {
                if (k % 4 == 0) eng.noteOn(36 + (k % 8), k % 8 ? 100 : 80);
                if (k % 4 == 2) eng.noteOff(36 + ((k - 2) % 8));
                eng.process(L.data(), R.data(), 441);
                for (int i = 0; i < 441; ++i) { finite = finite && std::isfinite(L[i]) && std::isfinite(R[i]); pk = std::max(pk, std::abs(L[i])); }
            }
            check(finite && pk > 0.01f && pk <= 1.0f, "ålder: nivå");
            eng.allNotesOff();
            float tail = 0.f;
            for (int k = 0; k < 600; ++k) { eng.process(L.data(), R.data(), 441); if (k > 500) for (int i = 0; i < 441; ++i) tail = std::max(tail, std::abs(L[i])); }
            check(tail < 0.003f, "ålder: tyst efter släppt ton");
        }
    }

    // SYRA 2: VÄVEN. Tre moduler, allt uppvridet: ändliga nivåer, slingorna ändras,
    // och samma takt ger samma slingor efter ett hopp i låten.
    {
        const auto& presets = factoryPresets();
        Vav vav;
        std::mt19937 rng(7);
        Pattern b = presets[0].sound.pat, l;
        randomizePattern(l, bankStyle(0), rng);
        vav.setBase(0, presets[0].sound.pat);
        vav.setBase(1, b); shiftPattern(b, 1); vav.setBase(1, b);
        vav.setBase(2, l);
        VavParams vp; vp.flata = 0.7f; vp.smitta = 1.f; vp.upplosning = 1.f; vp.mutation = 0.8f; vp.minne = 0.3f;
        vp.on = { true, true, true }; vp.cycleBars = 8;
        std::array<SyraEngine, 3> eng;
        std::array<SeqClock, 3> clk;
        for (int m = 0; m < 3; ++m) {
            eng[m].prepare(44100); eng[m].setTempo(128);
            SyraParams p = presets[size_t(m * 7)].sound.p; p.filterType = FilterType(m * 2);
            eng[m].setParams(p); clk[m].reset();
        }
        const double bpm = 128.0; const int blk = 256;
        std::vector<float> L(blk), R(blk);
        std::vector<SeqEvent> ev;
        bool finite = true; float pk = 0.f; int changed = 0;
        std::string at20;
        double ppq = 0.0;
        for (int i = 0; i < int(44100 * 60.0 / bpm * 4 * 24 / blk); ++i) {
            const double ppqEnd = ppq + blk / 44100.0 * bpm / 60.0;
            vav.update(ppqEnd / 4.0, vp, bankStyle(0));
            if (long(ppqEnd / 4.0) == 20 && at20.empty()) at20 = vav.liveOf(1).toString();
            if (vav.liveOf(0).toString() != presets[0].sound.pat.toString()) ++changed;
            float mix = 0.f;
            for (int m = 0; m < 3; ++m) {
                ev.clear();
                clk[m].process(blk, 44100, bpm, ppq, true, vav.liveOf(m), 36 + 12 * (m == 1), 0.f, 0.5f, ev);
                int done = 0;
                for (auto& e : ev) {
                    if (e.offset > done) { eng[m].process(L.data() + done, R.data() + done, e.offset - done); done = e.offset; }
                    if (e.on) eng[m].noteOn(e.note, e.vel); else eng[m].noteOff(e.note);
                }
                if (blk > done) eng[m].process(L.data() + done, R.data() + done, blk - done);
                for (int k = 0; k < blk; ++k) {
                    if (!std::isfinite(L[k]) || !std::isfinite(R[k])) finite = false;
                    mix = std::max(mix, std::abs(L[k]) * vav.volumeOf(m));
                }
                if (vav.volumeOf(m) < 0.f || vav.volumeOf(m) > 1.001f) finite = false;
            }
            pk = std::max(pk, mix);
            ppq = ppqEnd;
        }
        check(finite, "väven: ändliga värden");
        check(pk > 0.01f && pk <= 1.0f, "väven: nivå");
        check(changed > 100, "väven: slingorna förändras");
        // hopp tillbaka till takt 20: samma slinga som förra gången
        vav.update(20.0, vp, bankStyle(0));
        check(vav.liveOf(1).toString() == at20, "väven: samma takt ger samma slinga");
        // allt avstängt: slingan är originalet
        VavParams off; off.minne = 1.f;
        vav.invalidate();
        vav.update(3.0, off, bankStyle(0));
        int same = 0;
        for (int k = 0; k < 16; ++k) same += vav.liveOf(0).s[size_t(k)].note == presets[0].sound.pat.s[size_t(k)].note;
        check(same >= 12, "väven: av = nära originalet");
    }

    std::printf("%s (%d fel)\n", fails ? "TESTET MISSLYCKADES" : "Allt OK", fails);
    return fails ? 1 : 0;
}
