#include "Styret.h"
// SYRA 2: test av pluginet (lokalt): MIDI UT skickar sekvenserarens toner, av = tom MIDI ut, nivåer och nya ljud.
#include "PluginProcessor.h"
#include <cstdio>
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FEL ", what); if (! ok) ++fails; }

// en värd som spelar i 125 BPM
struct Head : juce::AudioPlayHead
{
    double ppq = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm (125.0); i.setPpqPosition (ppq); i.setIsPlaying (true); return i;
    }
};
static Head head;

static int run (SyraProcessor& p, float sec, int& notesOut, float& peak)
{
    p.setPlayHead (&head);
    const int bs = 512, total = (int) (sec * 48000);
    juce::AudioBuffer<float> buf (2, bs);
    notesOut = 0; peak = 0;
    for (int pos = 0; pos < total; pos += bs)
    {
        juce::MidiBuffer midi;
        p.processBlock (buf, midi);
        head.ppq += bs / 48000.0 * 125.0 / 60.0;
        for (const auto m : midi) if (m.getMessage().isNoteOn()) ++notesOut;
        peak = std::max (peak, buf.getMagnitude (0, 0, bs));
    }
    return notesOut;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    {
        SyraProcessor p; p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
        int n; float pk;
        run (p, 2.f, n, pk);
        std::printf ("MIDI AV  %d toner ut, topp %.2f\n", n, pk);
        check (n == 0 && pk > 0.01f && pk <= 1.f, "MIDI UT av: ingen MIDI ut, men ljud");
        if (auto* prm = p.apvts.getParameter (ParamIDs::midiut)) prm->setValueNotifyingHost (1.f);
        run (p, 2.f, n, pk);
        std::printf ("MIDI PÅ  %d toner ut (param %.2f)\n", n, p.apvts.getRawParameterValue (ParamIDs::midiut)->load());
        check (n > 4, "MIDI UT på: sekvenserarens toner går ut");
        const auto f = p.exportPatternMidi();
        juce::MidiFile mf; juce::FileInputStream in (f);
        const bool read = in.openedOk() && mf.readFrom (in);
        int ons = 0; if (read) for (auto* e : *mf.getTrack (0)) ons += e->message.isNoteOn();
        std::printf ("DRA UT   %s, %d toner\n", f.getFileName().toRawUTF8(), ons);
        check (read && ons > 8, "DRA UT MIDI: filen går att läsa och har toner");
    }
    {
        int count = 0, bad = 0;
        SyraProcessor p; p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            if (! p.getProgramName (i).startsWith ("DJ") && ! p.getProgramName (i).startsWith ("GRUND") && ! p.getProgramName (i).startsWith ("SKRIK")) continue;
            p.setCurrentProgram (i);
            int n; float pk; run (p, 1.f, n, pk);
            ++count; if (! (pk > 0.01f && pk <= 1.f)) ++bad;
        }
        std::printf ("NYA LJUD %d testade, %d dåliga\n", count, bad);
        check (count == 30 && bad == 0, "de 30 nya ljuden låter utan toppar");
    }
    // STYRET: låtsad Launch Control. Ratt 1 (CC 21) = CUTOFF med upplockning, pad 1 = MUTERA, pad 5 = BETSEL
    {
        SyraProcessor p;
        auto& st = styret::Styret::instans();
        st.taStyret (&p);
        auto* cut = p.apvts.getRawParameterValue (ParamIDs::cutoff);
        const float fore = cut->load();
        st.testaMidi (juce::MidiMessage::controllerEvent (9, 21, 127));   // långt ifrån: står still
        const float stilla = cut->load();
        st.testaMidi (juce::MidiMessage::controllerEvent (9, 21, 0));     // passerar: tar över
        st.testaMidi (juce::MidiMessage::controllerEvent (9, 21, 64));
        const auto patFore = p.getPattern();
        st.testaMidi (juce::MidiMessage::noteOn (9, 9, (juce::uint8) 127));
        const auto patEfter = p.getPattern();
        bool andrat = false;
        for (size_t i = 0; i < patFore.s.size(); ++i) if (patFore.s[i].note != patEfter.s[i].note || patFore.s[i].acc != patEfter.s[i].acc
                                                         || patFore.s[i].slide != patEfter.s[i].slide || patFore.s[i].on != patEfter.s[i].on || patFore.s[i].oct != patEfter.s[i].oct) andrat = true;
        const float betselFore = p.apvts.getRawParameterValue (ParamIDs::modPa[1])->load();
        st.testaMidi (juce::MidiMessage::noteOn (9, 25, (juce::uint8) 127));
        const float betselEfter = p.apvts.getRawParameterValue (ParamIDs::modPa[1])->load();
        std::printf ("STYRET cutoff %.2f -> %.2f -> %.2f, mönster ändrat %d, BETSEL %.0f -> %.0f\n", fore, stilla, cut->load(), andrat, betselFore, betselEfter);
        check (std::abs (stilla - fore) < 0.001f, "STYRET: ratten hoppar inte innan den plockat upp");
        check (std::abs (cut->load() - 64.0f / 127.0f) < 0.01f, "STYRET: ratten styr CUTOFF");
        check (andrat, "STYRET: pad 1 muterar mönstret");
        check (betselEfter != betselFore, "STYRET: pad 5 slår på/av BETSEL");
    }
    std::printf ("\n%s\n", fails ? "FEL" : "ALL OK");
    return fails;
}
