// SYRA — snabbtest av ljudmotorn, körs i GitHub Actions före paketering.
// Kollar att alla filter, alla presets och sekvenseraren ger ljud utan NaN eller skenande nivåer.
#include "../Source/dsp/SyraPresets.h"
#include "../Source/dsp/SyraVav.h"
#include "../Source/dsp/SyraMod.h"
#include "old/SyraEngine_old.h"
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

// ---- SYRA 2-hjälp: kör en motor (ny eller gammal) med ett mönster i 'bars' takter
template <class Eng, class P>
static std::vector<float> render(const P& p, const Pattern& pat, float swing, float gate, int bars, double bpm = 130.0) {
    Eng eng; eng.prepare(44100); eng.setTempo(bpm); eng.setParams(p);
    SeqClock clk; clk.reset();
    std::vector<SeqEvent> ev; std::vector<float> L(256), R(256), out;
    double ppq = 0.0;
    const long total = long(bars * 4 * 60.0 / bpm * 44100);
    for (long pos = 0; pos < total; pos += 256) {
        ev.clear();
        clk.process(256, 44100, bpm, ppq, true, pat, 36, swing, gate, ev);
        int done = 0;
        for (const auto& e : ev) {
            if (e.offset > done) { eng.process(L.data() + done, R.data() + done, e.offset - done); done = e.offset; }
            if (e.on) eng.noteOn(e.note, e.vel); else eng.noteOff(e.note);
        }
        if (done < 256) eng.process(L.data() + done, R.data() + done, 256 - done);
        out.insert(out.end(), L.begin(), L.end());
        ppq += 256 * bpm / 60.0 / 44100;
    }
    return out;
}
static syra_old::SyraParams toOld(const SyraParams& n) {
    syra_old::SyraParams o;
    o.tune = n.tune; o.waveform = n.waveform; o.filterType = n.filterType; o.cutoff = n.cutoff; o.resonance = n.resonance;
    o.envMod = n.envMod; o.decay = n.decay; o.filterDrive = n.filterDrive; o.accent = n.accent; o.wow = n.wow; o.slideTime = n.slideTime;
    o.subLevel = n.subLevel; o.subOctave = n.subOctave; o.doubleVoice = n.doubleVoice; o.detune = n.detune; o.width = n.width;
    o.distMix = n.distMix; o.distAmount = n.distAmount; o.distTone = n.distTone; o.delayMix = n.delayMix; o.delayBeats = n.delayBeats;
    o.delayFeedback = n.delayFeedback; o.delayTone = n.delayTone; o.roomMix = n.roomMix; o.roomSize = n.roomSize;
    o.syrahaltPH = n.syrahaltPH; o.analog = n.analog; o.age = n.age; o.volume = n.volume;
    return o;
}
static float peakOf(const std::vector<float>& v) { float m = 0; for (float x : v) m = std::max(m, std::fabs(x)); return m; }
static bool allFinite(const std::vector<float>& v) { for (float x : v) if (!std::isfinite(x)) return false; return true; }
static double lowEnergy(const std::vector<float>& v, float hz) {
    OnePoleLP a, b; a.setHz(hz, 44100); b.setHz(hz, 44100);
    double e = 0; for (float x : v) { const float y = b.process(a.process(x)); e += double(y) * y; } return e;
}
static double diffOf(const std::vector<float>& a, const std::vector<float>& b) {
    double d = 0; for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) d = std::max(d, double(std::fabs(a[i] - b[i]))); return d;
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

    // ---- SYRA 2: SAMMA. Alla fabriksljud låter sampel för sampel som innan, när de nya rattarna står i vila.
    {
        double worst = 0; int n = 0;
        for (const auto& pr : factoryPresets()) {
            if (pr.bank >= 12) continue;   // de tre nya bankerna använder de nya rattarna
            SyraParams p = pr.sound.p; applyMacros(p, pr.sound.squelch, pr.sound.dubb, pr.sound.brann);
            p.motor = 1;   // SYRA 3: gamla motorn finns kvar som MOTOR = SYRA 2
            const auto a = render<SyraEngine>(p, pr.sound.pat, pr.sound.swing, pr.sound.gate, 1);
            const auto b = render<syra_old::SyraEngine>(toOld(p), pr.sound.pat, pr.sound.swing, pr.sound.gate, 1);
            worst = std::max(worst, diffOf(a, b)); ++n;
        }
        std::printf("SAMMA    %d ljud, största skillnad %.2e\n", n, worst);
        check(worst == 0.0, "samma: de gamla ljuden är oförändrade");
    }

    // ---- SYRA 2: DJÄVUL. Varje modd för sig och alla på en gång: ändliga värden, ljudet ändras, ingen topp.
    {
        const auto& pr = factoryPresets()[3];
        SyraParams base = pr.sound.p; applyMacros(base, pr.sound.squelch, pr.sound.dubb, pr.sound.brann);
        const auto ref = render<SyraEngine>(base, pr.sound.pat, pr.sound.swing, pr.sound.gate, 2);
        const char* names[5] = { "filter-fm", "accentsvep", "muffler", "vca-decay", "alla" };
        for (int k = 0; k < 5; ++k) {
            for (int ft = 0; ft < int(FilterType::Count); ++ft) {
                SyraParams p = base; p.filterType = FilterType(ft); p.resonance = 0.95f;
                SyraParams r = p;
                if (k == 0 || k == 4) p.dfFilterFM = 1.f;
                if (k == 1 || k == 4) p.dfSweep = 1.f;
                if (k == 2 || k == 4) p.dfMuffler = 1.f;
                if (k == 3 || k == 4) p.dfAmpDecay = 0.1f;
                const auto a = render<SyraEngine>(p, pr.sound.pat, pr.sound.swing, pr.sound.gate, 2);
                const auto b = render<SyraEngine>(r, pr.sound.pat, pr.sound.swing, pr.sound.gate, 2);
                char what[96]; std::snprintf(what, sizeof what, "djävul %s, filter %s (topp %.2f)", names[k], filterName(FilterType(ft)), peakOf(a));
                check(allFinite(a) && peakOf(a) <= 1.f && peakOf(a) > 0.01f, what);
                check(diffOf(a, b) > 1.0e-3, what);
            }
        }
        (void) ref;
        std::printf("DJÄVUL   fyra moddar x %d filter testade\n", int(FilterType::Count));
    }

    // ---- SYRA 2: GRUND. Mer botten, ingen topp, tyst när tonen släppts, alla former och längder.
    {
        const auto& pr = factoryPresets()[0];
        SyraParams p = pr.sound.p; applyMacros(p, pr.sound.squelch, pr.sound.dubb, pr.sound.brann);
        const auto a = render<SyraEngine>(p, pr.sound.pat, pr.sound.swing, pr.sound.gate, 2);
        double gain = 0; bool ok = true;
        for (float ton : { 0.f, 0.5f, 1.f })
            for (float len : { 0.f, 0.5f, 1.f })
                for (int oc : { 0, 1, 2 }) {
                    SyraParams q = p; q.grund = 1.f; q.grundTon = ton; q.grundLen = len; q.grundOct = oc; q.grundKnapp = 1.f; q.grundDrive = 1.f;
                    const auto b = render<SyraEngine>(q, pr.sound.pat, pr.sound.swing, pr.sound.gate, 2);
                    ok = ok && allFinite(b) && peakOf(b) <= 1.f;
                    if (ton == 0.f && len == 1.f && oc == 1) gain = lowEnergy(b, 150.f) / std::max(1e-12, lowEnergy(a, 150.f));
                }
        std::printf("GRUND    botten x%.1f\n", gain);
        check(ok, "grund: ändligt och ingen topp");
        check(gain > 2.0, "grund: mer botten");
        SyraEngine eng; eng.prepare(44100); SyraParams q; q.grund = 1.f; eng.setParams(q);
        std::vector<float> L(441), R(441);
        eng.noteOn(36, 100); for (int k = 0; k < 20; ++k) eng.process(L.data(), R.data(), 441);
        eng.noteOff(36); float tail = 0;
        for (int k = 0; k < 400; ++k) { eng.process(L.data(), R.data(), 441); if (k > 300) for (float x : L) tail = std::max(tail, std::fabs(x)); }
        check(tail < 0.002f, "grund: tyst efter släppt ton");
    }

    // ---- SYRA 2: LÅS. Låsta steg överlever slump och mutation, och sparas. Utan lås blir slumpen som förut.
    {
        std::mt19937 r1(42), r2(42);
        Pattern a = Pattern::fromShort("0A 3 5S 7 0 10 0A 3S 0 5 7 0A 3 10S 0 7"), b = a;
        b.s[3].lock = true; b.s[3].note = 11; b.s[9].lock = true; b.s[9].on = false;
        const Step keep3 = b.s[3], keep9 = b.s[9];
        randomizePattern(a, bankStyle(0), r1);
        randomizePattern(b, bankStyle(0), r2);
        bool same = true;
        for (int k = 0; k < 3; ++k) same = same && a.s[size_t(k)].note == b.s[size_t(k)].note && a.s[size_t(k)].acc == b.s[size_t(k)].acc;
        check(b.s[3].note == keep3.note && b.s[3].lock && b.s[9].on == keep9.on, "lås: slumpen rör inte låsta steg");
        check(same, "lås: stegen före första låset blir som utan lås");
        for (int i = 0; i < 50; ++i) mutatePattern(b, bankStyle(0), r2, 4);
        check(b.s[3].note == keep3.note && b.s[9].on == keep9.on, "lås: mutation rör inte låsta steg");
        Pattern back; back.fromString(b.toString());
        check(back.s[3].lock && back.s[9].lock && ! back.s[0].lock, "lås: sparas och läses tillbaka");
        int newBanks = 0; for (const auto& pr : factoryPresets()) newBanks += pr.bank >= 12 && pr.bank < 15;
        std::printf("LÅS      ok, %d presets totalt, %d i de nya bankerna\n", int(factoryPresets().size()), newBanks);
        check(newBanks == 30, "30 nya ljud");
    }

    // ---- SYRA 3: ÄKTA och DJÄVUL. Alla ljud, kalibreringen i ytterlägen, vibrato, trasig: ändligt och ingen topp.
    {
        int n = 0; float worst = 0.f;
        auto run = [&](const SyraParams& p, const Pattern& pat, const char* what) {
            const auto a = render<SyraEngine>(p, pat, 0.f, 0.55f, 1);
            float pk = 0.f; bool fin = true;
            for (float x : a) { fin = fin && std::isfinite(x); pk = std::max(pk, std::fabs(x)); }
            check(fin && pk > 0.01f && pk <= 1.0f, what); worst = std::max(worst, pk); ++n;
        };
        for (int m : { 0, 2 })
            for (const auto& pr : factoryPresets()) {
                SyraParams p = pr.sound.p; applyMacros(p, pr.sound.squelch, pr.sound.dubb, pr.sound.brann);
                p.motor = m; run(p, pr.sound.pat, pr.name.c_str());
            }
        const Pattern pat = Pattern::fromShort("0A 0 12S 0 3A 0 -10S 0 0A 7 0S 12 0A 3S 5 0");
        for (int m : { 0, 2 })
            for (float t : { 0.f, 1.f })
                for (float r : { 0.f, 1.f }) {
                    SyraParams p; p.motor = m; p.resonance = r; p.cutoff = 1.f - t; p.envMod = t; p.filterDrive = t;
                    p.kal.vcf = p.kal.res = p.kal.acc = p.kal.env = p.kal.decay = p.kal.slide = p.kal.pw = p.kal.saw = p.kal.bleed = t;
                    p.vibDepth = t; p.vibRate = 1.f - t; p.trasig = t; p.analog = t; p.age = t;
                    run(p, pat, "äkta: ytterlägen");
                }
        // TRASIG ändrar ljudet, TRASIG = 0 gör det inte
        {
            SyraParams p; const auto a = render<SyraEngine>(p, pat, 0.f, 0.55f, 2);
            p.trasig = 1.f;   const auto b = render<SyraEngine>(p, pat, 0.f, 0.55f, 2);
            check(diffOf(a, b) > 1e-3, "trasig: ändrar ljudet");
        }
        std::printf("ÄKTA     %d körningar, största topp %.2f\n", n, worst);
    }

    // ---- SYRA 3: SEKVENSERAREN
    {
        auto countOns = [](const Pattern& p, const SeqOptions& o, double bars, int* maxNote = nullptr) {
            SeqClock clk; clk.reset(); std::vector<SeqEvent> ev;
            const double bpm = 120.0; const int n = int(bars * 4 * 60.0 / bpm * 44100);
            for (int pos = 0; pos < n; pos += 256)
                clk.process(std::min(256, n - pos), 44100, bpm, pos / 44100.0 * bpm / 60.0, true, p, 36, 0.f, 0.5f, ev, o);
            int ons = 0; for (auto& e : ev) if (e.on) { ++ons; if (maxNote) *maxNote = std::max(*maxNote, e.note); }
            return ons;
        };
        const Pattern all = Pattern::fromShort("0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0");
        const int rates[5] = { 8, 12, 16, 24, 32 };
        for (int r = 0; r < 5; ++r) { SeqOptions o; o.rate = r; check(countOns(all, o, 1) == rates[r], "seq: steglängd ger rätt antal toner"); }
        { SeqOptions o; o.chance = 0.f; check(countOns(all, o, 1) == 0, "seq: sannolikhet 0 = tyst"); }
        { SeqOptions o; o.chance = 0.5f; const int c = countOns(all, o, 4); check(c > 16 && c < 48, "seq: sannolikhet 50 % ungefär hälften"); }
        { Pattern p = all; for (auto& t : p.s) t.ratch = 3; SeqOptions o; check(countOns(p, o, 1) == 48, "seq: ratchet 3 = tre slag per steg"); }
        { Pattern p = all; for (auto& t : p.s) t.nudge = 50; SeqOptions o; check(countOns(p, o, 1.05) == countOns(all, o, 1.05), "seq: dra flyttar men tappar inga toner"); }
        { Pattern p = Pattern::fromShort("0 1 2 3 4 5 6 7 8 9 10 11 12 0 0 0"); SeqOptions o; o.direction = 1;
          SeqClock clk; clk.reset(); std::vector<SeqEvent> ev; clk.process(2000, 44100, 120, 0.0, true, p, 36, 0.f, 0.5f, ev, o);
          check(!ev.empty() && ev[0].note == 36, "seq: baklänges börjar på sista steget"); }
        { SeqOptions o; std::vector<int> keys { 48, 52, 55 }; o.arp = 1; o.arpOct = 2; o.held = &keys; int mx = 0;
          countOns(all, o, 1, &mx); check(mx == 55 + 12, "seq: arp upp två oktaver"); }
        { std::array<Pattern, 8> ch; for (int v = 0; v < 8; ++v) ch[size_t(v)] = Pattern::fromShort(std::to_string(v) + " " + std::to_string(v));
          for (auto& c : ch) c.length = 2;
          SeqOptions o; o.chain = ch.data(); o.chainStart = 2; o.chainCount = 3; int mx = 0;
          countOns(ch[0], o, 1, &mx); check(mx == 36 + 4, "seq: kedja A-H spelar rätt varianter"); }
        { Pattern p = all; p.s[3].prob = 40; p.s[5].ratch = 2; p.s[7].nudge = 25; p.s[9].cut = 70; Pattern b; b.fromString(p.toString());
          check(b.toString() == p.toString() && b.s[9].cut == 70 && b.s[5].ratch == 2, "seq: nya stegfält sparas");
          Pattern old; check(old.fromString(factoryPresets()[0].sound.pat.toString()) && old.toString() == factoryPresets()[0].sound.pat.toString(), "seq: gamla mönster sparas likadant"); }
        { Pattern p = Pattern::fromShort("0 3 7 12"); transposePattern(p, 2); check(p.s[1].note == 5 && p.s[3].note == 2 && p.s[3].oct == 1, "seq: flytta upp"); }
        std::printf("SEKV     steglängder, sannolikhet, ratchet, dra, riktning, arp, kedja, sparning testade\n");
    }

    // ---- SYRA 3: MODULATION, SVEP, PUMP
    {
        ModParams mp; SyraMod mod;
        mp.slot[0] = { 0, 4, 1.f, int(ModDest::Cutoff), 1.f };
        float lo = 1.f, hi = 0.f;
        for (int k = 0; k < 64; ++k) { mod.update(mp, k * 0.0625, 0.01, 1); SyraParams p; p.cutoff = 0.5f; mod.apply(p, mp); lo = std::min(lo, p.cutoff); hi = std::max(hi, p.cutoff); }
        check(lo < 0.1f && hi > 0.9f, "mod: sinus på cutoff sveper hela vägen");
        for (int sh = 0; sh < int(ModShape::Count); ++sh) for (int r = 0; r < 10; ++r) {
            mp.slot[1] = { sh, r, 3.f, int(ModDest::Tonhojd), -0.7f };
            for (int k = 0; k < 50; ++k) { mod.update(mp, k * 0.37, 0.02, 9); SyraParams p; mod.apply(p, mp); check(std::isfinite(p.tune) && std::fabs(p.tune) <= 24.f, "mod: alla former och takter ger rimliga värden"); }
        }
        ModParams sv; sv.svep = 1.f; sv.svepLen = 0; float prev = -1.f; bool up = true;
        for (int bar = 0; bar < 8; ++bar) { mod.update(sv, bar * 4.0 + 0.1, 0.01, 1); SyraParams p; p.cutoff = 0.3f; mod.apply(p, sv); up = up && p.cutoff >= prev; prev = p.cutoff; }
        check(up, "svep: öppnar takt för takt över 8 takter");
        ModParams pu; pu.pump = 1.f;
        const float g0 = SyraMod::pumpGain(pu, 1.021), g1 = SyraMod::pumpGain(pu, 1.9);
        check(g0 < 0.1f && g1 > 0.9f, "pump: duckar på slaget och kommer tillbaka");
        check(SyraMod::pumpGain(ModParams(), 1.01) == 1.f, "pump: av = ingen ändring");
        std::printf("MOD      modulatorer, svep och pump testade\n");
    }

    // ---- SYRA 3: EFFEKTER. Alla distmodeller, komp före/efter, alla effekter i olika ordning: ändligt och ingen topp.
    {
        const Pattern pat = Pattern::fromShort("0A 0 12S 0 3A 0 -10S 0 0A 7 0S 12 0A 3S 5 0");
        int n = 0; float worst = 0.f;
        auto run = [&](const SyraParams& p, const char* what) {
            const auto a = render<SyraEngine>(p, pat, 0.f, 0.55f, 1);
            float pk = 0.f; bool fin = true;
            for (float x : a) { fin = fin && std::isfinite(x); pk = std::max(pk, std::fabs(x)); }
            check(fin && pk > 0.01f && pk <= 1.0f, what); worst = std::max(worst, pk); ++n;
        };
        for (int t = 0; t < int(DistType::Count); ++t)
            for (float a : { 0.f, 0.5f, 1.f }) {
                SyraParams p; p.distType = t; p.distMix = 1.f; p.distAmount = a; p.distTone = a; p.komp = a; p.kompPos = t & 1;
                run(p, distTypeName(t));
            }
        for (int r = 0; r < 4; ++r) {
            SyraParams p; p.chorusMix = p.flangMix = p.fasMix = 1.f; p.flangFb = p.fasFb = 1.f; p.limit = 1.f;
            p.eqLow = 1.f; p.eqMid = 0.f; p.eqHigh = 1.f; p.delayMix = 0.6f; p.roomMix = 0.5f;
            for (int i = 0; i < 5; ++i) p.fxOrder[size_t(i)] = 1 + (i * 3 + r * 2) % (int(FxType::Count) - 1);
            run(p, "effekter: alla på, olika ordning");
        }
        std::printf("EFFEKTER %d körningar, största topp %.2f\n", n, worst);
    }

    std::printf("%s (%d fel)\n", fails ? "TESTET MISSLYCKADES" : "Allt OK", fails);
    return fails ? 1 : 0;
}
