// SYRA 3 — ÄKTA-motorns delar: 303-filtret med högpass i återkopplingen, utgångssteget,
// oscillatorn och kalibreringen. Ramverksfri C++17.
//
// Vad "analogt" betyder här (och vad som modelleras):
//  1. KRETSEN, inte en idealsynt: 303:ans diodstege har ett högpass i resonansslingan. Det gör
//     att den djupaste basen inte trycks ner när resonansen vrids upp (det gummiaktiga i botten),
//     och att resonansen blir svagare ju lägre cutoff står. Signalen går sedan genom flera högpass
//     och ett tonsteg på vägen ut, som tar bort det allra djupaste. ENV MOD sänker filtrets botten
//     samtidigt som den ökar svepet.
//  2. ACCENTEN går genom "gimmick"-kretsen: ett RC-filter vars tid styrs av resonansratten.
//     Låg resonans = vass, smällande accent. Hög resonans = rund, svällande accent som laddas
//     upp av accenter i rad ("wow"). En del av resonanssignalen går även till VCA:n.
//  3. OLINJÄRT överallt: ingången, varje steg i stegen och VCA:n böjer av ljudet lite.
//  4. INGA TVÅ MASKINER ÄR LIKA: komponenttoleranser (frö per maskin), långsam värmedrift som
//     påverkar tonhöjd och filter tillsammans, varje ton landar lite olika.
//  5. LEVANDE GOLV: ett svagt brus i filtrets ingång som får resonansen att andas, och en nätdel
//     som sjunker en aning när det låter mycket (tonhöjd och filter dyker lite på stora accenter).
//  6. INGEN VIKNING: allt körs 4x/8x översamplat och filtreras ner (se Decimator).
#pragma once
#include "SyraFilters.h"
#include "SyraFX.h"

namespace syra {

// KALIBRERING: dolda trimmar, 0,5 = mitten (fabriksinställd maskin)
struct Kalibrering {
    float vcf   = 0.5f;  // VCF TRIM: hela filtrets läge, ±0,6 oktav
    float res   = 0.5f;  // RES TRIM: hur långt resonansen orkar
    float acc   = 0.5f;  // ACC SVEP: hur fort gimmick-kretsen laddar
    float env   = 0.5f;  // ENV TRIM: envelopens djup
    float decay = 0.5f;  // DECAY TRIM: envelopernas tider
    float slide = 0.5f;  // SLIDE TID
    float pw    = 0.5f;  // PULSBREDD på fyrkanten
    float saw   = 0.5f;  // SÅGKRÖK: hur mycket kondensatorn kröker sågen
    float bleed = 0.5f;  // VCA-LÄCKA
};

// ---------------------------------------------------------------------------
// 303-filtret: diodstegen + högpass i resonansslingan, löst utan fördröjning (ZDF)
// ---------------------------------------------------------------------------
struct AktaFilter {
    DiodeLadder lad;
    float fsOS = 176400.f;
    float hpS = 0.f, hpG = 0.f, hpOut = 0.f;
    float tolG = 1.f;   // komponenttolerans: hela stegen lite snabbare/långsammare

    void prepare(float fs) {
        fsOS = fs; lad.reset(); hpS = 0.f; hpOut = 0.f;
        setFeedbackHP(100.f);   // vald efter mätning: kvar squelch även med låg cutoff
    }
    void reset() { lad.reset(); hpS = 0.f; hpOut = 0.f; }
    void setFeedbackHP(float hz) {
        const float g = std::tan(kPi * hz / fsOS);
        hpG = g / (1.f + g);
    }

