#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace syra;

static const float kDelayBeats[] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };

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
    choice (ParamIDs::filtertyp, "Filter", { "DIOD", "ETSA", u8 ("FRÄTA"), "KORROSION", u8 ("RÖTA"), "LUT", "OXID" }, 0);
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
    choice (ParamIDs::kvalitet, "Kvalitet", { "NORMAL", u8 ("HÖG") }, 0);

    // SEKVENSERARE
    boolean (ParamIDs::seqpa, u8 ("Sekvenserare på"), true);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::seqlangd, 1 }, u8 ("Längd"), 1, 16, 16));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::swing, 1 }, "Swing", NormalisableRange<float> (0.f, 0.6f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (50.f + x * 25.f)) + " %"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::gate, 1 }, "Gate", NormalisableRange<float> (0.1f, 0.95f), 0.55f, pct));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::transp, 1 }, "Transponera", -12, 12, 0));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::niva, 1 }, u8 ("Nivå"),
        NormalisableRange<float> (-24.f, 6.f, 0.1f), 0.f, AudioParameterFloatAttributes().withLabel ("dB")));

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
    currentName = juce::String::fromUTF8 (factoryPresets()[0].name.c_str());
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
    applyMacros (p, v (ParamIDs::squelch), v (ParamIDs::dubb), v (ParamIDs::brann));
    return p;
}

void SyraProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    engine.prepare (sampleRate);
    engine.setUnit (unitSeed);
    engine.setOversampling (juce::roundToInt (v (ParamIDs::kvalitet)) == 1 ? 8 : 4);
    engine.setParams (readParams());
    clock.reset();
    bufL.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.f);
    bufR.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.f);
    seqEvents.reserve (64);
    events.reserve (256);
}

//==============================================================================
void SyraProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n <= 0) return;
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
    if (const auto u = pendingUnit.exchange (0); u != 0) engine.setUnit (u);
    engine.setOversampling (juce::roundToInt (v (ParamIDs::kvalitet)) == 1 ? 8 : 4);
    engine.setParams (readParams());

    {   // mönstret kopieras utan att ljudtråden kan låsas fast
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked()) audioPattern = pattern;
    }
    audioPattern.length = juce::jlimit (1, 16, juce::roundToInt (v (ParamIDs::seqlangd)));

    const bool seqOn = v (ParamIDs::seqpa) > 0.5f;
    events.clear();

    if (seqOn != prevSeqOn)
    {
        events.push_back ({ 0, 2, 0, 0 });
        clock.reset();
        prevSeqOn = seqOn;
    }

    // MIDI: med sekvenseraren på transponerar tangenterna mönstret, annars spelar de rösten direkt
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int off = juce::jlimit (0, n - 1, meta.samplePosition);
        if (m.isNoteOn())
        {
            if (seqOn) rootKey.store (juce::jlimit (12, 84, m.getNoteNumber()));
            else events.push_back ({ off, 1, m.getNoteNumber(), m.getVelocity() });
        }
        else if (m.isNoteOff())
        {
            if (! seqOn) events.push_back ({ off, 0, m.getNoteNumber(), 0 });
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            events.push_back ({ off, 2, 0, 0 });
    }

    if (seqOn)
    {
        seqEvents.clear();
        const int root = rootKey.load() + juce::roundToInt (v (ParamIDs::transp));
        clock.process (n, sr, bpm, ppq, playing, audioPattern, root, v (ParamIDs::swing), v (ParamIDs::gate), seqEvents);
        for (const auto& e : seqEvents) events.push_back ({ e.offset, e.on ? 1 : 0, e.note, e.vel });
        currentStep.store (clock.currentStep());
    }
    else currentStep.store (-1);

    std::stable_sort (events.begin(), events.end(), [] (const Ev& a, const Ev& b) { return a.offset < b.offset; });

    int done = 0;
    for (const auto& e : events)
    {
        if (e.offset > done)
        {
            engine.process (bufL.data() + done, bufR.data() + done, e.offset - done);
            done = e.offset;
        }
        if (e.kind == 1) engine.noteOn (e.note, e.vel);
        else if (e.kind == 0) engine.noteOff (e.note);
        else engine.allNotesOff();
    }
    if (n > done) engine.process (bufL.data() + done, bufR.data() + done, n - done);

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

    midi.clear();
}

//==============================================================================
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
    setPattern (s.pat);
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

juce::AudioProcessorEditor* SyraProcessor::createEditor() { return new SyraEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SyraProcessor(); }
