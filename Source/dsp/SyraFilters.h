// SYRA — filterbank
// Alla filter körs i översamplad takt (se SyraEngine). Ramverksoberoende C++17, header-only.
#pragma once
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdint>

namespace syra {

constexpr float kPi = 3.14159265358979323846f;

inline float clampf(float x, float lo, float hi) { return std::min(hi, std::max(lo, x)); }

// Padé-approximerad tanh (snabb, mjuk mättning)
inline float ftanh(float x) {
    if (x > 4.97f) return 1.f;
    if (x < -4.97f) return -1.f;
    const float x2 = x * x;
    const float a = x * (135135.f + x2 * (17325.f + x2 * (378.f + x2)));
    const float b = 135135.f + x2 * (62370.f + x2 * (3150.f + x2 * 28.f));
    return a / b;
}

inline float flushDenorm(float x) { return std::fabs(x) < 1.0e-20f ? 0.f : x; }

// SYRA 2: FRÄTA 2, KAVITATION, SYRADIMMA och JÄSNING läggs till sist (gamla projekt behåller sina filter)
enum class FilterType : int { Diod = 0, Etsa, Frata, Korrosion, Rota, Lut, Oxid, Frata2, Kavitation, Syradimma, Jasning, Count };

inline const char* filterName(FilterType t) {
    switch (t) {
        case FilterType::Diod:      return "DIOD";
        case FilterType::Etsa:      return "ETSA";
        case FilterType::Frata:     return "FRÄTA";
        case FilterType::Korrosion: return "KORROSION";
        case FilterType::Rota:      return "RÖTA";
        case FilterType::Lut:       return "LUT";
        case FilterType::Oxid:      return "OXID";
        case FilterType::Frata2:    return "FRÄTA 2";
        case FilterType::Kavitation:return "KAVITATION";
        case FilterType::Syradimma: return "SYRADIMMA";
        case FilterType::Jasning:   return "JÄSNING";
        default:                    return "?";
    }
}

// ---------------------------------------------------------------------------
// Diodstegsfilter (303-kärnan). ZDF-modell av en 4-stegs diodstege där varje
// steg är kopplat till nästa (det är kopplingen som ger 303:ans gummiaktiga,
// lite "sneda" resonans jämfört med en Moog-stege).
// ---------------------------------------------------------------------------
struct DiodeStage {
    float alpha = 0, beta = 0, gamma = 1, delta = 0, epsilon = 0, a0 = 1, fb = 0, z1 = 0;
    float nl = 0.f;   // mättning i steget (dioderna i en riktig stege böjer av ljudet i varje steg, inte bara i ingången)
    float fbOut() const { return beta * (z1 + fb * delta); }
    float process(float x) {
        x = x * gamma + fb + epsilon * fbOut();
        if (nl > 0.f) x = ftanh(x * nl) / nl;
        const float v = (a0 * x - z1) * alpha;
        const float y = v + z1;
        z1 = flushDenorm(v + y);
        return y;
    }
    void reset() { z1 = 0; fb = 0; }
};

struct DiodeLadder {
    DiodeStage s1, s2, s3, s4;
    float GAMMA = 0, SG1 = 0, SG2 = 0, SG3 = 0;
    float lastG = -1.f;

    void reset() { s1.reset(); s2.reset(); s3.reset(); s4.reset(); lastG = -1.f; }

