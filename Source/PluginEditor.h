#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Sprak.h"
#include "Licens.h"

//==============================================================================
// MASKINHALLEN-grafit. Accentfärgen följer SYRAHALT som ett pH-papper.
namespace SyraColours
{
    // Specialutgåva: bryter MASKINHALLEN-grafiten med en giftgrön, nästan svart botten
    const juce::Colour bg     { 0xff090c07 };
    const juce::Colour panel  { 0xff11150e };
    const juce::Colour card   { 0xff141a10 };
    const juce::Colour well   { 0xff060805 };
    const juce::Colour edge   { 0xff222b1c };
    const juce::Colour edgeHi { 0xff34422b };
    const juce::Colour acid   { 0xffc6f23a };   // grundaccent: syragrön
    const juce::Colour white  { 0xfff1f6e6 };
    const juce::Colour text   { 0xffd2dcc3 };
    const juce::Colour grey   { 0xff8e9a82 };
    const juce::Colour dim    { 0xff5c6653 };

    juce::Colour forPH (float ph);   // pH 0 rött ... 7 grönt ... 14 lila
}

juce::Font syraFont (float size, bool bold = true, float kerning = 0.f);
juce::Font syraMono (float size);

class SyraLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SyraLookAndFeel();
    juce::Colour accent = SyraColours::acid;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return syraFont (13.f, true, 0.04f); }
    juce::Font getPopupMenuFont() override               { return syraFont (14.f, false); }
    void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>&, const juce::Rectangle<float>& body) override;
    juce::Font getSliderPopupFont (juce::Slider&) override { return syraMono (13.f); }
};

//==============================================================================
class PanelButton : public juce::Button
{
public:
    enum Style { Solid, Outline, Small };
    PanelButton (const juce::String& name, Style s) : juce::Button (name), style (s) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
    juce::Colour* accent = nullptr;
private:
    Style style;
};

class DiceButton : public juce::Button
{
public:
    DiceButton() : juce::Button ("dice") { setTooltip (sprak::trU ("Släng tärningen för bara den här sektionen")); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    juce::Colour* accent = nullptr;
};

// Av/på-bricka (DUBBEL, SEKV PÅ)
// DRA UT MIDI: dra knappen till ett spår i värden, så följer mönstret med som en MIDI-fil
class MidiDragButton : public PanelButton
{
public:
    MidiDragButton() : PanelButton (juce::String::fromUTF8 ("DRA UT MIDI"), PanelButton::Small) {}
    std::function<juce::File()> makeFile;
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
        dragging = true;
        const auto f = makeFile();
        if (f.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
        else dragging = false;
    }
    void mouseUp (const juce::MouseEvent& e) override { PanelButton::mouseUp (e); if (! e.mouseWasDraggedSinceMouseDown()) dragging = false; }
private:
    bool dragging = false;
};

class Chip : public juce::ToggleButton
{
public:
    explicit Chip (const juce::String& t) : juce::ToggleButton (t) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
    juce::Colour* accent = nullptr;
};

//==============================================================================
// De sju filtren som en rad brickor, kopplade till parametern "filtertyp"
class FilterSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    FilterSelector (juce::RangedAudioParameter& p, juce::Colour* acc);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
private:
    int indexAt (juce::Point<int>) const;
    juce::ParameterAttachment attachment;
    int selected = 0, hover = -1;
    juce::Colour* accent;
};

//==============================================================================
// Oscilloskop: vågformen efter filter och effekter, triggad på nollgenomgång
class ScopeView : public juce::Component
{
public:
    explicit ScopeView (SyraProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    juce::Colour accent = SyraColours::acid;
    juce::String filterName, phText;
private:
    SyraProcessor& proc;
    std::vector<float> snap;
};

// pH-remsa 0..14 med markör
class PhStrip : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    float ph = 7.f;
};

//==============================================================================
// 16-stegs 303-sekvenserare
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (SyraProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void refresh() { pat = proc.getPattern(); repaint(); }
    int playing = -1;
    juce::Colour accent = SyraColours::acid;

private:
    enum Row { NoteRow = 0, OctRow, OnRow, AccRow, SlideRow, LockRow, NumRows };
    juce::Rectangle<float> cell (int step, int row) const;
    float rowTop (int row) const;
    float rowH (int row) const;
    bool hit (juce::Point<int>, int& step, int& row) const;
    void commit() { proc.setPattern (pat); }

    SyraProcessor& proc;
    syra::Pattern pat;
    int dragStep = -1, dragStartNote = 0, dragStartY = 0;
    int paintRow = -1; bool paintValue = false;
};

