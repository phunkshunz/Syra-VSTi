// SYRA — ljudmotor (303-kärna + filterbank + effekter + SYRAHALT pH-makro)
// Ramverksoberoende: plugin-skalet (steg 2) kallar prepare/noteOn/noteOff/process.
#pragma once
#include "SyraFilters.h"
#include "SyraFX.h"
#include "SyraAkta.h"
#include "SyraFX3.h"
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
    // ANALOG: komponentavvikelser och drift. 0 = exakt som en mjukvara, 1 = en gammal maskin som värmts upp
    float analog      = 0.4f;
    // ÅLDER: åldrade delar. Torkade kondensatorer, läckande VCA, brum och sus, sämre resonans,
    // tröga grindar och toner som landar fel. 0 = nyköpt, 1 = hittad i en källare efter 40 år
    float age         = 0.0f;
    // DJÄVUL (Devil Fish-moddarna). Standardvärdena ger exakt samma ljud som förut.
    float dfFilterFM  = 0.0f;   // FILTER-FM: ljudet självt modulerar filtret, i ljudtakt
    float dfSweep     = 0.5f;   // ACCENTSVEP: hur fort accenterna laddar upp filtret (0,5 = 303)
    float dfMuffler   = 0.0f;   // MUFFLER: mjuk klippning efter VCA:n, fetare och rundare
    float dfAmpDecay  = 1.0f;   // VCA-DECAY: 1 = 303 (lång), lägre = kortare, plockigare toner
    // GRUND: ett eget sub-baslager under syran (av när grund = 0)
    float grund       = 0.0f;   // nivå
    float grundTon    = 0.0f;   // 0 = sinus, 0,5 = triangel, 1 = rund fyrkant
    float grundLen    = 1.0f;   // 1 = håller så länge tonen ligger, lägre = kortare
    float grundKnapp  = 0.3f;   // knäppen i början (tonhöjdsfall + klick)
    float grundDrive  = 0.2f;   // värme
    int   grundOct    = 1;      // 0, 1 eller 2 oktaver under
    // SYRA 3
    int   motor       = 0;      // 0 = ÄKTA (ny 303-krets), 1 = SYRA 2 (gamla motorn, oförändrad), 2 = DJÄVUL (ÄKTA med större omfång)
    Kalibrering kal;            // dolda trimmar (bara ÄKTA/DJÄVUL)
    float vibRate     = 0.3f;   // VIBRATO HAST: 0,2 Hz .. 800 Hz (över ~30 Hz blir det FM)
    float vibDepth    = 0.0f;   // VIBRATO DJUP: 0 = av
    float trasig      = 0.0f;   // TRASIG: accenter och slides som ibland slår fel
    // SYRA 3 effekter (bara ÄKTA/DJÄVUL; standard = samma ljud som steg 1)
    int   distType    = 0;      // DistType: 0 = PEDAL (som förut)
    float komp        = 0.0f;   // KOMP: enrattskompressor
    int   kompPos     = 0;      // 0 = före disten, 1 = efter
    std::array<int, 5> fxOrder { int(FxType::Delay), int(FxType::Rum), int(FxType::Chorus), int(FxType::Fas), int(FxType::Eq) };
    float chorusRate  = 0.3f, chorusDepth = 0.5f, chorusMix = 0.0f;
    float flangRate   = 0.2f, flangDepth  = 0.6f, flangFb   = 0.5f, flangMix = 0.0f;
    float fasRate     = 0.25f, fasDepth   = 0.6f, fasFb     = 0.4f, fasMix   = 0.0f;
    float eqLow       = 0.5f, eqMid       = 0.5f, eqHigh    = 0.5f;   // 0,5 = 0 dB
    float limit       = 0.0f;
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

// 303-oscillatorn (bandbegränsad med polyBLEP).
// SÅGTANDEN laddas upp av en kondensator, så rampen är lite krökt (snabbare i början) i stället för rak.
// FYRKANTEN görs i en 303 av sågtanden genom en transistor: mjuka, runda flanker och en pulsbredd som
// inte är exakt 50 %. Båda modelleras här, och blandas kontinuerligt med WAVEFORM.
struct Osc {
    float phase = 0.f;
    static float blep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
        if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
        return 0.f;
    }
    // krökt ramp 0..1 -> -1..1 (RC-uppladdning, c = krökning)
    static float rc(float ph) {
        constexpr float c = 1.1f;
        static const float norm = 1.f / (1.f - std::exp(-c));
        return 2.f * (1.f - std::exp(-c * ph)) * norm - 1.f;
    }
    float process(float dt, float shape) {
        // SÅG: hoppet vid återställningen är 2 (från +1 till -1), samma som en vanlig såg
        const float saw = rc(phase) - blep(phase, dt);
        float y = saw;
        if (shape > 0.001f) {
            // FYRKANT: sågen genom en mjuk transistorkurva, lite förskjuten (pulsbredd ~ 45 %)
            constexpr float k = 3.6f, off = 0.12f;
            static const float tk = ftanh(k * (1.f - off)), bk = ftanh(k * (-1.f - off));
            static const float sc = 2.f / (tk - bk), mid = 0.5f * (tk + bk);
            const float raw = rc(phase);
            float sq = (ftanh(k * (raw - off)) - mid) * sc;
            sq -= blep(phase, dt);   // hoppet vid återställningen är också 2 efter normeringen
            y = saw * (1.f - shape) + sq * shape;
        }
        phase += dt; if (phase >= 1.f) phase -= 1.f;
        return y;
    }
};

