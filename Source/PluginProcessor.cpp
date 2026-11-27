#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Licens.h"

using namespace syra;

static const float kDelayBeats[] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
static const int kCycleBars[] = { 4, 8, 16, 32 };

static bool samePattern (const Pattern& a, const Pattern& b)
{
    if (a.length != b.length) return false;
    for (size_t k = 0; k < 16; ++k)
    {
        const auto& x = a.s[k]; const auto& y = b.s[k];
        if (x.note != y.note || x.oct != y.oct || x.on != y.on || x.acc != y.acc || x.slide != y.slide || x.lock != y.lock) return false;
    }
    return true;
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout SyraProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x * 100.f)) + " %"; });
    auto unit = [&] (const char* id, const String& name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.f, 1.f), def, pct));
    };
    auto choice = [&] (const char* id, const String& name, StringArray items, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };
    auto boolean = [&] (const char* id, const String& name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto u8 = [] (const char* s) { return String::fromUTF8 (s); };

    // OSCILLATOR
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::vag, 1 }, u8 ("Våg"), NormalisableRange<float> (0.f, 1.f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) {
            return x < 0.02f ? String ("SAW") : (x > 0.98f ? String ("SQR") : String (roundToInt (x * 100.f)) + " %"); })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::stam, 1 }, u8 ("Stäm"), NormalisableRange<float> (-12.f, 12.f, 0.01f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (x, 2) + " st"; })));
    unit (ParamIDs::sub, "Sub", 0.12f);
    choice (ParamIDs::subokt, "Sub okt", { "-1 OKT", "-2 OKT" }, 0);
    boolean (ParamIDs::dubbel, u8 ("Dubbla röster"), false);
    unit (ParamIDs::detune, "Detune", 0.35f);
    unit (ParamIDs::bredd, "Bredd", 0.8f);

    // FILTER
    choice (ParamIDs::filtertyp, "Filter", { "DIOD", "ETSA", u8 ("FRÄTA"), "KORROSION", u8 ("RÖTA"), "LUT", "OXID", u8 ("FRÄTA 2"), "KAVITATION", "SYRADIMMA", u8 ("JÄSNING") }, 0);
    unit (ParamIDs::cutoff, "Cutoff", 0.42f);
    unit (ParamIDs::reso, "Resonans", 0.70f);
    unit (ParamIDs::envmod, "Env mod", 0.55f);
    unit (ParamIDs::decay, "Decay", 0.35f);
    unit (ParamIDs::driv, "Driv", 0.30f);

    // ACCENT
    unit (ParamIDs::accent, "Accent", 0.70f);
    unit (ParamIDs::wow, "Wow", 0.50f);
    unit (ParamIDs::slide, "Slide", 0.35f);

    // EFFEKTER
    unit (ParamIDs::dist, "Pedaldist", 0.f);
    unit (ParamIDs::distgrad, "Dist grad", 0.5f);
    unit (ParamIDs::distton, "Dist ton", 0.5f);
    unit (ParamIDs::delay, "Dubdelay", 0.f);
    choice (ParamIDs::delaytid, "Delay tid", { "1/16", "1/8", "3/16", "1/4", "3/8", "1/2" }, 2);
    unit (ParamIDs::delayfb, u8 ("Delay återkoppling"), 0.45f);
    unit (ParamIDs::delayton, "Delay ton", 0.45f);
    unit (ParamIDs::rum, "Rum", 0.f);
    unit (ParamIDs::rumstorlek, "Rum storlek", 0.35f);

    // MAKRON
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::syrahalt, 1 }, "Syrahalt pH", NormalisableRange<float> (0.f, 14.f, 0.01f), 7.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return "pH " + String (x, 1); })));
    unit (ParamIDs::squelch, "Squelch", 0.f);
    unit (ParamIDs::dubb, "Dubb", 0.f);
    unit (ParamIDs::brann, u8 ("Bränn"), 0.f);

    // LJUDMODELL: ANALOG = komponentavvikelser och drift, KVALITET = 4x eller 8x översampling
    unit (ParamIDs::analog, "Analog", 0.4f);
    unit (ParamIDs::alder, u8 ("Ålder"), 0.f);
    choice (ParamIDs::kvalitet, "Kvalitet", { "NORMAL", u8 ("HÖG") }, 0);

    // SYRA 3: MOTOR (ÄKTA = ny 303-krets, SYRA 2 = gamla motorn, DJÄVUL = ÄKTA med större omfång)
    choice (ParamIDs::motor, "Motor", { u8 ("ÄKTA"), "SYRA 2", u8 ("DJÄVUL") }, 0);
    // KALIBRERING: dolda trimmar, 50 % = fabriksinställd maskin
    unit (ParamIDs::kvcf,   "Kal VCF", 0.5f);
    unit (ParamIDs::kres,   "Kal Reso", 0.5f);
    unit (ParamIDs::kacc,   "Kal Accentsvep", 0.5f);
    unit (ParamIDs::kenv,   "Kal Env", 0.5f);
    unit (ParamIDs::kdecay, "Kal Decay", 0.5f);
    unit (ParamIDs::kslide, "Kal Slide", 0.5f);
    unit (ParamIDs::kpw,    "Kal Pulsbredd", 0.5f);
    unit (ParamIDs::ksaw,   u8 ("Kal Sågkrök"), 0.5f);
    unit (ParamIDs::kbleed, u8 ("Kal VCA-läcka"), 0.5f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::vibhast, 1 }, "Vibrato hast", NormalisableRange<float> (0.f, 1.f), 0.3f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) {
            const float hz = 0.2f * std::pow (4000.f, x);
            return hz < 10.f ? String (hz, 2) + " Hz" : String (roundToInt (hz)) + " Hz"; })));
    unit (ParamIDs::vibdjup, "Vibrato djup", 0.f);
    unit (ParamIDs::trasig,  "Trasig", 0.f);

    // SYRA 3: SEKVENSERAREN
    choice (ParamIDs::seqtakt, "Steg", { "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 2);
    choice (ParamIDs::seqriktn, "Riktning", { "FRAM", "BAK", "PENDEL", "SLUMP", "SPEGEL" }, 0);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::acclangd, 1 }, u8 ("Accentlängd"), 0, 16, 0));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::slidelangd, 1 }, u8 ("Slidelängd"), 0, 16, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::chans, 1 }, "Sannolikhet", NormalisableRange<float> (0.f, 1.f), 1.f, pct));
    choice (ParamIDs::arp, "Arp", { "AV", "UPP", "NER", "UPP/NER", "SLUMP", "SOM SPELAT" }, 0);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::arpokt, 1 }, "Arp oktaver", 1, 3, 1));
    choice (ParamIDs::variant, "Variant", { "A", "B", "C", "D", "E", "F", "G", "H" }, 0);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::kedja, 1 }, "Kedja", 1, 8, 1));

    // SYRA 3: MODULATION
    {
        StringArray shapes, dests, takter { "1/16", "1/8", "1/4", "1/2", "1 TAKT", "2 TAKTER", "4 TAKTER", "8 TAKTER", "16 TAKTER", "FRI" };
        for (int i = 0; i < (int) ModShape::Count; ++i) shapes.add (u8 (modShapeName (i)));
        for (int i = 0; i < (int) ModDest::Count; ++i) dests.add (u8 (modDestName (i)));
        for (int m = 0; m < 3; ++m)
        {
            const String nm = "Mod " + String (m + 1) + " ";
            choice (ParamIDs::lfoForm[m], nm + "form", shapes, 0);
            choice (ParamIDs::lfoTakt[m], nm + "takt", takter, 4);
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::lfoHz[m], 1 }, nm + "Hz",
                NormalisableRange<float> (0.05f, 20.f, 0.f, 0.3f), 1.f, AudioParameterFloatAttributes().withLabel ("Hz")));
            choice (ParamIDs::lfoMal[m], nm + u8 ("mål"), dests, 0);
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::lfoMangd[m], 1 }, nm + u8 ("mängd"),
                NormalisableRange<float> (-1.f, 1.f), 0.f,
                AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return (x >= 0 ? "+" : "") + String (roundToInt (x * 100.f)) + " %"; })));
        }
    }
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::svep, 1 }, "Svep", NormalisableRange<float> (-1.f, 1.f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return (x >= 0 ? "+" : "") + String (roundToInt (x * 100.f)) + " %"; })));
    choice (ParamIDs::sveplangd, u8 ("Svep längd"), { "8 TAKTER", "16 TAKTER", "32 TAKTER" }, 1);
    choice (ParamIDs::svepform, "Svep form", { "UPP", "UPP/NER", "TRAPPA" }, 0);
    unit (ParamIDs::pump, "Pump", 0.f);
    unit (ParamIDs::pumprel, "Pump release", 0.4f);
    choice (ParamIDs::pumptakt, "Pump takt", { "1/4", "1/8", "1/2" }, 0);

    // SYRA 3: EFFEKTER
    {
        StringArray dt, fx;
        for (int i = 0; i < (int) DistType::Count; ++i) dt.add (u8 (distTypeName (i)));
        for (int i = 0; i < (int) FxType::Count; ++i) fx.add (u8 (fxTypeName (i)));
        choice (ParamIDs::disttyp, "Dist typ", dt, 0);
        unit (ParamIDs::komp, "Komp", 0.f);
        choice (ParamIDs::komppos, "Komp plats", { u8 ("FÖRE DIST"), "EFTER DIST" }, 0);
        const int def[5] = { (int) FxType::Delay, (int) FxType::Rum, (int) FxType::Chorus, (int) FxType::Fas, (int) FxType::Eq };
        for (int i = 0; i < 5; ++i) choice (ParamIDs::fxPlats[i], "Effekt " + String (i + 1), fx, def[i]);
        unit (ParamIDs::chorhast, "Chorus hast", 0.3f);   unit (ParamIDs::chordjup, "Chorus djup", 0.5f);
        unit (ParamIDs::chormix, "Chorus mix", 0.f);
        unit (ParamIDs::flanhast, "Flanger hast", 0.2f);  unit (ParamIDs::flandjup, "Flanger djup", 0.6f);
        unit (ParamIDs::flanfb, "Flanger feedback", 0.5f); unit (ParamIDs::flanmix, "Flanger mix", 0.f);
        unit (ParamIDs::fashast, "Fas hast", 0.25f);      unit (ParamIDs::fasdjup, "Fas djup", 0.6f);
        unit (ParamIDs::fasfb, "Fas feedback", 0.4f);     unit (ParamIDs::fasmix, "Fas mix", 0.f);
        auto db = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) {
            const float d = (x - 0.5f) * 24.f; return (d >= 0 ? "+" : "") + String (d, 1) + " dB"; });
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::eqlag, 1 }, u8 ("EQ låg"), NormalisableRange<float> (0.f, 1.f), 0.5f, db));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::eqmitt, 1 }, "EQ mitt", NormalisableRange<float> (0.f, 1.f), 0.5f, db));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::eqhog, 1 }, u8 ("EQ hög"), NormalisableRange<float> (0.f, 1.f), 0.5f, db));
        unit (ParamIDs::limit, "Limit", 0.f);
    }

    // SEKVENSERARE
    boolean (ParamIDs::seqpa, u8 ("Sekvenserare på"), true);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::seqlangd, 1 }, u8 ("Längd"), 1, 16, 16));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::swing, 1 }, "Swing", NormalisableRange<float> (0.f, 0.6f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (50.f + x * 25.f)) + " %"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::gate, 1 }, "Gate", NormalisableRange<float> (0.1f, 0.95f), 0.55f, pct));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::transp, 1 }, "Transponera", -12, 12, 0));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::niva, 1 }, u8 ("Nivå"),
        NormalisableRange<float> (-24.f, 6.f, 0.1f), 0.f, AudioParameterFloatAttributes().withLabel ("dB")));

    // SYRA 2: VÄVEN
    unit (ParamIDs::flata, u8 ("Fläta"), 0.f);
    unit (ParamIDs::smitta, "Smitta", 0.f);
    unit (ParamIDs::upplos, u8 ("Upplösning"), 0.f);
    choice (ParamIDs::upplostakt, u8 ("Upplösning takter"), { "4 TAKTER", "8 TAKTER", "16 TAKTER", "32 TAKTER" }, 2);
    unit (ParamIDs::mutation, "Mutation", 0.f);
    unit (ParamIDs::minne, "Minne", 0.5f);
    const char* modName[3] = { "", "Betsel", "Lake" };
    for (int m = 1; m < 3; ++m)
    {
        const String nm (modName[m]);
        boolean (ParamIDs::modPa[m], nm + u8 (" på"), false);
        unit (ParamIDs::modNiva[m], nm + u8 (" nivå"), 0.8f);
        choice (ParamIDs::modOkt[m], nm + " oktav", { "-1 OKT", "0", "+1 OKT" }, m == 1 ? 2 : 1);
        choice (ParamIDs::modFilter[m], nm + " filter", { "DIOD", "ETSA", u8 ("FRÄTA"), "KORROSION", u8 ("RÖTA"), "LUT", "OXID", u8 ("FRÄTA 2"), "KAVITATION", "SYRADIMMA", u8 ("JÄSNING") }, m == 1 ? 2 : 5);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::modLjus[m], 1 }, nm + " ljus",
            NormalisableRange<float> (-1.f, 1.f), m == 1 ? 0.1f : -0.15f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return (x >= 0 ? "+" : "") + String (roundToInt (x * 100.f)); })));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::modPan[m], 1 }, nm + " panorering",
            NormalisableRange<float> (-1.f, 1.f), m == 1 ? -0.4f : 0.4f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) {
                return std::abs (x) < 0.02f ? String ("C") : (x < 0 ? "L" : "R") + String (roundToInt (std::abs (x) * 100.f)); })));
    }

    // SYRA 2: DJÄVUL (Devil Fish-moddarna). Viloläget ger exakt det gamla ljudet.
    unit (ParamIDs::dffm, "Filter FM", 0.f);
    unit (ParamIDs::dfsvep, "Accentsvep", 0.5f);
    unit (ParamIDs::dfmuff, "Muffler", 0.f);
    unit (ParamIDs::dfvca, "VCA decay", 1.f);
    // SYRA 2: GRUND (sub-baslagret)
    unit (ParamIDs::grund, "Grund", 0.f);
    unit (ParamIDs::grundton, "Grund ton", 0.f);
    unit (ParamIDs::grundlang, u8 ("Grund längd"), 1.f);
    unit (ParamIDs::grundknapp, u8 ("Grund knäpp"), 0.3f);
    unit (ParamIDs::grunddriv, "Grund driv", 0.2f);
    choice (ParamIDs::grundokt, "Grund oktav", { "0", "-1 OKT", "-2 OKT" }, 1);
    // SYRA 2: MIDI UT. Sekvenserarens toner skickas också ut som MIDI, så SYRA kan spela andra maskiner.
    boolean (ParamIDs::midiut, "MIDI ut", false);

    return { p.begin(), p.end() };
}

