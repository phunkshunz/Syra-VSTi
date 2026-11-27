// SYRA 3 — lyssningsfiler för ÄKTA-motorn. Bygg:  g++ -O2 -std=c++17 tools/render_akta.cpp -o syra_akta
// Kör:  ./syra_akta <mapp>   -> skriver WAV-filer och skriver ut nivåer/CPU per fil
#include "../Source/dsp/SyraEngine.h"
#include "../Source/dsp/SyraPattern.h"
#include "../Source/dsp/SyraMod.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

using namespace syra;

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int fs) {
    std::ofstream f(path, std::ios::binary);
    const uint32_t n = uint32_t(L.size()), dataBytes = n * 4;
    auto w32 = [&](uint32_t v) { f.write((const char*) &v, 4); };
    auto w16 = [&](uint16_t v) { f.write((const char*) &v, 2); };
    f.write("RIFF", 4); w32(36 + dataBytes); f.write("WAVE", 4);
    f.write("fmt ", 4); w32(16); w16(1); w16(2); w32(uint32_t(fs)); w32(uint32_t(fs) * 4); w16(4); w16(16);
    f.write("data", 4); w32(dataBytes);
    for (uint32_t i = 0; i < n; ++i) {
        const int16_t a = int16_t(std::lround(clampf(L[i], -1.f, 1.f) * 32767.f));
        const int16_t b = int16_t(std::lround(clampf(R[i], -1.f, 1.f) * 32767.f));
        f.write((const char*) &a, 2); f.write((const char*) &b, 2);
    }
}

// mod(params, takt 0..1 genom filen) körs varje block, så rattar kan svepas
using Mod = std::function<void(SyraParams&, double)>;