    // fcHz: nominell brytfrekvens. K: 0..~17,5. sat: drive in i stegen.
    float process(float x, float fcHz, float K, float sat) {
        const float f = clampf(fcHz * 1.6f * tolG, 20.f, 0.40f * fsOS);
        lad.setG(std::tan(kPi * f / fsOS));
        auto& s1 = lad.s1; auto& s2 = lad.s2; auto& s3 = lad.s3; auto& s4 = lad.s4;
        s4.fb = 0.f; s3.fb = s4.fbOut(); s2.fb = s3.fbOut(); s1.fb = s2.fbOut();
        const float sigma = lad.SG1 * s1.fbOut() + lad.SG2 * s2.fbOut() + lad.SG3 * s3.fbOut() + s4.fbOut();
        // högpasset ligger i slingan: återkopplingen = K * HP(ut). HP(y) = (1-G)(y - s)
        const float Kp = K * (1.f - hpG);
        x *= 1.f + 0.035f * K;
        float u = (x - Kp * (sigma - hpS)) / (1.f + Kp * lad.GAMMA);
        constexpr float bias = 0.06f;
        u = (ftanh(sat * (u + bias)) - ftanh(sat * bias)) / sat;
        const float st = 0.30f + 0.12f * (sat - 1.f);
        s1.nl = s2.nl = s3.nl = s4.nl = st;
        const float y = s4.process(s3.process(s2.process(s1.process(u))));
        // uppdatera högpassets tillstånd med den riktiga utsignalen
        const float v = (y - hpS) * hpG;
        const float lp = v + hpS;
        hpS = flushDenorm(lp + v);
        hpOut = y - lp;
        return y;
    }
};

// ---------------------------------------------------------------------------
// Utgångssteget: högpass 24 Hz, ett brett tonsänk runt 7,5 kHz och ett allpass,
// som i originalets väg från filtret till utgången
// ---------------------------------------------------------------------------
struct AktaOut {
    Biquad notch;
    OnePoleHP hp;
    float apZ = 0.f, apC = 0.f;
    void prepare(float fs) {
        hp.setHz(24.f, fs); hp.reset();
        // brett sänk: biquad-notch, mittfrekvens 7,5 kHz, bandbredd ~4,7 oktaver, blandas till ~ -6 dB i mitten
        const double w0 = 2.0 * 3.14159265358979 * 7516.0 / fs;
        const double bw = 4.7;
        const double alpha = std::sin(w0) * std::sinh(std::log(2.0) / 2.0 * bw * w0 / std::sin(w0));
        const double a0 = 1.0 + alpha;
        notch.b0 = float(1.0 / a0); notch.b1 = float(-2.0 * std::cos(w0) / a0); notch.b2 = float(1.0 / a0);
        notch.a1 = float(-2.0 * std::cos(w0) / a0); notch.a2 = float((1.0 - alpha) / a0);
        notch.reset();
        const float t = std::tan(kPi * 14.f / fs);
        apC = (t - 1.f) / (t + 1.f); apZ = 0.f;
    }
    float process(float x) {
        x = hp.process(x);
        const float n = notch.process(x);
        x = 0.5f * x + 0.5f * n;
        // första ordningens allpass (fasvridning i botten, gör basen "rundare" i tiden)
        const float y = apC * x + apZ;
        apZ = flushDenorm(x - apC * y);
        return y;
    }
};

// ---------------------------------------------------------------------------
// ÄKTA-oscillatorn: kondensatorladdad såg (krökning går att trimma), fyrkant via
// transistorkurva med trimbar pulsbredd, polyBLEP mot vikning
// ---------------------------------------------------------------------------
struct AktaOsc {
    float phase = 0.f;
    float curve = 1.1f, pwOff = 0.12f;
    float norm = 1.f, tk = 1.f, bk = -1.f, sc = 1.f, mid = 0.f;
    static constexpr float kSq = 3.6f;

    void set(float sawTrim, float pwTrim) {
        curve = 0.35f + 1.5f * clampf(sawTrim, 0.f, 1.f);            // 0,5 -> 1,1 (som SYRA 2)
        pwOff = 0.12f + 0.28f * (clampf(pwTrim, 0.f, 1.f) - 0.5f);    // 0,5 -> ~45 % puls
        norm = 1.f / (1.f - std::exp(-curve));
        tk = ftanh(kSq * (1.f - pwOff)); bk = ftanh(kSq * (-1.f - pwOff));
        sc = 2.f / (tk - bk); mid = 0.5f * (tk + bk);
    }
    static float blep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
        if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
        return 0.f;
    }
    float rc(float ph) const { return 2.f * (1.f - std::exp(-curve * ph)) * norm - 1.f; }
    float process(float dt, float shape) {
        const float raw = rc(phase);
        const float b = blep(phase, dt);
        float y = raw - b;
        if (shape > 0.001f) {
            const float sq = (ftanh(kSq * (raw - pwOff)) - mid) * sc - b;
            y = y * (1.f - shape) + sq * shape;
        }
        phase += dt; if (phase >= 1.f) phase -= 1.f;
        return y;
    }
};

// Accentens "gimmick"-krets: tidskonstanten följer resonansratten.
// Låg resonans -> vass och snabb, hög resonans -> rund och långsam, och accenter i rad bygger på.
inline float gimmickTau(float res, float accTrim) {
    const float t = 0.0025f + 0.055f * res * res;
    return t * std::pow(4.f, 1.f - 2.f * clampf(accTrim, 0.f, 1.f));   // trim 0,5 = 1x, 0 = 4x långsammare, 1 = 4x snabbare
}

} // namespace syra