//==============================================================================
SyraProcessor::SyraProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SYRA", createLayout())
{
    // ANALOG: varje ny SYRA är en egen maskin. Numret sparas i projektet, så samma maskin kommer tillbaka.
    unitSeed = juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1;
    apvts.state.setProperty ("enhet", (int) unitSeed, nullptr);
    pendingUnit.store (unitSeed);
    pattern = factoryPresets()[0].sound.pat;
    audioPattern = pattern;
    vars.fill (pattern);   // SYRA 3: alla varianter börjar som en kopia
    chainPats = vars;
    currentName = juce::String::fromUTF8 (factoryPresets()[0].name.c_str());
    regenModules (303);
#if SYRA_TEST_UNLOCKED
    licens::upplast().store (true);
#else
    licens::kontrollera();   // finns en giltig nyckel (eller bundle-nyckel) på datorn?
#endif
}

//==============================================================================
// VÄVEN: BETSEL och LAKE får egna slingor som är släkt med huvudmönstret.
// BETSEL = huvudmönstret förskjutet och omskrivet (svarar på SÅR), LAKE = en ny, glesare slinga i samma skala.
void SyraProcessor::regenModules (juce::uint32 seed)
{
    const Pattern main = getPattern();
    const PatternStyle st = bankStyle (currentBank.load());
    std::mt19937 rng (seed);
    Pattern b = main;
    b.length = 16;
    shiftPattern (b, 1); shiftPattern (b, 1); shiftPattern (b, 1);
    mutatePattern (b, st, rng, 6);
    Pattern l;
    PatternStyle ls = st;
    ls.density = juce::jmax (0.35f, st.density - 0.25f);
    ls.slideP = juce::jmin (0.6f, st.slideP + 0.2f);
    ls.length = 16;
    randomizePattern (l, ls, rng);
    l.length = 16;
    const juce::SpinLock::ScopedLockType lock (patternLock);
    modPat[1] = b;
    modPat[2] = l;
}

