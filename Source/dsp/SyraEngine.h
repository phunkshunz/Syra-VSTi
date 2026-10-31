// SYRA — ljudmotor (303-kärna + filterbank + effekter + SYRAHALT pH-makro)
// Ramverksoberoende: plugin-skalet (steg 2) kallar prepare/noteOn/noteOff/process.
#pragma once
#include "SyraFilters.h"
#include "SyraFX.h"
#include <vector>
#include <random>

namespace syra {

// Alla rattar 0..1 om inget annat anges.
struct SyraParams {
    // Oscillator
    float tune        = 0.0f;   // halvtoner, -12..+12
    float waveform    = 0.0f;   // 0 = sågtand, 1 = fyrkant
    // Filter
    FilterType filterType = FilterType::Diod;
    float cutoff      = 0.42f;
    float resonance   = 0.70f;
    float envMod      = 0.55f;
    float decay       = 0.35f;
    float filterDrive = 0.30f;
    // Accent / slide
    float accent      = 0.70f;
    float wow         = 0.50f;  // accent-"wow": upprepade accenter laddar upp filtret
    float slideTime   = 0.35f;
    // Sub
    float subLevel    = 0.12f;
    int   subOctave   = 1;      // 1 eller 2 oktaver ner
    // Dubbla röster
    bool  doubleVoice = false;
    float detune      = 0.35f;  // 0..25 cent
    float width       = 0.80f;
    // Pedaldist
    float distMix     = 0.0f;
    float distAmount  = 0.5f;
    float distTone    = 0.5f;
    // Dubdelay
    float delayMix    = 0.0f;
    float delayBeats  = 0.75f;  // takter i kvartar: 0.75 = punkterad åttondel
    float delayFeedback = 0.45f;
    float delayTone   = 0.45f;
    // Rum
    float roomMix     = 0.0f;
    float roomSize    = 0.35f;
    // SYRAHALT – pH 0..14. 7 = neutral 303. Lägre = surare/argare, högre = basiskt/runt/dubbigt
    float syrahaltPH  = 7.0f;
    // Ut
    float volume      = 0.8f;
};

// Effektiva värden efter pH-makrot
struct EffectiveParams {
    float cutoff, resonance, envMod, decay, filterDrive, accent, wow, subLevel,
          distMix, distAmount, distTone, delayMix, delayFeedback, roomMix;
};

inline EffectiveParams applySyrahalt(const SyraParams& p) {
    const float a = clampf((7.f - p.syrahaltPH) / 7.f, -1.f, 1.f);
    const float acid = std::max(a, 0.f), base = std::max(-a, 0.f);
    auto c = [](float x) { return clampf(x, 0.f, 1.f); };
    EffectiveParams e;
    e.cutoff      = c(p.cutoff + acid * 0.16f - base * 0.14f);
    e.resonance   = c(p.resonance + acid * 0.25f - base * 0.40f);
    e.envMod      = c(p.envMod + acid * 0.35f - base * 0.30f);
    e.decay       = c(p.decay - acid * 0.10f + base * 0.30f);
    e.filterDrive = c(p.filterDrive + acid * 0.60f - base * 0.20f);
    e.accent      = c(p.accent + acid * 0.30f - base * 0.20f);
    e.wow         = c(p.wow + acid * 0.40f);
    e.subLevel    = c(p.subLevel + base * 0.45f);
    e.distMix     = c(p.distMix + acid * acid * 0.65f);
    e.distAmount  = c(p.distAmount + acid * 0.40f);
    e.distTone    = c(p.distTone + acid * 0.30f - base * 0.20f);
    e.delayMix    = c(p.delayMix + base * 0.18f);
    e.delayFeedback = clampf(p.delayFeedback + base * 0.22f, 0.f, 0.92f);
    e.roomMix     = c(p.roomMix + base * 0.12f);
    return e;
}

// Bandbegränsad oscillator (polyBLEP)
struct Osc {
    float phase = 0.f;
    static float blep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
        if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
        return 0.f;
    }
    float process(float dt, float shape) {
        const float saw = 2.f * phase - 1.f - blep(phase, dt);
        float sq = (phase < 0.5f ? 1.f : -1.f) + blep(phase, dt);
        float p2 = phase + 0.5f; if (p2 >= 1.f) p2 -= 1.f;
        sq -= blep(p2, dt);
        // 303-fyrkanten är inte perfekt: lite sågtand blandas in
        const float y = saw * (1.f - shape) + (0.88f * sq + 0.12f * saw) * shape;
        phase += dt; if (phase >= 1.f) phase -= 1.f;
        return y;
    }
};

class SyraEngine {
public:
    static constexpr int kOS = 4;