//==============================================================================
// SYRA 3: ett spår per steg för SANNOLIKHET, RATCHET, DRA eller CUTOFF-LÅS. Dra upp/ner i staplarna.
class StepLane : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepLane (SyraProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { edit (e); }
    void mouseDrag (const juce::MouseEvent& e) override { edit (e); }
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void refresh() { pat = proc.getPattern(); repaint(); }
    int lane = 0;   // 0 SANNOLIKHET, 1 RATCHET, 2 DRA, 3 CUTOFF-LÅS
    int playing = -1;
    juce::Colour accent = SyraColours::acid;

private:
    void edit (const juce::MouseEvent&);
    float valueOf (const syra::Step&) const;
    SyraProcessor& proc;
    syra::Pattern pat;
};

//==============================================================================
// VÄVEN: de tre slingorna som spelas just nu, en rad per modul. Ljusstyrkan är modulens volym.
class WeaveView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit WeaveView (SyraProcessor& p) : proc (p) { startTimerHz (24); }
    void paint (juce::Graphics&) override;
    juce::Colour accent { SyraColours::acid };
private:
    void timerCallback() override { repaint(); }
    SyraProcessor& proc;
};

//==============================================================================
struct Knob
{
    juce::Slider slider;
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Själva panelen. Byggs om när språket byts.
class SyraPanel : public juce::Component, private juce::Timer
{
public:
    explicit SyraPanel (SyraProcessor&);
    ~SyraPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    Knob& addKnob (const char* paramId, const char* text);
    void placeKnob (Knob& k, juce::Rectangle<int> area);
    void card (juce::Graphics&, juce::Rectangle<int> r, const char* title, const char* sub = "");

    float plain (const char* id) const;
    void setPlain (const char* id, float value);
    void rnd (const char* id, float lo, float hi);

    void rollSection (int section);
    void kast();
    void knuff();
    void buildPresetMenu();
    void loadPresetId (int id);
    void stepPreset (int dir);
    void savePreset();
    void loadPresetFile();
    void updateAccent();

    SyraProcessor& proc;
    SyraLookAndFeel lnf;
    juce::Colour accent = SyraColours::acid;