Pattern SyraProcessor::getModPattern (int m) const
{
    const juce::SpinLock::ScopedLockType lock (patternLock);
    return m == 0 ? pattern : modPat[(size_t) juce::jlimit (1, 2, m)];
}

void SyraProcessor::setModPattern (int m, const Pattern& p)
{
    if (m == 0) { setPattern (p); return; }
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        modPat[(size_t) juce::jlimit (1, 2, m)] = p;
    }
    ++patternVersion;
}

Pattern SyraProcessor::liveModPattern (int m) const
{
    const juce::SpinLock::ScopedLockType lock (patternLock);
    return livePat[(size_t) juce::jlimit (0, 2, m)];
}

bool SyraProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

SyraParams SyraProcessor::readParams() const
{
    SyraParams p;
    p.waveform    = v (ParamIDs::vag);
    p.tune        = v (ParamIDs::stam);
    p.subLevel    = v (ParamIDs::sub);
    p.subOctave   = juce::roundToInt (v (ParamIDs::subokt)) + 1;
    p.doubleVoice = v (ParamIDs::dubbel) > 0.5f;
    p.detune      = v (ParamIDs::detune);
    p.width       = v (ParamIDs::bredd);
    p.filterType  = (FilterType) juce::jlimit (0, (int) FilterType::Count - 1, juce::roundToInt (v (ParamIDs::filtertyp)));
    p.cutoff      = v (ParamIDs::cutoff);
    p.resonance   = v (ParamIDs::reso);
    p.envMod      = v (ParamIDs::envmod);
    p.decay       = v (ParamIDs::decay);
    p.filterDrive = v (ParamIDs::driv);
    p.accent      = v (ParamIDs::accent);
    p.wow         = v (ParamIDs::wow);
    p.slideTime   = v (ParamIDs::slide);
    p.distMix     = v (ParamIDs::dist);
    p.distAmount  = v (ParamIDs::distgrad);
    p.distTone    = v (ParamIDs::distton);
    p.delayMix    = v (ParamIDs::delay);
    p.delayBeats  = kDelayBeats[juce::jlimit (0, 5, juce::roundToInt (v (ParamIDs::delaytid)))];
    p.delayFeedback = v (ParamIDs::delayfb) * 0.9f;
    p.delayTone   = v (ParamIDs::delayton);
    p.roomMix     = v (ParamIDs::rum);
    p.roomSize    = v (ParamIDs::rumstorlek);
    p.syrahaltPH  = v (ParamIDs::syrahalt);
    p.volume      = 0.8f * juce::Decibels::decibelsToGain (v (ParamIDs::niva));
    p.analog      = v (ParamIDs::analog);
    p.age         = v (ParamIDs::alder);
    p.motor       = juce::jlimit (0, 2, juce::roundToInt (v (ParamIDs::motor)));
    p.kal.vcf     = v (ParamIDs::kvcf);     p.kal.res   = v (ParamIDs::kres);
    p.kal.acc     = v (ParamIDs::kacc);     p.kal.env   = v (ParamIDs::kenv);
    p.kal.decay   = v (ParamIDs::kdecay);   p.kal.slide = v (ParamIDs::kslide);
    p.kal.pw      = v (ParamIDs::kpw);      p.kal.saw   = v (ParamIDs::ksaw);
    p.kal.bleed   = v (ParamIDs::kbleed);
    p.vibRate     = v (ParamIDs::vibhast);  p.vibDepth  = v (ParamIDs::vibdjup);
    p.trasig      = v (ParamIDs::trasig);
    readFx (p);
    p.dfFilterFM  = v (ParamIDs::dffm);
    p.dfSweep     = v (ParamIDs::dfsvep);
    p.dfMuffler   = v (ParamIDs::dfmuff);
    p.dfAmpDecay  = v (ParamIDs::dfvca);
    p.grund       = v (ParamIDs::grund);
    p.grundTon    = v (ParamIDs::grundton);
    p.grundLen    = v (ParamIDs::grundlang);
    p.grundKnapp  = v (ParamIDs::grundknapp);
    p.grundDrive  = v (ParamIDs::grunddriv);
    p.grundOct    = juce::roundToInt (v (ParamIDs::grundokt));
    applyMacros (p, v (ParamIDs::squelch), v (ParamIDs::dubb), v (ParamIDs::brann));
    return p;
}

void SyraProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    heldKeys.reserve (16);
    sr = sampleRate;
    engine.prepare (sampleRate);
    engine.setUnit (unitSeed);
    engine.setOversampling (juce::roundToInt (v (ParamIDs::kvalitet)) == 1 ? 8 : 4);
    engine.setParams (readParams());
    clock.reset();
    bufL.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.f);
    bufR.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.f);
    mL.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.f);
    mR.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.f);
    for (int m = 0; m < 2; ++m)
    {
        modEng[(size_t) m].prepare (sampleRate);
        modEng[(size_t) m].setUnit (unitSeed * 2654435761u + (juce::uint32) m * 977u + 1u);   // egna komponenter
        modEng[(size_t) m].setOversampling (juce::roundToInt (v (ParamIDs::kvalitet)) == 1 ? 8 : 4);
        modEng[(size_t) m].setParams (readParams());
        modClk[(size_t) m].reset();
        modTail[(size_t) m] = 0; modWasOn[(size_t) m] = false;
    }
    modEvents.reserve (64);
    midiOut.ensureSize (2048);
    vav.invalidate();
    seqEvents.reserve (64);
    events.reserve (256);
}