    void setG(float g) {
        if (g == lastG) return;
        lastG = g;
        const float G4 = 0.5f * g / (1.f + g);
        const float G3 = 0.5f * g / (1.f + g - 0.5f * g * G4);
        const float G2 = 0.5f * g / (1.f + g - 0.5f * g * G3);
        const float G1 = g / (1.f + g - g * G2);
        GAMMA = G4 * G3 * G2 * G1;
        SG1 = G4 * G3 * G2; SG2 = G4 * G3; SG3 = G4;
        const float G = g / (1.f + g);
        s1.alpha = s2.alpha = s3.alpha = s4.alpha = G;
        s1.beta = 1.f / (1.f + g - g * G2);
        s2.beta = 1.f / (1.f + g - 0.5f * g * G3);
        s3.beta = 1.f / (1.f + g - 0.5f * g * G4);
        s4.beta = 1.f / (1.f + g);
        s1.gamma = 1.f + G1 * G2; s2.gamma = 1.f + G2 * G3; s3.gamma = 1.f + G3 * G4; s4.gamma = 1.f;
        s1.delta = g; s2.delta = s3.delta = s4.delta = 0.5f * g;
        s1.epsilon = G2; s2.epsilon = G3; s3.epsilon = G4; s4.epsilon = 0.f;
        s1.a0 = 1.f; s2.a0 = s3.a0 = s4.a0 = 0.5f;
    }

    // K: 0..~17 (självsvängning nära 17). sat: mättning in i stegen.
    float process(float x, float K, float sat) {
        s4.fb = 0.f;
        s3.fb = s4.fbOut();
        s2.fb = s3.fbOut();
        s1.fb = s2.fbOut();
        const float sigma = SG1 * s1.fbOut() + SG2 * s2.fbOut() + SG3 * s3.fbOut() + s4.fbOut();
        x *= 1.f + 0.05f * K;   // lätt kompensation: en 303 ska tunnas ut av resonansen
        float u = (x - K * sigma) / (1.f + K * GAMMA);
        // ingången: lite osymmetrisk (transistorernas arbetspunkt), det ger jämna övertoner = fetare
        constexpr float bias = 0.07f;
        u = (ftanh(sat * (u + bias)) - ftanh(sat * bias)) / sat;
        // stegen: mjukare mättning ju mer drive, så resonansen blir gummiaktig och aldrig glasartad
        const float st = 0.28f + 0.12f * (sat - 1.f);
        s1.nl = s2.nl = s3.nl = s4.nl = st;
        return s4.process(s3.process(s2.process(s1.process(u))));
    }
};

// ---------------------------------------------------------------------------
// Moog-liknande transistorstege (ZDF), 24 dB. Bas för ETSA och KORROSION.
// ---------------------------------------------------------------------------
struct MoogLadder {
    float s[4] { 0, 0, 0, 0 };
    void reset() { s[0] = s[1] = s[2] = s[3] = 0; }
    // k: 0..4 (självsvängning vid ~4)
    float process(float x, float g, float k, float drive) {
        const float G = g / (1.f + g);
        const float b = 1.f / (1.f + g);
        const float sig = (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]) * b;
        const float G4 = G * G * G * G;
        float u = (x * (1.f + 0.15f * k) - k * sig) / (1.f + k * G4);
        u = ftanh(drive * u) / drive;
        for (int i = 0; i < 4; ++i) {
            const float v = (u - s[i]) * G;
            const float y = v + s[i];
            s[i] = flushDenorm(y + v);
            u = y;
        }
        return u;
    }
};