static void render(const std::string& dir, const std::string& name, SyraParams p, const std::string& line,
                   double bpm, int bars, Mod mod = nullptr, float swing = 0.f, float gate = 0.55f,
                   const ModParams* pumpP = nullptr, const SeqOptions* so = nullptr) {
    const int fs = 44100, blk = 128;
    SyraEngine eng; eng.prepare(fs); eng.setTempo(bpm); eng.setParams(p);
    const Pattern pat = Pattern::fromShort(line);
    SeqClock clk; clk.reset();
    std::vector<SeqEvent> ev;
    const long total = long(bars * 4 * 60.0 / bpm * fs) + fs;   // + 1 s svans
    const long playLen = total - fs;
    std::vector<float> L(static_cast<size_t>(total)), R(static_cast<size_t>(total));
    double ppq = 0.0;
    const auto t0 = std::chrono::steady_clock::now();
    for (long pos = 0; pos < total; pos += blk) {
        const int nn = int(std::min<long>(blk, total - pos));
        if (mod) { SyraParams q = p; mod(q, double(pos) / double(playLen)); eng.setParams(q); }
        ev.clear();
        if (so) clk.process(nn, fs, bpm, ppq, pos < playLen, pat, 36, swing, gate, ev, *so);
        else clk.process(nn, fs, bpm, ppq, pos < playLen, pat, 36, swing, gate, ev);
        int done = 0;
        for (const auto& e : ev) {
            if (e.offset > done) { eng.process(&L[size_t(pos + done)], &R[size_t(pos + done)], e.offset - done); done = e.offset; }
            if (e.on) { eng.setStepCutoff(e.cut); eng.noteOn(e.note, e.vel); } else eng.noteOff(e.note);
        }
        if (done < nn) eng.process(&L[size_t(pos + done)], &R[size_t(pos + done)], nn - done);
        if (pumpP) for (int k = 0; k < nn; ++k) {
            const float g = SyraMod::pumpGain(*pumpP, ppq + k * bpm / 60.0 / fs);
            L[size_t(pos + k)] *= g; R[size_t(pos + k)] *= g;
        }
        ppq += nn / double(fs) * bpm / 60.0;
    }
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    double peak = 0, sum = 0; bool finite = true;
    for (size_t i = 0; i < L.size(); ++i) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) finite = false;
        peak = std::max(peak, double(std::fabs(L[i]))); sum += double(L[i]) * L[i];
    }
    const double rms = std::sqrt(sum / double(L.size()));
    std::printf("%-28s topp %5.2f  rms %6.1f dB  cpu %4.1f %%  %s\n", name.c_str(), peak, 20 * std::log10(rms + 1e-9),
                100.0 * sec / (double(total) / fs), finite ? "" : "NaN!");
    writeWav(dir + "/" + name + ".wav", L, R, fs);
}

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : ".";
    const std::string acid  = "0A 0 12S 0 3A 0 -10S 0 0A 7 0S 12 0A 3S 5 0";
    const std::string roll  = "0 0A 0 0 0S 12A 0 0 3 0A 0S 0 -10 0A 0 7S";
    const std::string slow  = "0AS 0 - 0A 12S 0 - 3A 0S 0 - 0A 7S 5 - 0A";

    SyraParams base; base.cutoff = 0.25f; base.resonance = 0.82f; base.envMod = 0.6f; base.decay = 0.35f;
    base.accent = 0.75f; base.analog = 0.5f; base.volume = 0.8f;

    auto sweep = [](SyraParams& q, double t) { q.cutoff = float(0.05 + 0.75 * (t < 0.7 ? t / 0.7 : 1.0 - (t - 0.7) / 0.3 * 0.6)); };

    // 1. Samma linje och samma svep: ny motor mot gamla
    for (int m : { 0, 1, 2 }) {
        SyraParams p = base; p.motor = m;
        const char* nm[] = { "01_akta_svep", "02_syra2_svep", "03_djavul_svep" };
        render(dir, nm[m], p, acid, 132, 16, sweep);
    }
    // 2. Accentkretsen: låg resonans = smäll, hög = sväll och "wow"
    {
        SyraParams p = base; p.motor = 0; p.cutoff = 0.2f; p.accent = 0.9f; p.decay = 0.5f;
        p.resonance = 0.15f; render(dir, "04_akta_accent_lag_res", p, roll, 128, 8);
        p.resonance = 0.95f; p.wow = 0.8f; render(dir, "05_akta_accent_hog_res_wow", p, roll, 128, 8);
    }
    // 3. ENV MOD-svep: botten sjunker när svepet ökar
    {
        SyraParams p = base; p.motor = 0;
        render(dir, "06_akta_envmod_svep", p, acid, 132, 16, [](SyraParams& q, double t) { q.envMod = float(t); });
    }
    // 4. Fyrkant, lång slide, kalibrering åt två håll (två olika maskiner)
    {
        SyraParams p = base; p.motor = 0; p.waveform = 1.f; p.slideTime = 0.55f;
        render(dir, "07_akta_fyrkant_slide", p, slow, 124, 8);
        p.waveform = 0.f; p.slideTime = 0.35f;
        p.kal.vcf = 0.3f; p.kal.res = 0.8f; p.kal.acc = 0.7f; p.kal.saw = 0.8f;
        render(dir, "08_akta_kalibrering_maskin_A", p, acid, 132, 8);
        p.kal = Kalibrering(); p.kal.vcf = 0.7f; p.kal.res = 0.3f; p.kal.env = 0.7f; p.kal.saw = 0.2f; p.kal.decay = 0.3f;
        render(dir, "09_akta_kalibrering_maskin_B", p, acid, 132, 8);
    }
    // 5. Vibrato (långsamt och FM), trasig, åldrad
    {
        SyraParams p = base; p.motor = 0; p.vibDepth = 0.35f; p.vibRate = 0.42f;
        render(dir, "10_akta_vibrato", p, slow, 124, 8);
        p.vibDepth = 0.5f; p.vibRate = 0.82f;
        render(dir, "11_akta_vibrato_fm", p, acid, 132, 8);
        p.vibDepth = 0.f; p.trasig = 0.7f;
        render(dir, "12_akta_trasig", p, acid, 132, 8);
        p.trasig = 0.f; p.age = 0.6f;
        render(dir, "13_akta_aldrad", p, acid, 132, 8);
    }
    // 6. DJÄVUL i botten: hög resonans, kort decay, drive
    {
        SyraParams p = base; p.motor = 2; p.resonance = 1.f; p.decay = 0.15f; p.filterDrive = 0.7f; p.cutoff = 0.35f;
        render(dir, "14_djavul_skrik", p, roll, 136, 8, sweep);
    }
    // 7. Accenter i rad: gimmick-kretsen laddas upp (wow), låg mot hög resonans
    {
        SyraParams p = base; p.motor = 0; p.cutoff = 0.2f; p.accent = 0.85f; p.wow = 0.7f;
        const std::string rad = "0A 0A 0A 0A 0A 0A 0A 0A 0 0 0 0 0 0 0 0";
        p.resonance = 0.2f; render(dir, "15_akta_accenter_i_rad_lag_res", p, rad, 128, 4);
        p.resonance = 0.95f; render(dir, "16_akta_accenter_i_rad_hog_res", p, rad, 128, 4);
    }
    // 8. SYRA 3 steg 2-3: SVEP över 16 takter + PUMP + modulator på SYRAHALT, sekvenserare med ratchets och polymeter
    {
        SyraParams p = base; p.motor = 0; p.cutoff = 0.3f;
        static ModParams mp; mp.svep = 1.f; mp.svepLen = 0; mp.pump = 0.6f; mp.pumpRel = 0.5f;
        mp.slot[0] = { int(ModShape::MjukSlump), 3, 1.f, int(ModDest::Syrahalt), 0.5f };
        static SyraMod md;
        const double bpm = 132;
        Pattern pat = Pattern::fromShort(acid);
        render(dir, "17_svep_pump_mod", p, acid, bpm, 8, [](SyraParams& q, double t) {
            const double ppq = t * 8 * 4; md.update(mp, ppq, 0.003, 1); md.apply(q, mp); }, 0.f, 0.55f, &mp);
        static SeqOptions so; so.accLen = 7; so.slideLen = 5;
        render(dir, "18_polymeter_7_5", p, acid, bpm, 8, nullptr, 0.f, 0.55f, nullptr, &so);
    }
    // 9. Steg 4: alla 12 distmodeller, en takt var
    {
        SyraParams p = base; p.motor = 0; p.distMix = 0.8f; p.distAmount = 0.6f; p.distTone = 0.55f; p.volume = 0.3f;
        render(dir, "19_dist_alla_12_modeller", p, acid, 132, 12, [](SyraParams& q, double t) { q.distType = std::min(11, int(t * 12.0)); });
        SyraParams f = base; f.motor = 0; f.fasMix = 0.8f; f.fasFb = 0.6f; f.chorusMix = 0.5f; f.delayMix = 0.25f; f.komp = 0.5f;
        render(dir, "20_fas_chorus_delay_komp", f, acid, 132, 8);
    }
    return 0;
}