//==============================================================================
void SyraProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n <= 0) return;
    // licensen: tyst tills maskinen är upplåst med en nyckel
    if (! licens::upplast().load (std::memory_order_relaxed)) { buffer.clear(); midi.clear(); return; }
    if ((int) bufL.size() < n) { bufL.resize ((size_t) n); bufR.resize ((size_t) n); }

    double bpm = 125.0, ppq = 0.0;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    hostPlaying.store (playing);

    engine.setTempo (bpm);
    if (const auto u = pendingUnit.exchange (0); u != 0)
    {
        engine.setUnit (u);
        for (int m = 0; m < 2; ++m) modEng[(size_t) m].setUnit (u * 2654435761u + (juce::uint32) m * 977u + 1u);
    }
    const int os = juce::roundToInt (v (ParamIDs::kvalitet)) == 1 ? 8 : 4;
    engine.setOversampling (os);
    const SyraParams mainP = readParams();

    std::array<Pattern, 3> base;
    {   // mönstren kopieras utan att ljudtråden kan låsas fast
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked())
        {
            audioPattern = pattern;
            base[1] = modPat[1]; base[2] = modPat[2];
        }
        else { base[1] = baseSeen[1]; base[2] = baseSeen[2]; }
    }
    // SYRA 3: VARIANT A-H. Byte sker här (ljudtråden), den nya varianten blir den som redigeras.
    {
        const int want = juce::jlimit (0, 7, juce::roundToInt (v (ParamIDs::variant)));
        if (want != curVar)
        {
            const juce::SpinLock::ScopedTryLockType lock (patternLock);
            if (lock.isLocked())
            {
                vars[(size_t) curVar] = pattern;
                pattern = vars[(size_t) want];
                curVar = want;
                audioPattern = pattern;
                ++patternVersion;
            }
        }
    }
    audioPattern.length = juce::jlimit (1, 16, juce::roundToInt (v (ParamIDs::seqlangd)));
    base[0] = audioPattern;

    // ---- VÄVEN
    VavParams vp;
    vp.flata = v (ParamIDs::flata);
    vp.smitta = v (ParamIDs::smitta);
    vp.upplosning = v (ParamIDs::upplos);
    vp.cycleBars = kCycleBars[juce::jlimit (0, 3, juce::roundToInt (v (ParamIDs::upplostakt)))];
    vp.mutation = v (ParamIDs::mutation);
    vp.minne = v (ParamIDs::minne);
    vp.on = { true, v (ParamIDs::modPa[1]) > 0.5f, v (ParamIDs::modPa[2]) > 0.5f };
    vp.seed = unitSeed;
    const bool weave = vp.on[1] || vp.on[2] || vp.mutation > 0.001f || vp.upplosning > 0.001f;
    bool baseChanged = false;
    for (int m = 0; m < 3; ++m)
        if (! samePattern (base[(size_t) m], baseSeen[(size_t) m]))
        {
            baseSeen[(size_t) m] = base[(size_t) m];
            vav.setBase (m, base[(size_t) m]);
            baseChanged = true;
        }
    if (baseChanged || weave != weaveWasActive) vav.invalidate();
    weaveWasActive = weave;
    // takten vid blockets slut: en ny takts första steg spelar redan med den nya takten
    const double ppqEnd = ppq + (double) n / sr * bpm / 60.0;
    if (weave) vav.update (juce::jmax (0.0, ppqEnd) / 4.0, vp, bankStyle (currentBank.load()));

    Pattern mainPat = audioPattern;
    if (weave)
    {
        mainPat = vav.liveOf (0);
        mainPat.length = audioPattern.length;
    }
    // SMITTA: förra aktiva modulens volym öppnar filtret (LAKE -> SÅR, SÅR -> BETSEL, BETSEL -> LAKE)
    auto prevActive = [&] (int m) { for (int k = 1; k < 3; ++k) { const int q = (m + 3 - k) % 3; if (vp.on[(size_t) q]) return q; } return -1; };
    // SYRA 3: MODULATION och SVEP (räknas per block från låtens position)
    const ModParams modP = modParams();
    const double modPpq = playing ? ppq : freePpq;
    freePpq = modPpq + (double) n / sr * bpm / 60.0;
    mod.update (modP, modPpq, (double) n / sr, unitSeed);
    for (int i = 0; i < 3; ++i) modValue[(size_t) i].store (mod.valueOf (i));
    svepValue.store (mod.svepValue());
    {
        SyraParams p0 = mainP;
        mod.apply (p0, modP);
        if (weave)
        {
            const int pm = prevActive (0);
            if (pm >= 0) p0.cutoff = juce::jlimit (0.f, 1.f, p0.cutoff + vp.smitta * 0.45f * modEnv[(size_t) pm]);
            p0.volume *= vav.volumeOf (0);
        }
        engine.setParams (p0);
    }

    const bool seqOn = v (ParamIDs::seqpa) > 0.5f;
    events.clear();
    // MIDI UT: sekvenserarens toner (SÅR på kanal 1, BETSEL 2, LAKE 3)
    const bool midiOutOn = v (ParamIDs::midiut) > 0.5f;
    midiOut.clear();
    if (midiOutWasOn && ! midiOutOn)
        for (int ch = 1; ch <= 3; ++ch) midiOut.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
    midiOutWasOn = midiOutOn;

    if (seqOn != prevSeqOn)
    {
        events.push_back ({ 0, 2, 0, 0 });
        clock.reset();
        for (auto& c : modClk) c.reset();
        for (auto& e : modEng) e.allNotesOff();
        prevSeqOn = seqOn;
    }

    // MIDI: med sekvenseraren på transponerar tangenterna mönstret, annars spelar de rösten direkt.
    // Med ARP på spelar tangenterna arpeggiot (rytmen från mönstret). C0-G0 väljer variant A-H.
    const bool arpOn = juce::roundToInt (v (ParamIDs::arp)) > 0;
    if (! arpOn) heldKeys.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int off = juce::jlimit (0, n - 1, meta.samplePosition);
        if (m.isNoteOn())
        {
            const int nn = m.getNoteNumber();
            if (seqOn && nn >= 12 && nn <= 19)
            {   // C0-G0 väljer variant A-H
                if (auto* varP = apvts.getParameter (ParamIDs::variant))
                    varP->setValueNotifyingHost (varP->convertTo0to1 ((float) (nn - 12)));
            }
            else if (seqOn && arpOn)
            {
                if (std::find (heldKeys.begin(), heldKeys.end(), nn) == heldKeys.end() && heldKeys.size() < 16) heldKeys.push_back (nn);
            }
            else if (seqOn) rootKey.store (juce::jlimit (20, 84, nn));
            else events.push_back ({ off, 1, nn, m.getVelocity() });
        }
        else if (m.isNoteOff())
        {
            const int nn = m.getNoteNumber();
            heldKeys.erase (std::remove (heldKeys.begin(), heldKeys.end(), nn), heldKeys.end());
            if (! seqOn) events.push_back ({ off, 0, nn, 0 });
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            events.push_back ({ off, 2, 0, 0 });
    }

    const int root = rootKey.load() + juce::roundToInt (v (ParamIDs::transp));
    if (seqOn)
    {
        seqEvents.clear();
        SeqOptions so = seqOptions();
        so.held = &heldKeys;
        const int nChain = juce::jlimit (1, 8, juce::roundToInt (v (ParamIDs::kedja)));
        if (nChain > 1)
        {   // KEDJA: varianterna spelas efter varandra, från den valda
            {
                const juce::SpinLock::ScopedTryLockType lock (patternLock);
                if (lock.isLocked()) chainPats = vars;
            }
            chainPats[(size_t) curVar] = mainPat;
            so.chain = chainPats.data(); so.chainStart = curVar; so.chainCount = nChain;
        }
        clock.process (n, sr, bpm, ppq, playing, mainPat, root, v (ParamIDs::swing), v (ParamIDs::gate), seqEvents, so);
        for (const auto& e : seqEvents) events.push_back ({ e.offset, e.on ? 1 : 0, e.note, e.vel, e.cut });
        currentStep.store (clock.currentStep());
        if (midiOutOn)
            for (const auto& e : seqEvents)
                midiOut.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) juce::jlimit (1, 127, e.vel))
                                       : juce::MidiMessage::noteOff (1, e.note), juce::jlimit (0, n - 1, e.offset));
    }
    else currentStep.store (-1);

    std::stable_sort (events.begin(), events.end(), [] (const Ev& a, const Ev& b) { return a.offset < b.offset; });

    auto render = [] (SyraEngine& eng, float* L, float* R, int count, const std::vector<Ev>& evs)
    {
        int done = 0;
        for (const auto& e : evs)
        {
            if (e.offset > done)
            {
                eng.process (L + done, R + done, e.offset - done);
                done = e.offset;
            }
            if (e.kind == 1) { eng.setStepCutoff (e.cut); eng.noteOn (e.note, e.vel); }
            else if (e.kind == 0) eng.noteOff (e.note);
            else eng.allNotesOff();
        }
        if (count > done) eng.process (L + done, R + done, count - done);
    };
    render (engine, bufL.data(), bufR.data(), n, events);

    auto peakOf = [n] (const float* L, const float* R)
    {
        float pk = 0.f;
        for (int i = 0; i < n; ++i) pk = juce::jmax (pk, std::abs (L[i]), std::abs (R[i]));
        return pk;
    };
    const float envDecay = std::exp (-(float) n / (0.12f * (float) sr));
    modEnv[0] = juce::jmax (juce::jmin (1.f, peakOf (bufL.data(), bufR.data()) * 2.2f), modEnv[0] * envDecay);
    modLevel[0].store (weave ? vav.volumeOf (0) : 1.f);
    modStep[0].store (currentStep.load());

    // ---- BETSEL och LAKE
    if ((int) mL.size() < n) { mL.resize ((size_t) n); mR.resize ((size_t) n); }
    for (int m = 1; m < 3; ++m)
    {
        auto& eng = modEng[(size_t) m - 1];
        auto& clk = modClk[(size_t) m - 1];
        const bool on = vp.on[(size_t) m] && seqOn;
        int& tail = modTail[(size_t) m - 1];
        bool& wasOn = modWasOn[(size_t) m - 1];
        if (! on)
        {
            modStep[(size_t) m].store (-1);
            modLevel[(size_t) m].store (0.f);
            if (wasOn) { eng.allNotesOff(); clk.reset(); tail = (int) (sr * 3.0); wasOn = false; }
            if (tail <= 0) { modEnv[(size_t) m] = 0.f; continue; }
            tail -= n;
        }
        else wasOn = true;

        SyraParams pm = mainP;
        pm.filterType = (FilterType) juce::jlimit (0, (int) FilterType::Count - 1, juce::roundToInt (v (ParamIDs::modFilter[m])));
        float cut = pm.cutoff + 0.35f * v (ParamIDs::modLjus[m]);
        const int pv = prevActive (m);
        if (pv >= 0) cut += vp.smitta * 0.45f * modEnv[(size_t) pv];
        pm.cutoff = juce::jlimit (0.f, 1.f, cut);
        pm.volume *= v (ParamIDs::modNiva[m]) * (on ? vav.volumeOf (m) : 1.f);
        eng.setTempo (bpm);
        eng.setOversampling (os);
        eng.setParams (pm);

        events.clear();
        if (on)
        {
            modEvents.clear();
            const int okt = juce::roundToInt (v (ParamIDs::modOkt[m])) - 1;
            Pattern lp = vav.liveOf (m);
            lp.length = 16;
            SeqOptions mo = seqOptions(); mo.seed += (juce::uint32) m * 7919u;
            clk.process (n, sr, bpm, ppq, playing, lp, root + 12 * okt, v (ParamIDs::swing), v (ParamIDs::gate), modEvents, mo);
            for (const auto& e : modEvents) events.push_back ({ e.offset, e.on ? 1 : 0, e.note, e.vel, e.cut });
            if (midiOutOn)
                for (const auto& e : modEvents)
                    midiOut.addEvent (e.on ? juce::MidiMessage::noteOn (1 + m, e.note, (juce::uint8) juce::jlimit (1, 127, e.vel))
                                           : juce::MidiMessage::noteOff (1 + m, e.note), juce::jlimit (0, n - 1, e.offset));
            modStep[(size_t) m].store (clk.currentStep());
            modLevel[(size_t) m].store (vav.volumeOf (m));
        }
        render (eng, mL.data(), mR.data(), n, events);
        modEnv[(size_t) m] = juce::jmax (juce::jmin (1.f, peakOf (mL.data(), mR.data()) * 2.2f), modEnv[(size_t) m] * envDecay);

        // panorering (balans för en stereokälla)
        const float pan = v (ParamIDs::modPan[m]);
        const float gl = pan > 0.f ? 1.f - pan : 1.f, gr = pan < 0.f ? 1.f + pan : 1.f;
        for (int i = 0; i < n; ++i)
        {
            bufL[(size_t) i] += mL[(size_t) i] * gl;
            bufR[(size_t) i] += mR[(size_t) i] * gr;
        }
    }
    if (weave)
    {   // det som spelas just nu, åt panelen
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked()) for (int m = 0; m < 3; ++m) livePat[(size_t) m] = vav.liveOf (m);
    }
    else
    {
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked()) { livePat[0] = audioPattern; livePat[1] = base[1]; livePat[2] = base[2]; }
    }
    // tre röster kan bli varma: en mjuk gräns på summan
    if (vp.on[1] || vp.on[2])
        for (int i = 0; i < n; ++i)
        {
            bufL[(size_t) i] = std::tanh (bufL[(size_t) i] * 0.9f) / 0.9f;
            bufR[(size_t) i] = std::tanh (bufR[(size_t) i] * 0.9f) / 0.9f;
        }

    // SYRA 3: PUMP, sidechain i takt på hela maskinen
    if (modP.pump > 0.f)
    {
        const double dq = bpm / 60.0 / sr;
        for (int i = 0; i < n; ++i)
        {
            const float g = SyraMod::pumpGain (modP, modPpq + dq * i);
            bufL[(size_t) i] *= g; bufR[(size_t) i] *= g;
        }
    }

    midi.swapWith (midiOut);   // ut: bara SYRAs egna toner (tomt när MIDI UT är av)
    const int outs = buffer.getNumChannels();
    if (outs >= 2)
    {
        buffer.copyFrom (0, 0, bufL.data(), n);
        buffer.copyFrom (1, 0, bufR.data(), n);
        for (int ch = 2; ch < outs; ++ch) buffer.clear (ch, 0, n);
    }
    else if (outs == 1)
    {
        buffer.copyFrom (0, 0, bufL.data(), n, 0.5f);
        buffer.addFrom  (0, 0, bufR.data(), n, 0.5f);
    }

    // oscilloskopet
    int w = scopeWrite.load (std::memory_order_relaxed);
    float pk = 0.f;
    for (int i = 0; i < n; ++i)
    {
        const float s = 0.5f * (bufL[(size_t) i] + bufR[(size_t) i]);
        scope[(size_t) w] = s;
        w = (w + 1) & (kScopeSize - 1);
        pk = juce::jmax (pk, std::abs (s));
    }
    scopeWrite.store (w, std::memory_order_release);
    outLevel.store (juce::jmax (pk, outLevel.load() * 0.9f));
    // (midi innehåller nu MIDI UT, eller är tom)
}

