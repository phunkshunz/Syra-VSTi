#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/SyraPresets.h"
#include "dsp/SyraMod.h"
#include "dsp/SyraVav.h"
#include <array>
#include <atomic>

namespace ParamIDs
{
    // Oscillator / sub / dubbla röster
    inline constexpr const char* vag       = "vag";
    inline constexpr const char* stam      = "stam";
    inline constexpr const char* sub       = "sub";
    inline constexpr const char* subokt    = "subokt";
    inline constexpr const char* dubbel    = "dubbel";
    inline constexpr const char* detune    = "detune";
    inline constexpr const char* bredd     = "bredd";
    // Filter
    inline constexpr const char* filtertyp = "filtertyp";
    inline constexpr const char* cutoff    = "cutoff";
    inline constexpr const char* reso      = "reso";
    inline constexpr const char* envmod    = "envmod";
    inline constexpr const char* decay     = "decay";
    inline constexpr const char* driv      = "driv";
    // Accent / slide
    inline constexpr const char* accent    = "accent";
    inline constexpr const char* wow       = "wow";
    inline constexpr const char* slide     = "slide";
    // Effekter
    inline constexpr const char* dist      = "dist";
    inline constexpr const char* distgrad  = "distgrad";
    inline constexpr const char* distton   = "distton";
    inline constexpr const char* delay     = "delay";
    inline constexpr const char* delaytid  = "delaytid";
    inline constexpr const char* delayfb   = "delayfb";
    inline constexpr const char* delayton  = "delayton";
    inline constexpr const char* rum       = "rum";
    inline constexpr const char* rumstorlek= "rumstorlek";
    // Makron
    inline constexpr const char* syrahalt  = "syrahalt";
    inline constexpr const char* squelch   = "squelch";
    inline constexpr const char* dubb      = "dubb";
    inline constexpr const char* brann     = "brann";
    // Ljudmodell
    inline constexpr const char* analog    = "analog";
    inline constexpr const char* kvalitet  = "kvalitet";
    inline constexpr const char* alder     = "alder";
    // SYRA 3: motor, kalibrering, vibrato, trasig
    inline constexpr const char* motor     = "motor";
    inline constexpr const char* kvcf      = "kvcf";
    inline constexpr const char* kres      = "kres";
    inline constexpr const char* kacc      = "kacc";
    inline constexpr const char* kenv      = "kenv";
    inline constexpr const char* kdecay    = "kdecay";
    inline constexpr const char* kslide    = "kslide";
    inline constexpr const char* kpw       = "kpw";
    inline constexpr const char* ksaw      = "ksaw";
    inline constexpr const char* kbleed    = "kbleed";
    inline constexpr const char* vibhast   = "vibhast";
    inline constexpr const char* vibdjup   = "vibdjup";
    inline constexpr const char* trasig    = "trasig";
    // SYRA 3: sekvenseraren
    inline constexpr const char* seqtakt   = "seqtakt";
    inline constexpr const char* seqriktn  = "seqriktn";
    inline constexpr const char* acclangd  = "acclangd";
    inline constexpr const char* slidelangd= "slidelangd";
    inline constexpr const char* chans     = "chans";
    inline constexpr const char* arp       = "arp";
    inline constexpr const char* arpokt    = "arpokt";
    inline constexpr const char* variant   = "variant";
    inline constexpr const char* kedja     = "kedja";
    // SYRA 3: modulation (tre modulatorer), SVEP och PUMP
    inline constexpr const char* lfoForm[3]  = { "m1form", "m2form", "m3form" };
    inline constexpr const char* lfoTakt[3]  = { "m1takt", "m2takt", "m3takt" };
    inline constexpr const char* lfoHz[3]    = { "m1hz", "m2hz", "m3hz" };
    inline constexpr const char* lfoMal[3]   = { "m1mal", "m2mal", "m3mal" };
    inline constexpr const char* lfoMangd[3] = { "m1mangd", "m2mangd", "m3mangd" };
    inline constexpr const char* svep      = "svep";
    inline constexpr const char* sveplangd = "sveplangd";
    inline constexpr const char* svepform  = "svepform";
    inline constexpr const char* pump      = "pump";
    inline constexpr const char* pumprel   = "pumprel";
    inline constexpr const char* pumptakt  = "pumptakt";
    // SYRA 3: effekter
    inline constexpr const char* disttyp   = "disttyp";
    inline constexpr const char* komp      = "komp";
    inline constexpr const char* komppos   = "komppos";
    inline constexpr const char* fxPlats[5] = { "fx1", "fx2", "fx3", "fx4", "fx5" };
    inline constexpr const char* chorhast  = "chorhast";
    inline constexpr const char* chordjup  = "chordjup";
    inline constexpr const char* chormix   = "chormix";
    inline constexpr const char* flanhast  = "flanhast";
    inline constexpr const char* flandjup  = "flandjup";
    inline constexpr const char* flanfb    = "flanfb";
    inline constexpr const char* flanmix   = "flanmix";
    inline constexpr const char* fashast   = "fashast";
    inline constexpr const char* fasdjup   = "fasdjup";
    inline constexpr const char* fasfb     = "fasfb";
    inline constexpr const char* fasmix    = "fasmix";
    inline constexpr const char* eqlag     = "eqlag";
    inline constexpr const char* eqmitt    = "eqmitt";
    inline constexpr const char* eqhog     = "eqhog";
    inline constexpr const char* limit     = "limit";
    // Sekvenserare
    inline constexpr const char* seqpa     = "seqpa";
    inline constexpr const char* seqlangd  = "seqlangd";
    inline constexpr const char* swing     = "swing";
    inline constexpr const char* gate      = "gate";
    inline constexpr const char* transp    = "transp";
    // Ut
    inline constexpr const char* niva      = "niva";
    // SYRA 2: VÄVEN (tre moduler: SÅR = huvudrösten, BETSEL och LAKE)
    inline constexpr const char* flata     = "flata";
    inline constexpr const char* smitta    = "smitta";
    inline constexpr const char* upplos    = "upplos";
    inline constexpr const char* upplostakt= "upplostakt";
    inline constexpr const char* mutation  = "mutation";
    inline constexpr const char* minne     = "minne";
    // SYRA 2: DJÄVUL, GRUND och MIDI UT
    inline constexpr const char* dffm      = "dffm";
    inline constexpr const char* dfsvep    = "dfsvep";
    inline constexpr const char* dfmuff    = "dfmuff";
    inline constexpr const char* dfvca     = "dfvca";
    inline constexpr const char* grund     = "grund";
    inline constexpr const char* grundton  = "grundton";
    inline constexpr const char* grundlang = "grundlang";
    inline constexpr const char* grundknapp= "grundknapp";
    inline constexpr const char* grunddriv = "grunddriv";
    inline constexpr const char* grundokt  = "grundokt";
    inline constexpr const char* midiut    = "midiut";
    // per modul (index 1 = BETSEL, 2 = LAKE)
    inline constexpr const char* modPa[3]     = { nullptr, "betselpa",     "lakepa" };
    inline constexpr const char* modNiva[3]   = { nullptr, "betselniva",   "lakeniva" };
    inline constexpr const char* modOkt[3]    = { nullptr, "betselokt",    "lakeokt" };
    inline constexpr const char* modFilter[3] = { nullptr, "betselfilter", "lakefilter" };
    inline constexpr const char* modLjus[3]   = { nullptr, "betselljus",   "lakeljus" };
    inline constexpr const char* modPan[3]    = { nullptr, "betselpan",    "lakepan" };
}