    void prepare(double sampleRate) {
        fs = float(sampleRate);
        fsOS = fs * kOS;
        for (auto& f : filt) f.prepare(fsOS);
        for (auto& d : dist) d.prepare(fsOS);
        for (auto& d : dec) d.prepare(fs, fsOS);
        delay.prepare(fs);
        room.prepare(fs);
        for (auto& h : inHP) { h.setHz(35.f, fsOS); h.reset(); }
        for (auto& d : outDC) d.reset();
        std::mt19937 rng(303);
        std::uniform_real_distribution<float> u(0.f, 1.f);
        osc[0].phase = u(rng); osc[1].phase = u(rng);
        reset();
    }

    void reset() {
        noteStack.clear(); gate = false;
        filterEnv = 0; ampEnv = 0; wowCap = 0; accentNote = false;
        smCut = -1.f; smRes = -1.f;
    }

    void setParams(const SyraParams& np) {
        p = np;
        filt[0].setType(p.filterType);
        filt[1].setType(p.filterType);
    }
    const SyraParams& params() const { return p; }

    void setTempo(double bpm) { tempo = float(bpm); }

    // Släpp alla toner (transport stoppad, sekvenserare av, MIDI panik)
    void allNotesOff() { noteStack.clear(); gate = false; sliding = false; }

    // För panelen: aktuell filterfrekvens och envelope
    float currentEnv() const { return filterEnv; }
    float currentAmp() const { return ampEnv; }

    // MIDI-logik som en 303: överlappande toner = slide (ingen ny envelope)
    void noteOn(int note, int velocity) {
        const bool acc = velocity >= 100;
        const bool legato = !noteStack.empty();
        noteStack.push_back(note);
        targetPitch = float(note);
        if (legato) {
            sliding = true;
            // accent följer steget men envelopen triggas inte om
            accentNote = acc;
        } else {
            sliding = false;
            curPitch = targetPitch;
            trigger(acc);
        }
    }

    void noteOff(int note) {
        for (size_t i = 0; i < noteStack.size(); ++i)
            if (noteStack[i] == note) { noteStack.erase(noteStack.begin() + long(i)); break; }
        if (noteStack.empty()) { gate = false; }
        else { targetPitch = float(noteStack.back()); sliding = true; }
    }