//==============================================================================
void SyraProcessor::readSeqMod (SyraSound& s) const
{
    s.seq = seqOptions();
    s.mod = modParams();
}

void SyraProcessor::writeSeqMod (const SyraSound& s)
{
    setParam (ParamIDs::seqtakt, (float) s.seq.rate);      setParam (ParamIDs::seqriktn, (float) s.seq.direction);
    setParam (ParamIDs::acclangd, (float) s.seq.accLen);   setParam (ParamIDs::slidelangd, (float) s.seq.slideLen);
    setParam (ParamIDs::chans, s.seq.chance);
    setParam (ParamIDs::arp, (float) s.seq.arp);           setParam (ParamIDs::arpokt, (float) s.seq.arpOct);
    for (int m = 0; m < 3; ++m)
    {
        const auto& sl = s.mod.slot[(size_t) m];
        setParam (ParamIDs::lfoForm[m], (float) sl.shape); setParam (ParamIDs::lfoTakt[m], (float) sl.rate);
        setParam (ParamIDs::lfoHz[m], sl.hz);              setParam (ParamIDs::lfoMal[m], (float) sl.dest);
        setParam (ParamIDs::lfoMangd[m], sl.amount);
    }
    setParam (ParamIDs::svep, s.mod.svep);                 setParam (ParamIDs::sveplangd, (float) s.mod.svepLen);
    setParam (ParamIDs::svepform, (float) s.mod.svepForm);
    setParam (ParamIDs::pump, s.mod.pump);                 setParam (ParamIDs::pumprel, s.mod.pumpRel);
    setParam (ParamIDs::pumptakt, (float) s.mod.pumpTakt);
}