#if SYRA_HAS_CLAP
 #include "clap-juce-extensions/clap-juce-extensions.h"
#endif

class SyraProcessor : public juce::AudioProcessor
#if SYRA_HAS_CLAP
                    , public clap_juce_extensions::clap_juce_audio_processor_capabilities
#endif
{
public:
    SyraProcessor();

#if SYRA_HAS_CLAP
    // SYRA 3: färdiga rattsidor i CLAP (Bitwig, Launch Control m.fl.)
    bool supportsRemoteControls() const noexcept override { return true; }
    uint32_t remoteControlsPageCount() noexcept override;
    bool remoteControlsPageFill (uint32_t pageIndex, juce::String& sectionName, uint32_t& pageID, juce::String& pageName,
                                 std::array<juce::AudioProcessorParameter*, CLAP_REMOTE_CONTROLS_COUNT>& params) noexcept override;
#endif
    ~SyraProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SYRA"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // --- mönstret (GUI <-> ljudtråd) ---
    syra::Pattern getPattern() const;
    syra::SeqOptions seqOptions() const;
    syra::ModParams modParams() const;
    void readFx (syra::SyraParams& p) const;      // SYRA 3: effekter parametrar -> ljud
    void writeFx (const syra::SyraParams& p);     // och tillbaka (när ett ljud laddas)
    void readSeqMod (syra::SyraSound& s) const;   // SYRA 3: sekvenserare + modulation i ljudet
    void writeSeqMod (const syra::SyraSound& s);
    void setPattern (const syra::Pattern& p);
    std::atomic<int> patternVersion { 0 };

    // --- ljud ---
    void loadSound (const syra::SyraSound& s);   // sätter parametrar + mönster
    syra::SyraSound currentSound() const;

    // --- användarpresets (delat MASKINHALLEN-format) ---
    static juce::File userPresetFolder();
    bool saveUserPreset (const juce::File& f);
    bool loadUserPreset (const juce::File& f);
    juce::String currentName;

    // --- för panelen ---
    static constexpr int kScopeSize = 4096;
    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<int> currentStep { -1 };
    std::atomic<int> rootKey { 36 };
    std::atomic<int> currentBank { 0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<float> outLevel { 0.f };

    // --- SYRA 2: modulernas slingor (1 = BETSEL, 2 = LAKE; 0 är huvudmönstret) ---
    syra::Pattern getModPattern (int m) const;
    void setModPattern (int m, const syra::Pattern& p);
    void regenModules (juce::uint32 seed);          // nya slingor åt BETSEL och LAKE ur huvudmönstret
    std::array<std::atomic<int>, 3> modStep {};     // spelande steg per modul (för panelen)
    std::array<std::atomic<float>, 3> modLevel {};  // modulernas volym just nu (UPPLÖSNING)
    syra::Pattern liveModPattern (int m) const;     // slingan som faktiskt spelas just nu (efter fläta/mutation)

    int currentProgram = 0;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    syra::SyraParams readParams() const;
    float v (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void setParam (const char* id, float plainValue);

    juce::ValueTree stateWithPattern();
    void restoreFrom (const juce::ValueTree& tree);

    syra::SyraEngine engine;
    juce::uint32 unitSeed = 303;
    std::atomic<juce::uint32> pendingUnit { 0 };
    syra::SeqClock clock;
    syra::Pattern pattern, audioPattern;
    mutable juce::SpinLock patternLock;
    std::vector<syra::SeqEvent> seqEvents;
    struct Ev { int offset; int kind; int note; int vel; float cut = -1.f; }; // kind: 1 on, 0 off, 2 alla av
    // SYRA 3: varianter A-H (den som redigeras ligger i 'pattern'), ARP-tangenter
    std::array<syra::Pattern, 8> vars;
    int curVar = 0;
    std::array<syra::Pattern, 8> chainPats;
    std::vector<int> heldKeys;
    syra::SyraMod mod;
    double freePpq = 0.0;
public:
    std::array<std::atomic<float>, 3> modValue {};   // åt panelen
    std::atomic<float> svepValue { 0.f };
private:
    std::vector<Ev> events;
    std::vector<float> bufL, bufR;
    double sr = 44100.0;
    bool prevSeqOn = true;

    // VÄVEN
    std::array<syra::SyraEngine, 2> modEng;     // BETSEL, LAKE
    std::array<syra::SeqClock, 2> modClk;
    std::array<syra::Pattern, 3> modPat;        // [1], [2] används (GUI-sidan)
    std::array<syra::Pattern, 3> baseSeen;      // det väven senast fick som original
    std::array<syra::Pattern, 3> livePat;       // kopia åt panelen
    syra::Vav vav;
    std::array<float, 3> modEnv {};
    std::array<int, 2> modTail {};
    std::array<bool, 2> modWasOn {};
    std::vector<float> mL, mR;
    std::vector<syra::SeqEvent> modEvents;
    juce::MidiBuffer midiOut;   // MIDI UT
    bool midiOutWasOn = false;
public:
    // DRA UT MIDI: mönstret som en MIDI-fil (fyra varv), för att dra in i värden
    juce::File exportPatternMidi();
private:
    bool weaveWasActive = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SyraProcessor)
};