// ANALOG: långsam slumpvandring (för drift i tonhöjd och filter), utjämnat brus runt 0,2-0,5 Hz
struct Drift {
    uint32_t s = 1;
    float v = 0.f, target = 0.f, count = 0.f;
    float next() { s = s * 1664525u + 1013904223u; return float(s >> 8) * (1.f / 8388608.f) - 1.f; }
    // anropas en gång per vanligt sampel
    float tick(float fs) {
        if ((count -= 1.f) <= 0.f) { count = fs * (0.6f + 0.6f * (0.5f + 0.5f * next())); target = next(); }
        v += (target - v) * (1.f / (fs * 0.8f));
        return v;
    }
};

class SyraEngine {
public:
    // KVALITET: 4x (NORMAL) eller 8x (HÖG) översampling. 8x ger ~6 dB renare diskant och drive men dubbel CPU.
    int osN = 4;
    void setOversampling(int n) {
        n = n >= 8 ? 8 : 4;
        if (n == osN) return;
        osN = n;
        // bara delarna som går i översamplad takt: inget minne allokeras, så det går att byta under uppspelning
        fsOS = fs * float(osN);
        for (auto& f : filt) f.prepare(fsOS);
        for (auto& d : dist) d.prepare(fsOS);
        for (auto& d : dec) d.prepare(fs, fsOS, osN);
        for (auto& h : inHP) { h.setHz(35.f, fsOS); h.reset(); }
        fmLP.setHz(3000.f, fsOS); grundLP.setHz(220.f, fsOS);
        smCut = -1.f; smRes = -1.f;
        prepareAkta();
    }

    void prepare(double sampleRate) {
        fs = float(sampleRate);
        fsOS = fs * float(osN);
        for (auto& f : filt) f.prepare(fsOS);
        for (auto& d : dist) d.prepare(fsOS);
        for (auto& d : dec) d.prepare(fs, fsOS, osN);
        delay.prepare(fs);
        room.prepare(fs);
        for (auto& h : inHP) { h.setHz(35.f, fsOS); h.reset(); }
        for (auto& d : outDC) d.reset();
        fmLP.setHz(3000.f, fsOS); fmLP.reset(); grundLP.setHz(220.f, fsOS); grundLP.reset();
        prepareAkta();
        for (auto& o : aOut) o.prepare(fs);
        chorus.prepare(fs); flanger.prepare(fs); phaser.prepare(fs); eq.prepare(fs); lim.prepare(fs);
        setUnitSeed(unitSeed);
        std::mt19937 rng(303);
        std::uniform_real_distribution<float> u(0.f, 1.f);
        osc[0].phase = u(rng); osc[1].phase = u(rng);
        aOsc[0].phase = osc[0].phase; aOsc[1].phase = osc[1].phase;
        reset();
    }

    void reset() {
        noteStack.clear(); gate = false;
        filterEnv = 0; ampEnv = 0; wowCap = 0; accentNote = false; accCharge = 0; megRise = false;
        fmTap = 0; grundEnv = 0; grundKnappEnv = 0;
        smCut = -1.f; smRes = -1.f;
        sag = 0.f; lastPitchValid = false;
        for (auto& f : aFilt) f.reset();
    }

    void setParams(const SyraParams& np) {
        p = np;
        filt[0].setType(p.filterType);
        filt[1].setType(p.filterType);
        for (auto& o : aOsc) o.set(p.kal.saw, p.kal.pw);
    }
    const SyraParams& params() const { return p; }

    void setTempo(double bpm) { tempo = float(bpm); }

    // ANALOG: varje SYRA får sina egna komponentvärden. Samma seed = samma maskin.
    void setUnitSeed(uint32_t seed) {
        std::mt19937 rng(seed);
        std::uniform_real_distribution<float> u(-1.f, 1.f);
        for (auto& t : tol) t = u(rng);
        for (auto& t : tolA) t = u(rng);   // ÄKTA: dras efter de gamla, så SYRA 2 får samma maskin som förut
        for (int i = 0; i < 3; ++i) drift[i].s = seed * 2654435761u + uint32_t(i) * 97u + 1u;
    }

    // Släpp alla toner (transport stoppad, sekvenserare av, MIDI panik)
    void allNotesOff() { noteStack.clear(); gate = false; sliding = false; }

    // För panelen: aktuell filterfrekvens och envelope
    float currentEnv() const { return filterEnv; }
    float currentAmp() const { return ampEnv; }

    // MIDI-logik som en 303: överlappande toner = slide (ingen ny envelope)
    void noteOn(int note, int velocity) {
        bool acc = velocity >= 100;
        bool legato = !noteStack.empty();
        bool fakeSlide = false;
        if (p.motor != 1 && p.trasig > 0.f) {
            // TRASIG: som en sliten 303 - accenten slår ibland fel, och slide kan haka upp sig
            const float t = clampf(p.trasig, 0.f, 1.f);
            if (rnd01() < 0.30f * t) acc = !acc;
            const float r = rnd01();
            if (legato && r < 0.25f * t) legato = false;                       // slide som inte håller: ny attack
            else if (!legato && lastPitchValid && r < 0.20f * t) fakeSlide = true;   // glider från förra tonen
        }
        noteStack.push_back(note);
        targetPitch = float(note);
        lastPitchValid = true;
        if (fakeSlide) {
            sliding = true; accentNote = acc;
            gate = true; ampAttack = true;
            return;
        }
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
        if (p.motor == 1) processSyra2(outL, outR, n);
        else processAkta(outL, outR, n);
    }