void SyraProcessor::readFx (SyraParams& p) const
{
    p.distType = juce::jlimit (0, (int) DistType::Count - 1, juce::roundToInt (v (ParamIDs::disttyp)));
    p.komp = v (ParamIDs::komp);            p.kompPos = juce::roundToInt (v (ParamIDs::komppos));
    for (int i = 0; i < 5; ++i) p.fxOrder[(size_t) i] = juce::roundToInt (v (ParamIDs::fxPlats[i]));
    p.chorusRate = v (ParamIDs::chorhast);  p.chorusDepth = v (ParamIDs::chordjup); p.chorusMix = v (ParamIDs::chormix);
    p.flangRate = v (ParamIDs::flanhast);   p.flangDepth = v (ParamIDs::flandjup);  p.flangFb = v (ParamIDs::flanfb);
    p.flangMix = v (ParamIDs::flanmix);
    p.fasRate = v (ParamIDs::fashast);      p.fasDepth = v (ParamIDs::fasdjup);     p.fasFb = v (ParamIDs::fasfb);
    p.fasMix = v (ParamIDs::fasmix);
    p.eqLow = v (ParamIDs::eqlag);          p.eqMid = v (ParamIDs::eqmitt);         p.eqHigh = v (ParamIDs::eqhog);
    p.limit = v (ParamIDs::limit);
}

void SyraProcessor::writeFx (const SyraParams& p)
{
    setParam (ParamIDs::disttyp, (float) p.distType);
    setParam (ParamIDs::komp, p.komp);              setParam (ParamIDs::komppos, (float) p.kompPos);
    for (int i = 0; i < 5; ++i) setParam (ParamIDs::fxPlats[i], (float) p.fxOrder[(size_t) i]);
    setParam (ParamIDs::chorhast, p.chorusRate);    setParam (ParamIDs::chordjup, p.chorusDepth);
    setParam (ParamIDs::chormix, p.chorusMix);
    setParam (ParamIDs::flanhast, p.flangRate);     setParam (ParamIDs::flandjup, p.flangDepth);
    setParam (ParamIDs::flanfb, p.flangFb);         setParam (ParamIDs::flanmix, p.flangMix);
    setParam (ParamIDs::fashast, p.fasRate);        setParam (ParamIDs::fasdjup, p.fasDepth);
    setParam (ParamIDs::fasfb, p.fasFb);            setParam (ParamIDs::fasmix, p.fasMix);
    setParam (ParamIDs::eqlag, p.eqLow);            setParam (ParamIDs::eqmitt, p.eqMid);
    setParam (ParamIDs::eqhog, p.eqHigh);           setParam (ParamIDs::limit, p.limit);
}

syra::ModParams SyraProcessor::modParams() const
{
    ModParams mp;
    for (int m = 0; m < 3; ++m)
    {
        auto& sl = mp.slot[(size_t) m];
        sl.shape = juce::roundToInt (v (ParamIDs::lfoForm[m]));
        sl.rate = juce::roundToInt (v (ParamIDs::lfoTakt[m]));
        sl.hz = v (ParamIDs::lfoHz[m]);
        sl.dest = juce::roundToInt (v (ParamIDs::lfoMal[m]));
        sl.amount = v (ParamIDs::lfoMangd[m]);
    }
    mp.svep = v (ParamIDs::svep);
    mp.svepLen = juce::roundToInt (v (ParamIDs::sveplangd));
    mp.svepForm = juce::roundToInt (v (ParamIDs::svepform));
    mp.pump = v (ParamIDs::pump);
    mp.pumpRel = v (ParamIDs::pumprel);
    mp.pumpTakt = juce::roundToInt (v (ParamIDs::pumptakt));
    return mp;
}

syra::SeqOptions SyraProcessor::seqOptions() const
{
    SeqOptions o;
    o.rate = juce::jlimit (0, 4, juce::roundToInt (v (ParamIDs::seqtakt)));
    o.direction = juce::jlimit (0, 4, juce::roundToInt (v (ParamIDs::seqriktn)));
    o.accLen = juce::roundToInt (v (ParamIDs::acclangd));
    o.slideLen = juce::roundToInt (v (ParamIDs::slidelangd));
    o.chance = v (ParamIDs::chans);
    o.arp = juce::roundToInt (v (ParamIDs::arp));
    o.arpOct = juce::roundToInt (v (ParamIDs::arpokt));
    o.seed = unitSeed;
    return o;
}

syra::Pattern SyraProcessor::getPattern() const
{
    const juce::SpinLock::ScopedLockType lock (patternLock);
    return pattern;
}

void SyraProcessor::setPattern (const syra::Pattern& p)
{
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        pattern = p;
    }
    if (p.length != juce::roundToInt (v (ParamIDs::seqlangd)))
        setParam (ParamIDs::seqlangd, (float) p.length);
    ++patternVersion;
}

void SyraProcessor::setParam (const char* id, float plainValue)
{
    if (auto* prm = apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
        prm->endChangeGesture();
    }
}