// ---------------------------------------------------------------------------
// ZDF state-variable (Simper/Zavalishin)
// ---------------------------------------------------------------------------
struct SVF {
    float ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    void process(float x, float g, float k, float& lp, float& bp, float& hp) {
        const float a1 = 1.f / (1.f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = flushDenorm(2.f * v1 - ic1);
        ic2 = flushDenorm(2.f * v2 - ic2);
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
};

// Enkel DC-spärr
struct DCBlock {
    float x1 = 0, y1 = 0, R = 0.9995f;
    void reset() { x1 = y1 = 0; }
    float process(float x) { const float y = x - x1 + R * y1; x1 = x; y1 = flushDenorm(y); return y; }
};

// ---------------------------------------------------------------------------
// SyraFilter: väljer filtertyp. Alla lägen tar samma 4 kontroller:
//   fcHz, reso (0..1), drive (0..1), aux (filterenvelopet 0..1, används av LUT)
// ---------------------------------------------------------------------------
class SyraFilter {
public:
    void prepare(float fs) { fsOS = fs; reset(); }

    void reset() {
        diode.reset(); moog.reset(); svfA.reset(); svfB.reset();
        chLp = chBp = 0; comb.fill(0.f); combPos = 0; holdCount = 0; holdVal = 0;
        dc.reset(); lastOut = 0;
        diode2.reset(); dc2.reset(); fold = 0; bub = 0; bubCut = 0; fm = 0;
        for (auto& a : ap) a = 0.f;
        apFb = 0; mist = 0; yeast = 0; yeastT = 0; yeastCount = 0;
    }

    void setType(FilterType t) {
        if (t != type) { type = t; reset(); }
    }
    FilterType getType() const { return type; }

    float process(float x, float fcHz, float reso, float drive, float aux) {
        fcHz = clampf(fcHz, 20.f, std::min(20000.f, 0.40f * fsOS));
        const float g = std::tan(kPi * fcHz / fsOS);
        float y = 0.f;
        switch (type) {
            case FilterType::Diod: {
                diode.setG(gDiod(fcHz));
                y = diode.process(x, diodeK(reso, 17.3f), 1.0f + drive * 2.5f) * 1.7f;
                break;
            }
            case FilterType::Etsa: {
                // ren, vass 24 dB-stege: "etsar" fram övertoner
                y = moog.process(x, g, reso * 4.15f, 0.8f + drive * 2.f) * 1.25f;
                break;
            }
            case FilterType::Frata: {
                // diodstege som sedan "äts upp": vikning + asymmetri EFTER filtret,
                // så resonansen viks till nya övertoner i stället för att kvävas
                diode.setG(gDiod(fcHz));
                float y0 = diode.process(x, diodeK(reso, 16.6f), 1.5f + drive * 2.f);
                const float d = 2.f + drive * 5.f;
                float f = std::sin(y0 * d) + 0.12f * y0 * y0 * d;
                y = dc.process(ftanh(f * 1.3f)) * 0.75f;
                break;
            }
            case FilterType::Korrosion: {
                // stege med kamfilter i återkopplingen -> metallisk rost
                const float combHz = fcHz * 0.37f;
                float D = clampf(fsOS / combHz, 2.f, float(kCombSize - 2));
                const float rp = float(combPos) - D;
                float rpos = rp < 0 ? rp + kCombSize : rp;
                const int i0 = int(rpos);
                const float fr = rpos - float(i0);
                const float c = comb[size_t(i0)] * (1.f - fr) + comb[size_t((i0 + 1) % kCombSize)] * fr;
                const float k = 2.25f * std::pow(reso, 1.4f);
                const float fb = 0.55f * lastOut + 0.45f * c;
                float u = ftanh((x - k * fb) * (1.2f + drive * 2.f));
                y = moog.process(u, g, 0.f, 1.f);
                comb[size_t(combPos)] = y;
                combPos = (combPos + 1) % kCombSize;
                lastOut = y;
                y *= 1.6f;
                break;
            }
            case FilterType::Rota: {
                // sample-and-hold-röta före en resonant 12 dB SVF + bitröta
                const int hold = 2 + int(drive * 26.f);
                if (++holdCount >= hold) { holdCount = 0; holdVal = x; }
                float lp, bp, hp;
                svfA.process(holdVal, g, 2.f - reso * 1.95f, lp, bp, hp);
                const float steps = std::pow(2.f, 11.f - drive * 6.f);
                y = std::round(ftanh(lp * 1.3f) * steps) / steps;
                y *= 1.1f;
                break;
            }
            case FilterType::Lut: {
                // två bandpass i formantpar: "pratar" med envelopet
                const float ratio = 2.1f + aux * 1.6f;
                const float g2 = std::tan(kPi * clampf(fcHz * ratio, 20.f, 0.40f * fsOS) / fsOS);
                const float k = 1.f / (1.2f + reso * 14.f);
                float lp1, bp1, hp1, lp2, bp2, hp2;
                const float xin = ftanh(x * (1.f + drive * 3.f));
                svfA.process(xin, g, k, lp1, bp1, hp1);
                svfB.process(xin, g2, k * 1.3f, lp2, bp2, hp2);
                y = (0.75f * bp1 + 0.5f * bp2 + 0.4f * lp1) * 0.75f;
                break;
            }
            case FilterType::Oxid: {
                // MS-20-aktigt skrik: Chamberlin med olinjär resonans
                const float f = clampf(2.f * std::sin(kPi * fcHz / fsOS), 0.f, 0.55f);
                const float q = clampf(1.4f - reso * 1.38f, 0.02f, 1.4f);
                const float xin = x * (1.f + drive * 2.f);
                const float hpS = xin - chLp - q * chBp;
                chBp += f * hpS;
                chBp = 1.6f * ftanh(chBp * 0.625f);
                chLp = flushDenorm(chLp + f * chBp);
                chBp = flushDenorm(chBp);
                y = (chLp + 0.35f * chBp) * 0.7f;
                break;
            }
            case FilterType::Frata2: {
                // FRÄTA 2: syran äter inne i slingan. Utgången viks och skickas tillbaka in i stegen,
                // så resonansen skriker, viks och föder nya toner som filtret sen stämmer in sig på.
                diode.setG(gDiod(fcHz));
                const float d = 3.f + drive * 9.f;
                const float back = std::sin(fold * d) * (0.7f + 1.3f * reso) + 0.25f * fold * fold;
                const float y0 = diode.process(x - back, diodeK(reso, 13.5f), 1.3f + drive * 2.2f);
                fold = flushDenorm(dc2.process(y0));
                y = ftanh(dc.process(y0 + 0.35f * std::sin(y0 * d * 0.5f)) * 1.25f) * 0.9f;
                break;
            }
            case FilterType::Kavitation: {
                // KAVITATION: bubblor som imploderar i resonansen. Filtret frekvensmodulerar sig självt med sitt
                // bandpass, och när resonansen svänger starkt föds bubblor: korta knallar som slår ner frekvensen.
                const float lvl = std::fabs(fm);
                rng = rng * 1664525u + 1013904223u;
                const float r = float(rng >> 8) * (1.f / 16777216.f);
                const float chance = (0.00015f + 0.003f * drive) * (0.3f + 5.f * lvl * reso);
                if (r < chance) { bub = 0.6f + 0.8f * float((rng >> 3) & 255) / 255.f; bubCut = 0.5f + 0.5f * r / std::max(chance, 1e-9f); }
                bub *= 0.9965f;
                const float fmOct = fm * (0.6f + drive * 2.6f) - bub * bubCut * 2.2f;
                const float fc2 = clampf(fcHz * std::exp2(clampf(fmOct, -4.f, 3.f)), 20.f, 0.40f * fsOS);
                const float g2 = std::tan(kPi * fc2 / fsOS);
                float lp, bp, hp;
                const float k = clampf(2.f - reso * 1.97f - bub * 0.3f, 0.015f, 2.f);
                svfA.process(ftanh(x * (1.f + drive * 1.5f)) + bub * 0.04f * (r - 0.5f), g2, k, lp, bp, hp);
                fm = flushDenorm(ftanh(bp * 1.5f));
                // en andra, mörkare pol rundar av
                float lp2, bp2, hp2;
                svfB.process(lp, g2 * 1.4f, 1.3f, lp2, bp2, hp2);
                y = ftanh((lp2 + 0.3f * bp) * 0.8f) * 0.34f;
                break;
            }
            case FilterType::Syradimma: {
                // SYRADIMMA: en 24 dB-stege med en dimma av allpassfilter runt sig. Resonansen smetas ut till
                // ett spöklikt, svävande kamfilter som glider med envelopet.
                const float lp = moog.process(x, g, reso * 3.3f, 0.9f + drive * 1.8f);
                rng = rng * 1664525u + 1013904223u;
                mist += ((float(rng >> 8) * (1.f / 8388608.f) - 1.f) - mist) * 0.00002f;   // långsamt fladder
                const float fa = clampf(fcHz * (0.55f + 1.2f * aux) * (1.f + 0.25f * mist), 30.f, 0.35f * fsOS);
                const float t = std::tan(kPi * fa / fsOS);
                const float a = (t - 1.f) / (t + 1.f);
                float u = lp + apFb * (0.35f + 0.55f * reso);
                for (auto& z : ap) {           // sex första ordningens allpass i rad
                    const float yA = a * u + z;
                    z = flushDenorm(u - a * yA);
                    u = yA;
                }
                apFb = flushDenorm(ftanh(u));
                y = (lp * 0.65f + u * (0.45f + 0.3f * drive)) * 0.36f;
                break;
            }
            case FilterType::Jasning: {
                // JÄSNING: tonen börjar ren och jäser när den klingar av. Ju lägre envelopet är, desto mer
                // gungar frekvensen och desto mer växer en andra, sur topp fram bredvid den första.
                const float rot = 0.25f + 0.75f * std::sqrt(1.f - clampf(aux, 0.f, 1.f));   // jäser redan under tonen
                if (--yeastCount <= 0) {
                    rng = rng * 1664525u + 1013904223u;
                    yeastT = float(rng >> 8) * (1.f / 8388608.f) - 1.f;
                    yeastCount = int(fsOS * (0.03f + 0.09f * float((rng >> 4) & 255) / 255.f));
                }
                yeast += (yeastT - yeast) * (60.f / fsOS);
                const float wob = std::exp2(yeast * rot * (0.5f + 0.9f * drive));
                diode.setG(gDiod(fcHz * wob));
                const float y0 = diode.process(x, diodeK(clampf(reso * (0.75f + 0.3f * rot), 0.f, 1.f), 16.8f), 1.2f + drive * 2.f);
                diode2.setG(gDiod(fcHz * wob * (1.5f + 0.12f * yeast)));
                const float y1 = diode2.process(x, diodeK(clampf(reso * (0.5f + 0.6f * rot), 0.f, 1.f), 15.f), 1.6f + drive * 2.f);
                y = (y0 * 1.5f + y1 * rot * 1.8f) * (1.f - 0.2f * rot);
                break;
            }
            default: break;
        }
        return y;
    }

private:
    // Diodstegens resonanstopp ligger på ~0,6x g-frekvensen -> kompensera så ratten stämmer
    float gDiod(float fcHz) const {
        return std::tan(kPi * clampf(fcHz * 1.6f, 20.f, 0.40f * fsOS) / fsOS);
    }
    // Resonansen växer brant nära K=17: kurva så ratten känns jämn
    static float diodeK(float reso, float kMax) { return kMax * std::pow(reso, 0.6f); }

    static constexpr int kCombSize = 8192;
    float fsOS = 176400.f;
    FilterType type = FilterType::Diod;
    DiodeLadder diode, diode2;
    MoogLadder moog;
    DCBlock dc2;
    std::array<float, 6> ap {};
    float fold = 0, bub = 0, bubCut = 0, fm = 0, apFb = 0, mist = 0, yeast = 0, yeastT = 0;
    int yeastCount = 0;
    uint32_t rng = 0x1234567u;
    SVF svfA, svfB;
    DCBlock dc;
    float chLp = 0, chBp = 0;
    std::array<float, kCombSize> comb {};
    int combPos = 0;
    int holdCount = 0;
    float holdVal = 0;
    float lastOut = 0;
};

} // namespace syra