    // SYRA 2-motorn, exakt som förut (testas sampel för sampel mot SYRA 1.9)
    void processSyra2(float* outL, float* outR, int n) {
        const EffectiveParams e = applySyrahalt(p);
        const float invOS = 1.f / fsOS;

        // envelopetider (per OS-sampel)
        const float decaySec = 0.16f * std::pow(16.f, e.decay) * (1.f + 0.08f * clampf(p.analog, 0.f, 1.f) * tol[2]);   // ~0.16..2.6 s
        const float accDecaySec = 0.18f + 0.06f * e.decay;
        const float envCoef = std::exp(-invOS / (accentNote ? accDecaySec : decaySec));
        const float ampDecaySec = p.dfAmpDecay >= 0.999f ? 1.6f : 0.03f * std::pow(53.3333f, clampf(p.dfAmpDecay, 0.f, 1.f));
        const float ampDecayCoef = std::exp(-invOS / ampDecaySec);
        const float ampAtk = 1.f - std::exp(-invOS / (0.0025f + 0.006f * clampf(p.age, 0.f, 1.f)));
        const float ampRel = 1.f - std::exp(-invOS / 0.007f);
        const float slideCoef = 1.f - std::exp(-invOS / (0.012f + p.slideTime * 0.16f));
        const float sweepTau = p.dfSweep == 0.5f ? 0.03f : 0.03f * std::pow(6.f, (0.5f - clampf(p.dfSweep, 0.f, 1.f)) * 2.f);
        const float wowUp = 1.f - std::exp(-invOS / sweepTau);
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

        const float an = clampf(p.analog, 0.f, 1.f);
        const float ag = clampf(p.age, 0.f, 1.f);
        const float tolCut = 1.f + (0.05f * an + 0.10f * ag) * tol[0], tolRes = (0.035f * an + 0.05f * ag) * tol[1];
        // VCA-läckage: en 303:s VCA stänger aldrig helt, oscillatorn hörs svagt genom filtret mellan tonerna
        const float leak = 0.0006f * an + 0.010f * ag * ag + 0.002f * ag;
        // ACCENTLADDNING: accenten laddar en kondensator (några ms), så toppen rundas och sväller i stället för att slå
        const float accChargeUp = 1.f - std::exp(-invOS / (0.0016f + 0.004f * ag));
        // MEG-attack: filterenvelopen har en kort stigtid (torkade kondensatorer = trögare)
        const float megAtk = 1.f - std::exp(-invOS / (0.0007f + 0.004f * ag * ag));
        const float leakFall = std::exp(-invOS / 1.8f);   // läckaget dör ut när ingen spelar (ingen evig drön i DAW:en)
        const float hiss = 0.0022f * ag * ag;
        const float hum = 0.0016f * ag * ag;
        // DJÄVUL och GRUND
        const float ffm = clampf(p.dfFilterFM, 0.f, 1.f);
        const float muff = clampf(p.dfMuffler, 0.f, 1.f);
        const float gLvl = clampf(p.grund, 0.f, 1.f);
        const float gHold = p.grundLen >= 0.999f ? 1.f : 0.f;
        const float gDecCoef = std::exp(-invOS / (0.05f * std::pow(50.f, clampf(p.grundLen, 0.f, 1.f))));
        const float gDiv = p.grundOct >= 2 ? 0.25f : (p.grundOct <= 0 ? 1.f : 0.5f);
        const float gKnapp = clampf(p.grundKnapp, 0.f, 1.f);
        const float gKnappCoef = std::exp(-invOS / 0.012f);
        const float gDrive = 1.f + 3.f * clampf(p.grundDrive, 0.f, 1.f);
        const float gRel = 1.f - std::exp(-invOS / 0.012f);
        if (gLvl > 0.f) grundLP.setHz(220.f, fsOS);
        for (int s = 0; s < n; ++s) {
            float accL = 0.f, accR = 0.f;
            // ANALOG: tonhöjden och filtret driver långsamt (±4 cent, ±3 %), olika för varje maskin
            const float dP = drift[0].tick(fs), dF = drift[1].tick(fs), dB = drift[2].tick(fs);
            const float driftRatio = std::exp2((an * 4.f * dP + an * notePitchOff) / 1200.f);
            const float driftCut = tolCut * (1.f + 0.03f * an * dF);
            for (int os = 0; os < osN; ++os) {
                // ---- modulering ----
                if (sliding) curPitch += (targetPitch - curPitch) * slideCoef;
                if (megRise) { filterEnv += (1.f - filterEnv) * megAtk; if (filterEnv > 0.995f) megRise = false; }
                else filterEnv *= envCoef;
                if (gate) {
                    if (ampAttack) { ampEnv += (1.f - ampEnv) * ampAtk; if (ampEnv > 0.98f) ampAttack = false; }
                    else ampEnv *= ampDecayCoef;
                } else ampEnv -= ampEnv * ampRel;

                const float accRaw = accentNote ? filterEnv * e.accent : 0.f;
                accCharge += (accRaw - accCharge) * (accRaw > accCharge ? accChargeUp : 1.f);
                accCharge = flushDenorm(accCharge);
                const float accSig = accCharge;
                wowCap += (accSig - wowCap) * (accSig > wowCap ? wowUp : wowDown);
                wowCap = flushDenorm(wowCap);

                // ---- frekvenser ----
                const float pitch = curPitch + p.tune;
                const float f0 = 440.f * std::pow(2.f, (pitch - 69.f) / 12.f);

                if (smCut < 0.f) { smCut = e.cutoff; smRes = e.resonance; }
                smCut += (e.cutoff - smCut) * smCoef;
                smRes += (e.resonance - smRes) * smCoef;

                float oct = std::log2(60.f) + smCut * 8.0f
                          + (ffm > 0.f ? ffm * 2.6f * fmTap : 0.f)
                          + e.envMod * filterEnv * 5.0f
                          + accSig * 2.0f
                          + wowCap * e.wow * 2.8f
                          + (pitch - 48.f) / 12.f * 0.2f;
                const float fcBase = std::exp2(oct) * driftCut;
                // ÅLDER: resonansen orkar inte riktigt hela vägen, och fladdrar lite på toppen
                const float resAge = ag * (0.10f + 0.04f * dB) * smRes * smRes;
                const float res = clampf(smRes + accSig * 0.08f + tolRes - resAge, 0.f, 0.995f);
                const float ampAcc = 1.f + (accentNote ? e.accent * 1.1f * (0.35f * filterEnv + 0.65f * accCharge) : 0.f);
                leakEnv = gate ? 1.f : leakEnv * leakFall;
                const float vca = ampEnv * ampAcc + leak * leakEnv;

                float vOut[2] = { 0.f, 0.f };
                for (int v = 0; v < nVoices; ++v) {
                    const float fr = f0 * driftRatio * (v == 0 ? detRatioA : detRatioB * (1.f + 0.0015f * an * dB));
                    const float dt = std::min(fr * invOS, 0.45f);
                    float x = osc[v].process(dt, p.waveform);
                    x = inHP[v].process(x);
                    const float fc = fcBase * noteCutOff * (v == 0 ? 1.f : 1.035f);
                    vOut[v] = filt[v].process(x * 0.9f, fc, res, e.filterDrive, filterEnv) * vca;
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
                // FILTER-FM tar ljudet från röst A, lite mjukat, och skickar det till filtret nästa sampel
                if (ffm > 0.f) fmTap = ftanh(fmLP.process(vOut[0]) * 2.f);
                // MUFFLER: mjuk, osymmetrisk klippning efter VCA:n (som Devil Fish)
                if (muff > 0.f) {
                    const float k = 1.f + 5.f * muff;
                    auto mf = [k](float x) { return (ftanh(k * (x + 0.05f)) - ftanh(k * 0.05f)) / ftanh(k); };
                    L = L * (1.f - muff) + mf(L) * muff * 1.1f;
                    R = R * (1.f - muff) + mf(R) * muff * 1.1f;
                }
                if (ag > 0.001f && leakEnv > 0.0005f) {
                    // sus från gamla transistorer och brum från en trött nätdel (50 Hz och övertoner)
                    noiseRng = noiseRng * 1664525u + 1013904223u;
                    const float nz = (float(noiseRng >> 8) * (1.f / 8388608.f) - 1.f) * hiss;
                    humPhase += 50.f * invOS; if (humPhase >= 1.f) humPhase -= 1.f;
                    const float hm = hum * (std::sin(2.f * kPi * humPhase) + 0.45f * std::sin(6.f * kPi * humPhase) + 0.2f * std::sin(10.f * kPi * humPhase));
                    L += (nz + hm) * leakEnv; R += (nz * 0.9f + hm) * leakEnv;
                }

                L = dist[0].process(L, e.distAmount, e.distTone, e.distMix);
                R = dist[1].process(R, e.distAmount, e.distTone, e.distMix);

                if (gLvl > 0.f) {
                    // GRUND: eget sub-lager, rent och mono, efter disten så att det aldrig blir grumligt
                    if (gate && gHold > 0.f) grundEnv += (grundAcc - grundEnv) * 0.02f;
                    else if (gate) grundEnv *= gDecCoef;
                    else grundEnv -= grundEnv * gRel;
                    grundEnv = flushDenorm(grundEnv);
                    grundKnappEnv *= gKnappCoef;
                    const float gf = f0 * gDiv * std::exp2(gKnapp * 1.5f * grundKnappEnv);
                    grundPhase += gf * invOS; if (grundPhase >= 1.f) grundPhase -= 1.f;
                    const float ph = grundPhase;
                    const float sine = std::sin(2.f * kPi * ph);
                    const float tri = 1.f - 4.f * std::fabs(ph - 0.5f);
                    const float sq = ftanh(sine * 5.f);
                    const float t = clampf(p.grundTon, 0.f, 1.f);
                    float w = t < 0.5f ? sine + (tri - sine) * (t * 2.f) : tri + (sq - tri) * ((t - 0.5f) * 2.f);
                    w = ftanh(w * gDrive) / ftanh(gDrive);
                    float g = grundLP.process(w) * grundEnv * gLvl * 0.8f;
                    g += gKnapp * grundKnappEnv * grundKnappEnv * 0.12f * gLvl * (sine > 0.f ? 1.f : -1.f) * grundEnv;
                    L += g; R += g;
                }

                dec[0].push(L);
                dec[1].push(R);
            }

            accL = dec[0].out(); accR = dec[1].out();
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

    // =====================================================================
    // ÄKTA / DJÄVUL: 303-kretsen (se SyraAkta.h för vad som modelleras)
    // =====================================================================
    void processAkta(float* outL, float* outR, int n) {
        const bool devil = p.motor == 2;
        const Kalibrering& k = p.kal;
        const EffectiveParams e = applySyrahalt(p);
        const float invOS = 1.f / fsOS;
        const float an = clampf(p.analog, 0.f, 1.f);
        const float ag = clampf(p.age, 0.f, 1.f);
        const bool diodMode = p.filterType == FilterType::Diod;
        const float kompK = clampf(p.komp, 0.f, 1.f);

        // ---- envelopetider (303: MEG 0,2..2 s, accent alltid kortast; DJÄVUL: 30 ms..3 s, accent följer ratten)
        const float decScale = std::pow(2.f, (clampf(k.decay, 0.f, 1.f) - 0.5f) * 1.2f) * (1.f + 0.06f * an * tolA[0]);
        const float decaySec = (devil ? 0.03f * std::pow(100.f, e.decay) : 0.2f * std::pow(10.f, e.decay)) * decScale;
        const float accDecaySec = (devil ? std::max(0.03f, 0.5f * decaySec) : 0.2f) * decScale;
        const float envCoef = std::exp(-invOS / (accentNote ? accDecaySec : decaySec));
        const float ampDecaySec = p.dfAmpDecay >= 0.999f ? 1.23f * decScale : 0.03f * std::pow(53.3333f, clampf(p.dfAmpDecay, 0.f, 1.f));
        const float ampDecayCoef = std::exp(-invOS / ampDecaySec);
        const float ampAtk = 1.f - std::exp(-invOS / (0.003f + 0.006f * ag));
        const float ampRel = 1.f - std::exp(-invOS / 0.008f);
        const float megAtk = 1.f - std::exp(-invOS / (0.0007f + 0.004f * ag * ag));
        // ---- slide: 303 = fast RC kring 60 ms (SLIDE-ratten och trimmen flyttar den)
        const float slideTau = 0.06f * std::pow(3.f, (p.slideTime - 0.35f) * 2.f) * std::pow(2.f, (clampf(k.slide, 0.f, 1.f) - 0.5f) * 2.f);
        const float slideCoef = 1.f - std::exp(-invOS / slideTau);
        const float smCoef = 1.f - std::exp(-invOS / 0.004f);

        // ---- filterkalibrering
        const float vcfTrim = std::exp2((clampf(k.vcf, 0.f, 1.f) - 0.5f) * 1.2f);
        const float envTrim = std::exp2((clampf(k.env, 0.f, 1.f) - 0.5f) * 1.0f);
        // Resonansen: högpasset i slingan gör att det krävs mer återkoppling ju lägre cutoff (uppmätt:
        // självsvängning vid K = 17,2 + 2,0 * (1000/fc)^1,15). ÄKTA ligger strax under gränsen men tappar
        // lite i botten som originalet, DJÄVUL går över gränsen och kan självsvänga.
        const float kTrim = (1.f + 0.16f * (clampf(k.res, 0.f, 1.f) - 0.5f)) * (1.f + (0.03f * an + 0.05f * ag) * tolA[1]);
        const float kBase = devil ? 18.6f : 16.4f, kComp = devil ? 1.05f : 0.75f;
        for (auto& f : aFilt) f.tolG = 1.f + (0.04f * an + 0.08f * ag) * tolA[2];
        const float sat = 1.f + e.filterDrive * 2.5f;

        // ---- accent (gimmick-kretsen följer resonansen)
        // DJÄVULs ACC-SVEP flyttar samma krets (0,5 = original)
        const float gTau = gimmickTau(e.resonance, k.acc) * std::pow(6.f, (0.5f - clampf(p.dfSweep, 0.f, 1.f)) * 2.f);
        const float gUp = 1.f - std::exp(-invOS / gTau);
        const float gDown = 1.f - std::exp(-invOS / (gTau * (1.5f + 5.f * e.wow)));
        const float accChargeUp = 1.f - std::exp(-invOS / (0.0016f + 0.004f * ag));

        // ---- dubbla röster, sub, effekter (som SYRA 2)
        const float detCents = p.doubleVoice ? p.detune * 25.f : 0.f;
        const float detRatioA = std::pow(2.f, -0.5f * detCents / 1200.f);
        const float detRatioB = std::pow(2.f, 0.5f * detCents / 1200.f);
        const int nVoices = p.doubleVoice ? 2 : 1;
        const float panW = p.doubleVoice ? p.width : 0.f;
        const float subDiv = p.subOctave >= 2 ? 0.25f : 0.5f;
        const float delaySec = (60.f / std::max(40.f, tempo)) * p.delayBeats;
        room.setSize(p.roomSize);

        // ---- analogt golv
        const float leak = (0.0004f + 0.0012f * clampf(k.bleed, 0.f, 1.f)) * (0.3f + an) + 0.010f * ag * ag;
        const float leakFall = std::exp(-invOS / 1.8f);
        const float floorNoise = 0.00004f * an + 0.0004f * ag * ag;     // väldigt svagt: får resonansen att andas, hörs inte som sus
        const float hiss = 0.0022f * ag * ag, hum = 0.0016f * ag * ag;
        const float sagUp = 1.f - std::exp(-invOS / 0.004f), sagDown = 1.f - std::exp(-invOS / 0.09f);

        // ---- vibrato
        const float vibHz = 0.2f * std::pow(4000.f, clampf(p.vibRate, 0.f, 1.f));
        const float vibSemi = clampf(p.vibDepth, 0.f, 1.f) * clampf(p.vibDepth, 0.f, 1.f) * (vibHz > 30.f ? 2.f : 1.f);

        // ---- DJÄVUL och GRUND
        const float ffm = clampf(p.dfFilterFM, 0.f, 1.f);
        const float muff = clampf(p.dfMuffler, 0.f, 1.f);
        const float gLvl = clampf(p.grund, 0.f, 1.f);
        const float gHold = p.grundLen >= 0.999f ? 1.f : 0.f;
        const float gDecCoef = std::exp(-invOS / (0.05f * std::pow(50.f, clampf(p.grundLen, 0.f, 1.f))));
        const float gDiv = p.grundOct >= 2 ? 0.25f : (p.grundOct <= 0 ? 1.f : 0.5f);
        const float gKnapp = clampf(p.grundKnapp, 0.f, 1.f);
        const float gKnappCoef = std::exp(-invOS / 0.012f);
        const float gDrive = 1.f + 3.f * clampf(p.grundDrive, 0.f, 1.f);
        const float gRel = 1.f - std::exp(-invOS / 0.012f);

        for (int s = 0; s < n; ++s) {
            // värmedrift: tonhöjd och filter rör sig TILLSAMMANS (samma temperatur), plus egen långsam vandring
            const float dP = drift[0].tick(fs), dF = drift[1].tick(fs), dB = drift[2].tick(fs);
            const float driftCents = an * (4.f * dP + notePitchOff) - 4.f * an * sag;
            const float driftRatio = std::exp2(driftCents / 1200.f);
            const float driftCut = 1.f + 0.03f * an * (0.6f * dP + 0.4f * dF) - 0.03f * an * sag;
            for (int os = 0; os < osN; ++os) {
                // ---- modulering
                if (sliding) curPitch += (targetPitch - curPitch) * slideCoef;
                if (megRise) { filterEnv += (1.f - filterEnv) * megAtk; if (filterEnv > 0.995f) megRise = false; }
                else filterEnv *= envCoef;
                if (gate) {
                    if (ampAttack) { ampEnv += (1.f - ampEnv) * ampAtk; if (ampEnv > 0.98f) ampAttack = false; }
                    else ampEnv *= ampDecayCoef;
                } else ampEnv -= ampEnv * ampRel;

                const float accRaw = accentNote ? filterEnv * e.accent : 0.f;
                accCharge += (accRaw - accCharge) * (accRaw > accCharge ? accChargeUp : 1.f);
                accCharge = flushDenorm(accCharge);
                wowCap += (accCharge - wowCap) * (accCharge > wowCap ? gUp : gDown);
                wowCap = flushDenorm(wowCap);

                float pitch = curPitch + p.tune;
                if (vibSemi > 0.f) {
                    vibPhase += vibHz * invOS; if (vibPhase >= 1.f) vibPhase -= 1.f;
                    pitch += vibSemi * std::sin(2.f * kPi * vibPhase);
                }
                const float f0 = 440.f * std::exp2((pitch - 69.f) / 12.f);

                // CUTOFF-LÅS från sekvenseraren: steget sätter sin egen cutoff (SYRAHALT läggs på som vanligt)
                const float cutT = stepCut >= 0.f ? clampf(stepCut + (e.cutoff - p.cutoff), 0.f, 1.f) : e.cutoff;
                if (smCut < 0.f) { smCut = cutT; smRes = e.resonance; }
                smCut += (cutT - smCut) * smCoef;
                smRes += (e.resonance - smRes) * smCoef;

                // ---- brytfrekvens som i 303: ratten + envelope (ENV MOD sänker också botten) + accent
                const float knobHz = devil ? 60.f * std::pow(100.f, smCut) : 314.f * std::pow(7.625f, smCut);
                const float depth = (devil ? 1.0f + 5.2f * e.envMod : 0.6f + 3.8f * e.envMod) * envTrim;
                const float offset = 0.06f + 0.22f * e.envMod;
                const float oct = depth * (filterEnv - offset)
                                + 2.4f * wowCap * (0.6f + 0.6f * e.wow)
                                + (ffm > 0.f ? ffm * 2.6f * fmTap : 0.f)
                                + (pitch - 48.f) / 12.f * 0.12f;
                const float fcBase = knobHz * vcfTrim * std::exp2(oct) * driftCut;
                const float resAge = ag * (0.10f + 0.04f * dB) * smRes * smRes;
                const float res = clampf(smRes - resAge, 0.f, 1.f);
                const float excess = 2.0f * std::pow(1000.f / std::max(40.f, fcBase), 1.15f);
                const float K = std::min(60.f, (kBase + kComp * excess) * kTrim * std::pow(res, 0.6f));
                // accenten i VCA:n: vassare (och därmed starkare) ju lägre resonans
                const float ampAcc = 1.f + (accentNote ? e.accent * (0.5f * accCharge + 0.6f * wowCap) * (1.25f - 0.5f * res) : 0.f);
                leakEnv = gate ? 1.f : leakEnv * leakFall;
                const float vca = ampEnv * ampAcc + leak * leakEnv;

                noiseRng = noiseRng * 1664525u + 1013904223u;
                const float wn = float(noiseRng >> 8) * (1.f / 8388608.f) - 1.f;

                float vOut[2] = { 0.f, 0.f };
                for (int v = 0; v < nVoices; ++v) {
                    const float fr = f0 * driftRatio * (v == 0 ? detRatioA : detRatioB * (1.f + 0.0015f * an * dB));
                    const float dt = std::min(fr * invOS, 0.45f);
                    float x = aOsc[v].process(dt, p.waveform);
                    x = aInHP[v].process(x) + wn * floorNoise * leakEnv;
                    const float fc = fcBase * noteCutOff * (v == 0 ? 1.f : 1.035f);
                    float y;
                    if (diodMode) {
                        y = aFilt[v].process(x * 0.9f, fc, K, sat) * 1.7f;
                        // en del av resonanssignalen (efter ratten) går också till VCA:n, som i originalet
                        y += aFilt[v].hpOut * 0.45f * res;
                    } else {
                        y = filt[v].process(x * 0.9f, fc, res, e.filterDrive, filterEnv);
                    }
                    // VCA: transistorsteg, böjer av lite på höga nivåer
                    const float a = y * vca;
                    vOut[v] = ftanh(1.2f * a) * (1.f / 1.2f);
                }

                subPhase += f0 * subDiv * invOS; if (subPhase >= 1.f) subPhase -= 1.f;
                const float sub = ftanh(1.6f * std::sin(2.f * kPi * subPhase)) / ftanh(1.6f) * e.subLevel * 0.7f * ampEnv;

                float L, R;
                if (nVoices == 1) { L = R = vOut[0]; }
                else {
                    const float a = 0.5f + 0.5f * panW, b = 0.5f - 0.5f * panW;
                    L = (vOut[0] * a + vOut[1] * b) * 1.15f;
                    R = (vOut[1] * a + vOut[0] * b) * 1.15f;
                }
                // nätdelen sjunker lite när det låter mycket
                const float lvl = std::fabs(vOut[0]);
                sag += (lvl - sag) * (lvl > sag ? sagUp : sagDown);
                sag = flushDenorm(sag);

                L += sub; R += sub;
                if (ffm > 0.f) fmTap = ftanh(fmLP.process(vOut[0]) * 2.f);
                if (muff > 0.f) {
                    const float kk = 1.f + 5.f * muff;
                    auto mf = [kk](float x) { return (ftanh(kk * (x + 0.05f)) - ftanh(kk * 0.05f)) / ftanh(kk); };
                    L = L * (1.f - muff) + mf(L) * muff * 1.1f;
                    R = R * (1.f - muff) + mf(R) * muff * 1.1f;
                }
                if (ag > 0.001f && leakEnv > 0.0005f) {
                    const float nz = wn * hiss;
                    humPhase += 50.f * invOS; if (humPhase >= 1.f) humPhase -= 1.f;
                    const float hm = hum * (std::sin(2.f * kPi * humPhase) + 0.45f * std::sin(6.f * kPi * humPhase) + 0.2f * std::sin(10.f * kPi * humPhase));
                    L += (nz + hm) * leakEnv; R += (nz * 0.9f + hm) * leakEnv;
                }

                if (kompK > 0.f && p.kompPos == 0) { L = kmp[0].process(L, kompK); R = kmp[1].process(R, kompK); }
                if (p.distType == 0) {
                    L = dist[0].process(L, e.distAmount, e.distTone, e.distMix);
                    R = dist[1].process(R, e.distAmount, e.distTone, e.distMix);
                } else {
                    L = dm[0].process(L, p.distType, e.distAmount, e.distTone, e.distMix);
                    R = dm[1].process(R, p.distType, e.distAmount, e.distTone, e.distMix);
                }
                if (kompK > 0.f && p.kompPos == 1) { L = kmp[0].process(L, kompK); R = kmp[1].process(R, kompK); }

                if (gLvl > 0.f) {
                    if (gate && gHold > 0.f) grundEnv += (grundAcc - grundEnv) * 0.02f;
                    else if (gate) grundEnv *= gDecCoef;
                    else grundEnv -= grundEnv * gRel;
                    grundEnv = flushDenorm(grundEnv);
                    grundKnappEnv *= gKnappCoef;
                    const float gf = f0 * gDiv * std::exp2(gKnapp * 1.5f * grundKnappEnv);
                    grundPhase += gf * invOS; if (grundPhase >= 1.f) grundPhase -= 1.f;
                    const float ph = grundPhase;
                    const float sine = std::sin(2.f * kPi * ph);
                    const float tri = 1.f - 4.f * std::fabs(ph - 0.5f);
                    const float sq = ftanh(sine * 5.f);
                    const float t = clampf(p.grundTon, 0.f, 1.f);
                    float w = t < 0.5f ? sine + (tri - sine) * (t * 2.f) : tri + (sq - tri) * ((t - 0.5f) * 2.f);
                    w = ftanh(w * gDrive) / ftanh(gDrive);
                    float g = grundLP.process(w) * grundEnv * gLvl * 0.8f;
                    g += gKnapp * grundKnappEnv * grundKnappEnv * 0.12f * gLvl * (sine > 0.f ? 1.f : -1.f) * grundEnv;
                    L += g; R += g;
                }

                dec[0].push(L);
                dec[1].push(R);
            }

            float dryL = aOut[0].process(dec[0].out()), dryR = aOut[1].process(dec[1].out());
            dryL = outDC[0].process(dryL); dryR = outDC[1].process(dryR);

            // fem effektplatser i vald ordning (samma effekt två gånger körs bara första gången)
            float mixL = dryL, mixR = dryR;
            unsigned used = 0;
            for (int slot = 0; slot < 5; ++slot) {
                const int t = p.fxOrder[size_t(slot)];
                if (t <= 0 || t >= int(FxType::Count) || (used & (1u << t))) continue;
                used |= 1u << t;
                switch (FxType(t)) {
                    case FxType::Delay: {
                        float dlL = 0.f, dlR = 0.f;
                        if (e.delayMix > 0.0001f || delayTail > 0)
                            delay.process(mixL * e.delayMix, mixR * e.delayMix, delaySec, e.delayFeedback, p.delayTone, dlL, dlR);
                        mixL += dlL; mixR += dlR; break;
                    }
                    case FxType::Rum: {
                        float rL = 0.f, rR = 0.f;
                        room.process(mixL * e.roomMix, mixR * e.roomMix, rL, rR);
                        mixL += rL; mixR += rR; break;
                    }
                    case FxType::Chorus:  chorus.process(mixL, mixR, p.chorusRate, p.chorusDepth, p.chorusMix); break;
                    case FxType::Flanger: flanger.process(mixL, mixR, p.flangRate, p.flangDepth, p.flangFb, p.flangMix); break;
                    case FxType::Fas:     phaser.process(mixL, mixR, p.fasRate, p.fasDepth, p.fasFb, p.fasMix); break;
                    case FxType::Eq:      if (p.eqLow != 0.5f || p.eqMid != 0.5f || p.eqHigh != 0.5f) eq.process(mixL, mixR, p.eqLow, p.eqMid, p.eqHigh); break;
                    case FxType::Limit:   lim.process(mixL, mixR, p.limit); break;
                    default: break;
                }
            }

            const float vol = p.volume * 1.2f * 1.12f;   // +1 dB: samma upplevda nivå som SYRA 2 (uppmätt över alla fabriksljud)
            outL[s] = softClip(mixL * vol);
            outR[s] = softClip(mixR * vol);
        }
    }

    void prepareAkta() {
        for (auto& f : aFilt) f.prepare(fsOS);
        for (auto& d : dm) d.prepare(fsOS);
        for (auto& c : kmp) c.prepare(fsOS);
        for (auto& h : aInHP) { h.setHz(44.5f, fsOS); h.reset(); }
    }

    // CUTOFF-LÅS: -1 = av (ratten gäller), annars 0..1. Gäller ÄKTA och DJÄVUL.
    void setStepCutoff(float c) { stepCut = c; }

    float rnd01() { trasigRng = trasigRng * 1664525u + 1013904223u; return float(trasigRng >> 8) * (1.f / 16777216.f); }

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
        // ANALOG: varje ny ton landar en aning olika (±1,5 cent), som en riktig CV-krets
        noteRng = noteRng * 1664525u + 1013904223u;
        const float ag = clampf(p.age, 0.f, 1.f);
        notePitchOff = (float(noteRng >> 8) * (1.f / 8388608.f) - 1.f) * (1.5f + 8.f * ag * ag);
        noteRng = noteRng * 1664525u + 1013904223u;
        // ÅLDER: varje ton öppnar filtret lite olika mycket (glappande potentiometer)
        noteCutOff = 1.f + 0.07f * ag * (float(noteRng >> 8) * (1.f / 8388608.f) - 1.f);
        accentNote = acc;
        megRise = true;
        // GRUND: ny ton = ny envelope och ny knäpp (accent ger lite mer)
        grundAcc = acc ? 1.25f : 1.f;
        grundEnv = grundAcc;
        grundKnappEnv = 1.f;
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
    // ANALOG
    uint32_t unitSeed = 303, noteRng = 12345;
    std::array<float, 4> tol {};
    Drift drift[3];
    float notePitchOff = 0.f, noteCutOff = 1.f;
    // ÅLDER / accentladdning / MEG-attack
    bool megRise = false;
    float accCharge = 0.f, humPhase = 0.f, leakEnv = 0.f;
    uint32_t noiseRng = 0x2545F491u;
    // DJÄVUL och GRUND
    float fmTap = 0.f;
    OnePoleLP fmLP;
    float grundEnv = 0.f, grundAcc = 1.f, grundKnappEnv = 0.f, grundPhase = 0.f;
    OnePoleLP grundLP;
    // SYRA 3: ÄKTA-motorn
    AktaOsc aOsc[2];
    AktaFilter aFilt[2];
    OnePoleHP aInHP[2];
    AktaOut aOut[2];
    std::array<float, 6> tolA {};
    float sag = 0.f, vibPhase = 0.f, stepCut = -1.f;
    bool lastPitchValid = false;
    uint32_t trasigRng = 0x9E3779B9u;
    // SYRA 3 effekter
    DistModels dm[2];
    OneKnobComp kmp[2];
    Chorus chorus; Flanger flanger; Phaser phaser; Eq3 eq; Limiter lim;
public:
    void setUnit(uint32_t seed) { unitSeed = seed; setUnitSeed(seed); }
};

} // namespace syra