void SyraProcessor::loadSound (const SyraSound& s)
{
    const auto& p = s.p;
    setParam (ParamIDs::vag, p.waveform);           setParam (ParamIDs::stam, p.tune);
    setParam (ParamIDs::sub, p.subLevel);           setParam (ParamIDs::subokt, (float) (p.subOctave >= 2 ? 1 : 0));
    setParam (ParamIDs::dubbel, p.doubleVoice ? 1.f : 0.f);
    setParam (ParamIDs::detune, p.detune);          setParam (ParamIDs::bredd, p.width);
    setParam (ParamIDs::filtertyp, (float) (int) p.filterType);
    setParam (ParamIDs::cutoff, p.cutoff);          setParam (ParamIDs::reso, p.resonance);
    setParam (ParamIDs::envmod, p.envMod);          setParam (ParamIDs::decay, p.decay);
    setParam (ParamIDs::driv, p.filterDrive);
    setParam (ParamIDs::accent, p.accent);          setParam (ParamIDs::wow, p.wow);
    setParam (ParamIDs::slide, p.slideTime);
    setParam (ParamIDs::dist, p.distMix);           setParam (ParamIDs::distgrad, p.distAmount);
    setParam (ParamIDs::distton, p.distTone);
    setParam (ParamIDs::delay, p.delayMix);
    int dt = 2;
    for (int i = 0; i < 6; ++i) if (std::abs (kDelayBeats[i] - p.delayBeats) < 0.01f) dt = i;
    setParam (ParamIDs::delaytid, (float) dt);
    setParam (ParamIDs::delayfb, juce::jlimit (0.f, 1.f, p.delayFeedback / 0.9f));
    setParam (ParamIDs::delayton, p.delayTone);
    setParam (ParamIDs::rum, p.roomMix);            setParam (ParamIDs::rumstorlek, p.roomSize);
    setParam (ParamIDs::syrahalt, p.syrahaltPH);
    setParam (ParamIDs::squelch, s.squelch);        setParam (ParamIDs::dubb, s.dubb);
    setParam (ParamIDs::brann, s.brann);
    setParam (ParamIDs::seqpa, s.seqOn ? 1.f : 0.f);
    setParam (ParamIDs::swing, s.swing);            setParam (ParamIDs::gate, s.gate);
    setParam (ParamIDs::transp, (float) s.transpose);
    setParam (ParamIDs::dffm, p.dfFilterFM);        setParam (ParamIDs::dfsvep, p.dfSweep);
    setParam (ParamIDs::dfmuff, p.dfMuffler);       setParam (ParamIDs::dfvca, p.dfAmpDecay);
    setParam (ParamIDs::grund, p.grund);            setParam (ParamIDs::grundton, p.grundTon);
    setParam (ParamIDs::grundlang, p.grundLen);     setParam (ParamIDs::grundknapp, p.grundKnapp);
    setParam (ParamIDs::grunddriv, p.grundDrive);   setParam (ParamIDs::grundokt, (float) p.grundOct);
    setParam (ParamIDs::motor, (float) p.motor);
    setParam (ParamIDs::kvcf, p.kal.vcf);           setParam (ParamIDs::kres, p.kal.res);
    setParam (ParamIDs::kacc, p.kal.acc);           setParam (ParamIDs::kenv, p.kal.env);
    setParam (ParamIDs::kdecay, p.kal.decay);       setParam (ParamIDs::kslide, p.kal.slide);
    setParam (ParamIDs::kpw, p.kal.pw);             setParam (ParamIDs::ksaw, p.kal.saw);
    setParam (ParamIDs::kbleed, p.kal.bleed);
    setParam (ParamIDs::vibhast, p.vibRate);        setParam (ParamIDs::vibdjup, p.vibDepth);
    setParam (ParamIDs::trasig, p.trasig);
    writeFx (p);
    writeSeqMod (s);
    setPattern (s.pat);
    regenModules ((juce::uint32) juce::String (s.pat.toString()).hashCode());
}

SyraSound SyraProcessor::currentSound() const
{
    SyraSound s;
    auto& p = s.p;
    p.waveform = v (ParamIDs::vag);         p.tune = v (ParamIDs::stam);
    p.subLevel = v (ParamIDs::sub);         p.subOctave = juce::roundToInt (v (ParamIDs::subokt)) + 1;
    p.doubleVoice = v (ParamIDs::dubbel) > 0.5f;
    p.detune = v (ParamIDs::detune);        p.width = v (ParamIDs::bredd);
    p.filterType = (FilterType) juce::roundToInt (v (ParamIDs::filtertyp));
    p.cutoff = v (ParamIDs::cutoff);        p.resonance = v (ParamIDs::reso);
    p.envMod = v (ParamIDs::envmod);        p.decay = v (ParamIDs::decay);
    p.filterDrive = v (ParamIDs::driv);
    p.accent = v (ParamIDs::accent);        p.wow = v (ParamIDs::wow);
    p.slideTime = v (ParamIDs::slide);
    p.distMix = v (ParamIDs::dist);         p.distAmount = v (ParamIDs::distgrad);
    p.distTone = v (ParamIDs::distton);
    p.delayMix = v (ParamIDs::delay);
    p.delayBeats = kDelayBeats[juce::jlimit (0, 5, juce::roundToInt (v (ParamIDs::delaytid)))];
    p.delayFeedback = v (ParamIDs::delayfb) * 0.9f;
    p.delayTone = v (ParamIDs::delayton);
    p.roomMix = v (ParamIDs::rum);          p.roomSize = v (ParamIDs::rumstorlek);
    p.syrahaltPH = v (ParamIDs::syrahalt);
    s.squelch = v (ParamIDs::squelch);      s.dubb = v (ParamIDs::dubb);   s.brann = v (ParamIDs::brann);
    s.seqOn = v (ParamIDs::seqpa) > 0.5f;
    s.swing = v (ParamIDs::swing);          s.gate = v (ParamIDs::gate);
    s.transpose = juce::roundToInt (v (ParamIDs::transp));
    p.dfFilterFM = v (ParamIDs::dffm);      p.dfSweep = v (ParamIDs::dfsvep);
    p.dfMuffler = v (ParamIDs::dfmuff);     p.dfAmpDecay = v (ParamIDs::dfvca);
    p.grund = v (ParamIDs::grund);          p.grundTon = v (ParamIDs::grundton);
    p.grundLen = v (ParamIDs::grundlang);   p.grundKnapp = v (ParamIDs::grundknapp);
    p.grundDrive = v (ParamIDs::grunddriv); p.grundOct = juce::roundToInt (v (ParamIDs::grundokt));
    p.motor = juce::jlimit (0, 2, juce::roundToInt (v (ParamIDs::motor)));
    p.kal.vcf = v (ParamIDs::kvcf);         p.kal.res = v (ParamIDs::kres);
    p.kal.acc = v (ParamIDs::kacc);         p.kal.env = v (ParamIDs::kenv);
    p.kal.decay = v (ParamIDs::kdecay);     p.kal.slide = v (ParamIDs::kslide);
    p.kal.pw = v (ParamIDs::kpw);           p.kal.saw = v (ParamIDs::ksaw);
    p.kal.bleed = v (ParamIDs::kbleed);
    p.vibRate = v (ParamIDs::vibhast);      p.vibDepth = v (ParamIDs::vibdjup);
    p.trasig = v (ParamIDs::trasig);
    readFx (p);
    readSeqMod (s);
    s.pat = getPattern();
    return s;
}

//==============================================================================
int SyraProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String SyraProcessor::getProgramName (int index)
{
    const auto& ps = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) ps.size())
        ? juce::String::fromUTF8 (bankNames()[(size_t) ps[(size_t) index].bank].c_str()) + " / " + juce::String::fromUTF8 (ps[(size_t) index].name.c_str())
        : juce::String();
}

void SyraProcessor::setCurrentProgram (int index)
{
    const auto& ps = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) ps.size())) return;
    currentProgram = index;
    const auto& pr = ps[(size_t) index];
    currentBank.store (pr.bank);
    currentName = juce::String::fromUTF8 (pr.name.c_str());
    loadSound (pr.sound);
}

//==============================================================================
juce::ValueTree SyraProcessor::stateWithPattern()
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("bank", currentBank.load(), nullptr);
    state.setProperty ("namn", currentName, nullptr);
    state.setProperty ("monster", juce::String (getPattern().toString()), nullptr);
    state.setProperty ("rot", rootKey.load(), nullptr);
    state.setProperty ("monster2", juce::String (getModPattern (1).toString()), nullptr);
    state.setProperty ("monster3", juce::String (getModPattern (2).toString()), nullptr);
    {   // SYRA 3: varianterna A-H
        const juce::SpinLock::ScopedLockType lock (patternLock);
        for (int i = 0; i < 8; ++i)
            state.setProperty ("var" + juce::String (i), juce::String ((i == curVar ? pattern : vars[(size_t) i]).toString()), nullptr);
        state.setProperty ("curvar", curVar, nullptr);
    }
    return state;
}

