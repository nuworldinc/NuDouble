//==============================================================================
/** Renders the REAL NuDouble editor (from the built plugin code) to PNGs
    for the face pass:
      (a) live.png       — face defaults (Two Doubles), fed ~6 s of
                           vocal-like signal through the real processBlock
                           first so the VOICE TRACE history is full and
                           the meters/peak readout are live.
      (b) bypassed.png   — bypass engaged: face dark grey, glow and meter
                           lights out, traces collapsed, only BYPASS lit.
      (c) one-double.png — ONE DOUBLE mode: only one copy trace draws.
    Usage: NuDoubleShot <outDir> */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cmath>
#include <cstdio>

static void pumpLoop (int ms)
{
    if (auto* mm = juce::MessageManager::getInstance())
    {
        struct Stopper : juce::Timer
        {
            void timerCallback() override
            {
                stopTimer();
                if (auto* m = juce::MessageManager::getInstance()) m->stopDispatchLoop();
            }
        };
        Stopper stopper;
        stopper.startTimer (ms);
        mm->runDispatchLoop();
    }
}

static bool snap (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), false, 1.0f);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    if (! stream.openedOk()) return false;
    juce::PNGImageFormat png;
    return png.writeImageToStream (img, stream);
}

// Syllabic vocal-like feed (same generator family as NuLevel's shot
// harness): bursts of pitched tone at varying levels with gaps and
// consonant noise, so the trace history reads as a real vocal.
static void feedVocal (NuDoubleProcessor& p, double seconds)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    double phase = 0.0;
    const int total = (int) (seconds * 48000.0);

    unsigned int lcg = 123456789u;
    auto nextRand = [&lcg]() {
        lcg = lcg * 1664525u + 1013904223u;
        return (double) (lcg >> 8) / 16777216.0;
    };

    double syllableUntil = 0.0, targetAmp = 0.0, amp = 0.0;
    double pitch = 220.0, noiseBurstUntil = -1.0;
    for (int pos = 0; pos < total; pos += 512)
    {
        int n = juce::jmin (512, total - pos);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i)
        {
            double t = (pos + i) / 48000.0;
            if (t >= syllableUntil)
            {
                syllableUntil = t + 0.07 + nextRand() * 0.15;
                double r = nextRand();
                targetAmp = r < 0.22 ? 0.015 : 0.10 + nextRand() * 0.42;
                pitch = 170.0 + nextRand() * 130.0;
                if (nextRand() < 0.30) noiseBurstUntil = t + 0.02;
            }
            const double coeff = targetAmp > amp ? 0.35 : 0.045;
            amp += coeff * (targetAmp - amp);
            phase += 2.0 * juce::MathConstants<double>::pi * pitch / 48000.0;
            double s = std::sin (phase) * amp
                     + 0.35 * std::sin (phase * 2.0) * amp
                     + 0.15 * std::sin (phase * 3.0) * amp;
            if (t < noiseBurstUntil)
                s += (nextRand() * 2.0 - 1.0) * 0.30;
            s *= 0.85 + 0.15 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.3 * t);
            float sf = (float) juce::jlimit (-0.95, 0.95, s);
            buf.setSample (0, i, sf);
            buf.setSample (1, i, sf * 0.92f);
        }
        p.processBlock (buf, midi);
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: NuDoubleShot <outDir>\n"); return 2; }
    juce::File dir (juce::String (argv[1]).unquoted());
    dir.createDirectory();

    NuDoubleProcessor procLive, procBypass, procOne;
    for (auto* p : { &procLive, &procBypass, &procOne })
    {
        p->setPlayConfigDetails (2, 2, 48000.0, 512);
        p->prepareToPlay (48000.0, 512);
    }
    procOne.modeParam->store (0.0f); // ONE DOUBLE
    feedVocal (procLive, 6.0);
    feedVocal (procBypass, 6.0);
    feedVocal (procOne, 6.0);
    procBypass.bypassParam->store (1.0f);
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        buf.clear();
        procBypass.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> edLive (procLive.createEditor());
    std::unique_ptr<juce::AudioProcessorEditor> edBypass (procBypass.createEditor());
    std::unique_ptr<juce::AudioProcessorEditor> edOne (procOne.createEditor());
    if (edLive == nullptr || edBypass == nullptr || edOne == nullptr)
    {
        std::printf ("editor creation FAILED\n");
        return 1;
    }
    edLive->setSize (1024, 640);
    edBypass->setSize (1024, 640);
    edOne->setSize (1024, 640);

    pumpLoop (900);

    bool okA = snap (*edLive, dir.getChildFile ("live.png"));
    bool okB = snap (*edBypass, dir.getChildFile ("bypassed.png"));
    bool okC = snap (*edOne, dir.getChildFile ("one-double.png"));
    std::printf ("shot live.png       %s  (trace hops %d, peak %.1f dB)\n",
                 okA ? "OK" : "FAILED", procLive.getTraceCount(), procLive.getOutPeakHoldDb());
    std::printf ("shot bypassed.png   %s  (bypassed %d)\n",
                 okB ? "OK" : "FAILED", procBypass.isBypassed() ? 1 : 0);
    std::printf ("shot one-double.png %s  (two doubles %d)\n",
                 okC ? "OK" : "FAILED", procOne.isTwoDoubles() ? 1 : 0);
    return (okA && okB && okC) ? 0 : 1;
}
