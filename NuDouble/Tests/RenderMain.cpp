//==============================================================================
/** Offline renderer: A/B pair of an input WAV through NuDouble at the
    FACE DEFAULTS (Amount 65, Detune +8, Timing 18, Width Wide,
    Two Doubles, Output 0). The processed file is LEVEL-MATCHED to the
    raw file's RMS and the applied delta is printed.
    Usage: NuDoubleRender <in.wav> <outDir>
    Writes <outDir>/test-vocal--raw.wav and
           <outDir>/test-vocal--default-level-matched.wav */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include <cstdio>
#include <cmath>

static juce::AudioBuffer<float> renderThrough (NuDoubleProcessor& proc, const juce::AudioBuffer<float>& in)
{
    juce::AudioBuffer<float> work (2, in.getNumSamples());
    work.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
    if (in.getNumChannels() > 1) work.copyFrom (1, 0, in, 1, 0, in.getNumSamples());
    else work.copyFrom (1, 0, in, 0, 0, in.getNumSamples());

    juce::MidiBuffer midi;
    int total = work.getNumSamples();
    for (int pos = 0; pos < total; pos += 512)
    {
        int n = juce::jmin (512, total - pos);
        juce::AudioBuffer<float> sub (work.getArrayOfWritePointers(), 2, pos, n);
        proc.processBlock (sub, midi);
    }
    return work;
}

static double rmsDb (const juce::AudioBuffer<float>& b)
{
    double acc = 0.0; int cnt = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto* d = b.getReadPointer (ch);
        for (int i = 0; i < b.getNumSamples(); ++i) { acc += (double) d[i] * d[i]; ++cnt; }
    }
    return cnt ? juce::Decibels::gainToDecibels (std::sqrt (acc / cnt), -120.0) : -120.0;
}

static bool writeWav (const juce::AudioBuffer<float>& buf, double sr, const juce::File& outFile)
{
    outFile.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (new juce::FileOutputStream (outFile), sr, 2, 24, {}, 0));
    if (writer == nullptr) return false;
    return writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: NuDoubleRender <in.wav> <outDir>\n"); return 2; }
    juce::File inFile (juce::String (argv[1]).unquoted());
    juce::File dir (juce::String (argv[2]).unquoted());
    dir.createDirectory();

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (inFile));
    if (reader == nullptr) { std::printf ("cannot read %s\n", inFile.getFullPathName().toRawUTF8()); return 2; }
    juce::AudioBuffer<float> in ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&in, 0, (int) reader->lengthInSamples, 0, true, true);
    const double sr = reader->sampleRate;
    const double rawRms = rmsDb (in);
    std::printf ("input RMS %.2f dBFS (%d ch, %.0f Hz, %.2f s)\n",
                 rawRms, in.getNumChannels(), sr, in.getNumSamples() / sr);

    {
        juce::AudioBuffer<float> raw (2, in.getNumSamples());
        raw.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
        if (in.getNumChannels() > 1) raw.copyFrom (1, 0, in, 1, 0, in.getNumSamples());
        else raw.copyFrom (1, 0, in, 0, 0, in.getNumSamples());
        juce::File out = dir.getChildFile ("test-vocal--raw.wav");
        bool ok = writeWav (raw, sr, out);
        std::printf ("raw -> %s\n", ok ? out.getFullPathName().toRawUTF8() : "FAILED");
        if (! ok) return 1;
    }

    {
        NuDoubleProcessor proc; // defaults ARE the face defaults
        proc.setPlayConfigDetails (2, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        auto outBuf = renderThrough (proc, in);
        const double procRms = rmsDb (outBuf);
        const double deltaDb = rawRms - procRms; // level-match gain applied
        outBuf.applyGain ((float) juce::Decibels::decibelsToGain (deltaDb));
        // Peak safety: never ship a clipped match.
        float peak = 0.0f;
        for (int ch = 0; ch < 2; ++ch) peak = juce::jmax (peak, outBuf.getMagnitude (ch, 0, outBuf.getNumSamples()));
        std::printf ("doubled (face defaults): RMS %.2f dBFS before match; level-match delta %+.2f dB applied; peak after match %.3f\n",
                     procRms, deltaDb, peak);
        if (peak > 0.999f) { std::printf ("PEAK OVER 0 dBFS after match — FAIL\n"); return 1; }
        juce::File out = dir.getChildFile ("test-vocal--default-level-matched.wav");
        bool ok = writeWav (outBuf, sr, out);
        std::printf ("doubled -> %s\n", ok ? out.getFullPathName().toRawUTF8() : "FAILED");
        if (! ok) return 1;
    }
    return 0;
}
