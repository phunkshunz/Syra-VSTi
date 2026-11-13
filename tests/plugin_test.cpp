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
    std::printf ("\n%s\n", fails ? "FEL" : "ALL OK");
    return fails;
}