    std::vector<std::unique_ptr<Knob>> knobs;
    Knob *kSyrahalt{}, *kSquelch{}, *kDubb{}, *kBrann{}, *kAnalog{}, *kAlder{};
    Knob *kVag{}, *kStam{}, *kSub{}, *kDetune{}, *kBredd{};
    Knob *kCutoff{}, *kReso{}, *kEnv{}, *kDecay{}, *kDriv{};
    Knob *kAccent{}, *kWow{}, *kSlide{};
    Knob *kDist{}, *kDistGrad{}, *kDistTon{}, *kDelay{}, *kDelayFb{}, *kDelayTon{}, *kRum{}, *kRumStorlek{}, *kNiva{};
    Knob *kLangd{}, *kSwing{}, *kGate{}, *kTransp{};
    // VÄVEN
    Knob *kFlata{}, *kSmitta{}, *kUpplos{}, *kMutation{}, *kMinne{};
    std::array<Knob*, 3> kModNiva {}, kModLjus {}, kModPan {};
    std::array<std::unique_ptr<Chip>, 3> modChip;
    std::array<juce::ComboBox, 3> modFilterBox, modOktBox;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 3> modChipAtt;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 3> modFilterAtt, modOktAtt;
    juce::ComboBox upplosTaktBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> upplosTaktAtt;
    PanelButton tarnaButton { "NYA SLINGOR", PanelButton::Small };
    std::unique_ptr<WeaveView> weaveView;
    // nedersta kortet har två flikar: SEKVENSERARE och VÄVEN (håller fönstret kompakt)
    PanelButton fliksSeq { "SEKVENS", PanelButton::Small }, flikVav { juce::String::fromUTF8 ("VÄVEN"), PanelButton::Small };
    PanelButton flikDjavul { juce::String::fromUTF8 ("DJÄVUL"), PanelButton::Small };
    bool visaVav = false;
    int flik = 0;   // 0 SEKVENS, 1 VÄVEN, 2 DJÄVUL, 3 SEKV+, 4 MOTOR, 5 MOD, 6 FX
    void visaFlik (int tab);
    // SYRA 2: DJÄVUL, GRUND och MIDI
    Knob *kDfFm{}, *kDfSvep{}, *kDfMuff{}, *kDfVca{};
    Knob *kGrund{}, *kGrundTon{}, *kGrundLang{}, *kGrundKnapp{}, *kGrundDriv{};
    juce::ComboBox grundOktBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> grundOktAtt;
    Chip midiChip { "MIDI UT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiAtt;
    MidiDragButton draMidi;
    DiceButton diceDjavul;
    // SYRA 3: fyra nya flikar
    PanelButton flikSeq2 { "SEKV+", PanelButton::Small }, flikMotor { "MOTOR", PanelButton::Small },
                flikMod { "MOD", PanelButton::Small }, flikFx { "FX", PanelButton::Small };
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAtts;
    juce::ComboBox& choiceBox (juce::ComboBox& b, const char* paramId, const char* tip);
    // SEKV+
    juce::ComboBox stegBox, riktnBox, arpBox, variantBox, laneBox;
    Knob *kArpOkt{}, *kKedja{}, *kAccLen{}, *kSlideLen{}, *kChans{};
    PanelButton flyttaUpp { "UPP", PanelButton::Small }, flyttaNer { "NER", PanelButton::Small }, speglaButton { "SPEGLA", PanelButton::Small };
    std::unique_ptr<StepLane> lane;
    // MOTOR
    juce::ComboBox motorBox;
    Knob *kVibHast{}, *kVibDjup{}, *kTrasig{};
    std::array<Knob*, 9> kKal {};
    // MOD
    std::array<juce::ComboBox, 3> lfoFormBox, lfoTaktBox, lfoMalBox;
    std::array<Knob*, 3> kLfoMangd {}, kLfoHz {};
    juce::ComboBox svepLangdBox, svepFormBox, pumpTaktBox;
    Knob *kSvep{}, *kPump{}, *kPumpRel{};
    // FX
    juce::ComboBox distTypBox, kompPosBox;
    std::array<juce::ComboBox, 5> fxBox;
    Knob *kKomp{}, *kLimit{};
    std::array<Knob*, 3> kChor {}, kEq {};
    std::array<Knob*, 4> kFlan {}, kFas {};
    std::vector<juce::Component*> tabComps (int tab);

    ScopeView scopeView;
    PhStrip phStrip;
    std::unique_ptr<FilterSelector> filterSel;
    StepGrid grid;

    Chip dubbelChip { "DUBBEL" }, seqChip { "SEKV" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dubbelAtt, seqAtt;
    juce::ComboBox subOktBox, delayTidBox, presetBox, stilBox, kvalBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> kvalAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> subOktAtt, delayTidAtt;

    PanelButton kastButton  { "KAST", PanelButton::Solid };
    PanelButton knuffButton { "KNUFF", PanelButton::Outline };
    PanelButton prevButton  { "<", PanelButton::Small }, nextButton { ">", PanelButton::Small };
    PanelButton sparaButton { "SPARA", PanelButton::Small }, laddaButton { "LADDA", PanelButton::Small };
    PanelButton muteraButton { "MUTERA", PanelButton::Small }, rensaButton { "RENSA", PanelButton::Small };
    PanelButton vansterButton { "<<", PanelButton::Small }, hogerButton { ">>", PanelButton::Small };
    DiceButton diceOsc, diceFilter, diceAccent, diceFx, diceMakro, diceSeq;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    juce::TooltipWindow tooltipWindow { this, 600 };
    juce::Random rng;
    int lastPatternVersion = -1;
    float lastPh = -1.f;
    int lastFilter = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SyraPanel)
};

//==============================================================================
// Ramen runt panelen: SV | EN-knappen bygger om panelen på valt språk.
class SyraEditor : public juce::AudioProcessorEditor
{
public:
    explicit SyraEditor (SyraProcessor&);
    ~SyraEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (SyraColours::bg); }

private:
    void byggPanel();

    SyraProcessor& proc;
    std::unique_ptr<SyraPanel> panel;
    sprak::Knapp sprakKnapp;
    licens::Ruta licensRuta;   // ber om nyckeln tills maskinen är upplåst

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SyraEditor)
};