void SyraProcessor::restoreFrom (const juce::ValueTree& tree)
{
    // projektets egen maskin (ANALOG) följer med, om den finns sparad
    if (tree.hasProperty ("enhet"))
        if (const auto u = (juce::uint32) (int) tree.getProperty ("enhet"); u != 0) { unitSeed = u; pendingUnit.store (u); }
    currentProgram = (int) tree.getProperty ("program", 0);
    currentBank.store ((int) tree.getProperty ("bank", 0));
    currentName = tree.getProperty ("namn", currentName).toString();
    rootKey.store (juce::jlimit (12, 84, (int) tree.getProperty ("rot", 36)));
    syra::Pattern p;
    if (p.fromString (tree.getProperty ("monster", "").toString().toStdString()))
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        pattern = p;
    }
    bool hadMods = false;
    for (int m = 1; m < 3; ++m)
    {
        Pattern mp;
        if (mp.fromString (tree.getProperty (m == 1 ? "monster2" : "monster3", "").toString().toStdString()))
        {
            const juce::SpinLock::ScopedLockType lock (patternLock);
            modPat[(size_t) m] = mp;
            hadMods = true;
        }
    }
    if (! hadMods) regenModules ((juce::uint32) tree.getProperty ("monster", "").toString().hashCode());
    {   // SYRA 3: varianterna A-H (saknas de: alla blir kopior av mönstret)
        const juce::SpinLock::ScopedLockType lock (patternLock);
        for (int i = 0; i < 8; ++i)
        {
            Pattern vpat;
            vars[(size_t) i] = vpat.fromString (tree.getProperty ("var" + juce::String (i), "").toString().toStdString()) ? vpat : pattern;
        }
        // samma variant som parametern säger, så ljudtråden inte byter direkt efter laddning
        curVar = juce::jlimit (0, 7, (int) tree.getProperty ("curvar", 0));
        curVar = juce::jlimit (0, 7, juce::roundToInt ((float) tree.getChildWithProperty ("id", ParamIDs::variant).getProperty ("value", (float) curVar)));
        pattern = vars[(size_t) curVar];
    }
    apvts.replaceState (tree);
    apvts.state.setProperty ("enhet", (int) unitSeed, nullptr);   // presets har ingen egen maskin: behåll denna
    ++patternVersion;
}

void SyraProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = stateWithPattern().createXml())
        copyXmlToBinary (*xml, destData);
}

void SyraProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            restoreFrom (juce::ValueTree::fromXml (*xml));
}

// Delat format för alla MASKINHALLEN-maskiner: <PHUNKSHUNZ_PRESET maskin="SYRA" namn="..."> + maskinens tillstånd
juce::File SyraProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Phunkshunz").getChildFile ("SYRA Presets");
}

bool SyraProcessor::saveUserPreset (const juce::File& f)
{
    juce::XmlElement root ("PHUNKSHUNZ_PRESET");
    root.setAttribute ("maskin", "SYRA");
    root.setAttribute ("version", 1);
    root.setAttribute ("namn", f.getFileNameWithoutExtension());
    if (auto xml = stateWithPattern().createXml())
        root.addChildElement (xml.release());
    f.getParentDirectory().createDirectory();
    if (! root.writeTo (f)) return false;
    currentName = f.getFileNameWithoutExtension();
    return true;
}

bool SyraProcessor::loadUserPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("PHUNKSHUNZ_PRESET") || xml->getStringAttribute ("maskin") != "SYRA")
        return false;
    if (auto* st = xml->getChildByName (apvts.state.getType()))
    {
        restoreFrom (juce::ValueTree::fromXml (*st));
        currentName = f.getFileNameWithoutExtension();
        return true;
    }
    return false;
}

// DRA UT MIDI: mönstret blir en MIDI-fil med fyra varv. Accent = hård anslag, slide = tonen ligger kvar över nästa.
juce::File SyraProcessor::exportPatternMidi()
{
    const auto pat = getPattern();
    const int root = rootKey.load() + juce::roundToInt (v (ParamIDs::transp));
    const float gate = v (ParamIDs::gate);
    const int ppqTicks = 960, step = ppqTicks / 4;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / 125.0)), 0);
    const int len = juce::jlimit (1, 16, pat.length);
    for (int rep = 0; rep < 4; ++rep)
        for (int i = 0; i < len; ++i)
        {
            const auto& st = pat.s[(size_t) i];
            if (! st.on) continue;
            const int note = juce::jlimit (0, 127, root + st.note + 12 * st.oct);
            const double t0 = (rep * len + i) * step;
            // slide: tonen ligger kvar en bit in i nästa steg, så 303-logiken i värden glider
            const double t1 = t0 + (st.slide ? step * 1.1 : step * gate);
            seq.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) (st.acc ? 120 : 90)), t0);
            seq.addEvent (juce::MidiMessage::noteOff (1, note), t1);
        }
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote (ppqTicks); mf.addTrack (seq);
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory)
                 .getChildFile ("SYRA-" + currentName.replaceCharacters (" /\\:", "-----") + ".mid");
    f.deleteFile();
    juce::FileOutputStream os (f);
    if (os.openedOk()) mf.writeTo (os);
    return f;
}

juce::AudioProcessorEditor* SyraProcessor::createEditor() { return new SyraEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SyraProcessor(); }

//==============================================================================
#if SYRA_HAS_CLAP
// SYRA 3: rattsidor i CLAP. Åtta rattar per sida, i den ordning man vill ha dem under fingrarna.
namespace
{
    struct RemotePage { const char* name; const char* ids[8]; };
    const RemotePage kRemotePages[] = {
        { "LJUD",      { ParamIDs::cutoff, ParamIDs::reso, ParamIDs::envmod, ParamIDs::decay, ParamIDs::accent, ParamIDs::wow, ParamIDs::driv, ParamIDs::syrahalt } },
        { "RÖRELSE",  { ParamIDs::svep, ParamIDs::pump, ParamIDs::lfoMangd[0], ParamIDs::lfoMangd[1], ParamIDs::lfoMangd[2], ParamIDs::vibdjup, ParamIDs::trasig, ParamIDs::slide } },
        { "EFFEKTER",  { ParamIDs::dist, ParamIDs::distgrad, ParamIDs::komp, ParamIDs::delay, ParamIDs::rum, ParamIDs::fasmix, ParamIDs::chormix, ParamIDs::niva } },
        { "MAKRON",    { ParamIDs::squelch, ParamIDs::dubb, ParamIDs::brann, ParamIDs::sub, ParamIDs::detune, ParamIDs::analog, ParamIDs::alder, ParamIDs::chans } },
    };
}

uint32_t SyraProcessor::remoteControlsPageCount() noexcept
{
    return (uint32_t) std::size (kRemotePages);
}

bool SyraProcessor::remoteControlsPageFill (uint32_t pageIndex, juce::String& sectionName, uint32_t& pageID, juce::String& pageName,
                                            std::array<juce::AudioProcessorParameter*, CLAP_REMOTE_CONTROLS_COUNT>& params) noexcept
{
    if (pageIndex >= remoteControlsPageCount()) return false;
    const auto& pg = kRemotePages[pageIndex];
    sectionName = "SYRA";
    pageID = pageIndex + 1;
    pageName = juce::String::fromUTF8 (pg.name);
    for (size_t i = 0; i < params.size(); ++i)
        params[i] = i < 8 ? apvts.getParameter (pg.ids[i]) : nullptr;
    return true;
}
#endif