    void process(float* outL, float* outR, int n) {
        const EffectiveParams e = applySyrahalt(p);
        const float invOS = 1.f / fsOS;

        // envelopetider (per OS-sampel)
        const float decaySec = 0.16f * std::pow(16.f, e.decay);             // ~0.16..2.6 s
        const float accDecaySec = 0.18f + 0.06f * e.decay;
        const float envCoef = std::exp(-invOS / (accentNote ? accDecaySec : decaySec));
        const float ampDecayCoef = std::exp(-invOS / 1.6f);
        const float ampAtk = 1.f - std::exp(-invOS / 0.0025f);
        const float ampRel = 1.f - std::exp(-invOS / 0.007f);
        const float slideCoef = 1.f - std::exp(-invOS / (0.012f + p.slideTime * 0.16f));
        const float wowUp = 1.f - std::exp(-invOS / 0.03f);
        const float wowDown = 1.f - std::exp(-invOS / (0.10f + e.wow * 0.45f));
        const float smCoef = 1.f - std::exp(-invOS / 0.004f);

        const float detCents = p.doubleVoice ? p.detune * 25.f : 0.f;
        const float detRatioA = std::pow(2.f, -0.5f * detCents / 1200.f);
        const float detRatioB = std::pow(2.f, 0.5f * detCents / 1200.f);
        const int nVoices = p.doubleVoice ? 2 : 1;
        const float panW = p.doubleVoice ? p.width : 0.f;
        const float subDiv = p.subOctave >= 2 ? 0.25f : 0.5f;

        const float delaySec = (60.f / std::max(40.f, tempo)) * p.delayBeats;
        room.setSize(p.roomSize);

        for (int s = 0; s < n; ++s) {
            float accL = 0.f, accR = 0.f;
            for (int os = 0; os < kOS; ++os) {
                // ---- modulering ----
                if (sliding) curPitch += (targetPitch - curPitch) * slideCoef;
                filterEnv *= envCoef;
                if (gate) {
                    if (ampAttack) { ampEnv += (1.f - ampEnv) * ampAtk; if (ampEnv > 0.98f) ampAttack = false; }
                    else ampEnv *= ampDecayCoef;
                } else ampEnv -= ampEnv * ampRel;

                const float accSig = accentNote ? filterEnv * e.accent : 0.f;
                wowCap += (accSig - wowCap) * (accSig > wowCap ? wowUp : wowDown);
                wowCap = flushDenorm(wowCap);

                // ---- frekvenser ----
                const float pitch = curPitch + p.tune;
                const float f0 = 440.f * std::pow(2.f, (pitch - 69.f) / 12.f);

                if (smCut < 0.f) { smCut = e.cutoff; smRes = e.resonance; }
                smCut += (e.cutoff - smCut) * smCoef;
                smRes += (e.resonance - smRes) * smCoef;

                float oct = std::log2(60.f) + smCut * 8.0f
                          + e.envMod * filterEnv * 5.0f
                          + accSig * 2.0f
                          + wowCap * e.wow * 2.8f
                          + (pitch - 48.f) / 12.f * 0.2f;
                const float fcBase = std::exp2(oct);
                const float res = clampf(smRes + accSig * 0.08f, 0.f, 0.995f);
                const float ampAcc = 1.f + (accentNote ? e.accent * 1.1f * filterEnv : 0.f);

                float vOut[2] = { 0.f, 0.f };
                for (int v = 0; v < nVoices; ++v) {
                    const float fr = f0 * (v == 0 ? detRatioA : detRatioB);
                    const float dt = std::min(fr * invOS, 0.45f);
                    float x = osc[v].process(dt, p.waveform);
                    x = inHP[v].process(x);
                    const float fc = fcBase * (v == 0 ? 1.f : 1.035f);
                    vOut[v] = filt[v].process(x * 0.9f, fc, res, e.filterDrive, filterEnv) * ampEnv * ampAcc;
                }

                // sub följer röst A:s tonhöjd (inkl. slide), ren sinus med lite värme
                subPhase += f0 * subDiv * invOS; if (subPhase >= 1.f) subPhase -= 1.f;
                const float sub = ftanh(1.6f * std::sin(2.f * kPi * subPhase)) / ftanh(1.6f)
                                * e.subLevel * 0.7f * ampEnv;

                float L, R;
                if (nVoices == 1) { L = R = vOut[0]; }
                else {
                    const float a = 0.5f + 0.5f * panW, b = 0.5f - 0.5f * panW;
                    L = (vOut[0] * a + vOut[1] * b) * 1.15f;
                    R = (vOut[1] * a + vOut[0] * b) * 1.15f;
                }
                L += sub; R += sub;

                L = dist[0].process(L, e.distAmount, e.distTone, e.distMix);
                R = dist[1].process(R, e.distAmount, e.distTone, e.distMix);

                accL = dec[0].process(L);
                accR = dec[1].process(R);
            }

            float dryL = outDC[0].process(accL), dryR = outDC[1].process(accR);

            float dlL = 0.f, dlR = 0.f;
            if (e.delayMix > 0.0001f || delayTail > 0) {
                delay.process(dryL * e.delayMix, dryR * e.delayMix, delaySec, e.delayFeedback, p.delayTone, dlL, dlR);
            }
            float mixL = dryL + dlL, mixR = dryR + dlR;
            float rL = 0.f, rR = 0.f;
            room.process(mixL * e.roomMix, mixR * e.roomMix, rL, rR);
            mixL += rL; mixR += rR;

            const float vol = p.volume * 1.2f;
            outL[s] = softClip(mixL * vol);
            outR[s] = softClip(mixR * vol);
        }
    }

private:
    // linjär upp till 0.8, mjuk knä ovanför (färgar inte normala nivåer)
    static float softClip(float x) {
        const float a = std::fabs(x);
        if (a <= 0.8f) return x;
        const float y = 0.8f + 0.2f * ftanh((a - 0.8f) / 0.2f);
        return x < 0.f ? -y : y;
    }

    void trigger(bool acc) {
        gate = true; ampAttack = true;
        accentNote = acc;
        filterEnv = 1.f;
        if (acc) {
            // "wow": varje accent ger kondensatorn en extra knuff som hinner byggas på
            const EffectiveParams e = applySyrahalt(p);
            wowCap = std::min(1.0f, wowCap + e.accent * 0.22f * e.wow);
        }
    }

    SyraParams p;
    float fs = 44100.f, fsOS = 176400.f, tempo = 130.f;
    Osc osc[2];
    SyraFilter filt[2];
    OnePoleHP inHP[2];
    PedalDist dist[2];
    Decimator dec[2];
    DCBlock outDC[2];
    DubDelay delay;
    Room room;
    int delayTail = 1;

    std::vector<int> noteStack;
    bool gate = false, ampAttack = false, sliding = false, accentNote = false;
    float curPitch = 45.f, targetPitch = 45.f;
    float filterEnv = 0.f, ampEnv = 0.f, wowCap = 0.f, subPhase = 0.f;
    float smCut = -1.f, smRes = -1.f;
};

} // namespace syra
