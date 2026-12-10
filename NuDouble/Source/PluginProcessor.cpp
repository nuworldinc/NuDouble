#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NuDoubleProcessor::createParameterLayout()
{
    using P = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using B = juce::AudioParameterBool;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto pctText = [] (float v, int) { return juce::String ((int) std::round (v)) + " %"; };
    auto centsText = [] (float v, int) { return "+" + juce::String ((int) std::round (v)) + " cents"; };
    auto msText = [] (float v, int) { return juce::String ((int) std::round (v)) + " ms"; };
    auto widthText = [] (float v, int) {
        return v >= 66.0f ? juce::String ("Wide") : (v >= 33.0f ? juce::String ("Medium") : juce::String ("Narrow"));
    };
    auto dbText = [] (float v, int) { return juce::String (v, 1) + " dB"; };

    params.push_back (std::make_unique<P> ("amount", "Amount",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 65.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pctText)));
    params.push_back (std::make_unique<P> ("detune", "Detune",
        juce::NormalisableRange<float> (0.0f, 25.0f, 0.1f), 8.0f,
        juce::AudioParameterFloatAttributes().withLabel ("cents").withStringFromValueFunction (centsText)));
    params.push_back (std::make_unique<P> ("timing", "Timing",
        juce::NormalisableRange<float> (0.0f, 40.0f, 0.5f), 18.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));
    params.push_back (std::make_unique<P> ("width", "Width",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (widthText)));
    params.push_back (std::make_unique<P> ("output", "Output",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));
    params.push_back (std::make_unique<C> ("mode", "Mode",
        juce::StringArray { "One Double", "Two Doubles" }, 1));
    params.push_back (std::make_unique<B> ("doubleOn", "Double On", true));
    params.push_back (std::make_unique<B> ("bypass", "Bypass", false));
    return { params.begin(), params.end() };
}

NuDoubleProcessor::NuDoubleProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "NuDoubleParams", createParameterLayout())
{
    amountParam   = parameters.getRawParameterValue ("amount");
    detuneParam   = parameters.getRawParameterValue ("detune");
    timingParam   = parameters.getRawParameterValue ("timing");
    widthParam    = parameters.getRawParameterValue ("width");
    outputParam   = parameters.getRawParameterValue ("output");
    modeParam     = parameters.getRawParameterValue ("mode");
    doubleOnParam = parameters.getRawParameterValue ("doubleOn");
    bypassParam   = parameters.getRawParameterValue ("bypass");
}

bool NuDoubleProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && out == juce::AudioChannelSet::stereo();
}

void NuDoubleProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    pitchWindow = juce::jmax (64, (int) std::round (sampleRate * 0.0213333)); // 1024 @ 48 k
    dryDelay = pitchWindow / 2;
    // Buffer must hold the pitch window + max timing (40 ms) + margin.
    const int bufSize = pitchWindow + (int) std::round (sampleRate * 0.060) + 64;
    delayBuf.assign ((size_t) bufSize, 0.0f);
    writePos = 0;
    dryRingL.assign (8192, 0.0f);
    dryRingR.assign (8192, 0.0f);
    dryWrite = 0;
    voiceA.phase = 0.0;
    voiceB.phase = 0.0;
    smoothAmount = *amountParam / 100.0;
    smoothDetune = *detuneParam;
    smoothTimingMs = *timingParam;
    smoothWidth = *widthParam / 100.0;
    smoothOutLin = juce::Decibels::decibelsToGain ((double) *outputParam);
    setLatencySamples (dryDelay);
    traceWrite.store (0);
    traceCount.store (0);
    traceHopCounter = 0;
    traceBlockPeak = 0.0f;
    outPeakHoldDb.store (-120.0f);
}

//==============================================================================
// Interpolated read from the circular delay buffer, `delaySamples` behind
// the most recently written sample (delay 0 = the sample just written).
float NuDoubleProcessor::readDelay (double delaySamples) const
{
    const int size = (int) delayBuf.size();
    double pos = (double) writePos - delaySamples;
    while (pos < 0.0) pos += (double) size;
    const int i0 = (int) pos;
    const double frac = pos - (double) i0;
    const float a = delayBuf[(size_t) i0];
    const float b = delayBuf[(size_t) ((i0 + 1) % size)];
    return (float) (a + (b - a) * frac);
}

float NuDoubleProcessor::PitchVoice::readTap (const std::vector<float>& buf, int writePosNow,
                                              double delaySamples) const
{
    const int size = (int) buf.size();
    double pos = (double) writePosNow - delaySamples;
    while (pos < 0.0) pos += (double) size;
    const int i0 = (int) pos;
    const double frac = pos - (double) i0;
    const float a = buf[(size_t) i0];
    const float b = buf[(size_t) ((i0 + 1) % size)];
    return (float) (a + (b - a) * frac);
}

// Two-tap Hann-crossfade pitch shift. Tap delays sweep across the window
// W; the sweep rate sets the ratio: delay shrinking at (ratio-1) per
// sample raises pitch by `ratio`, growing lowers it. Gains are sin^2 /
// cos^2 over the window so the two taps (half a window apart) sum to a
// constant power and the splice at the wrap is inaudible-ish (classic
// delay-line shifter behaviour — honest, with its known mild AM on
// sustained tones at large windows).
float NuDoubleProcessor::PitchVoice::process (const std::vector<float>& buf, int writePosNow,
                                              double ratio, int window)
{
    const double W = (double) window;
    const double d1 = phase * W;
    double ph2 = phase + 0.5;
    if (ph2 >= 1.0) ph2 -= 1.0;
    const double d2 = ph2 * W;
    const double g1 = std::sin (juce::MathConstants<double>::pi * d1 / W);
    const double g2 = std::sin (juce::MathConstants<double>::pi * d2 / W);
    const float out = (float) ((double) readTap (buf, writePosNow, d1) * g1 * g1
                             + (double) readTap (buf, writePosNow, d2) * g2 * g2);
    phase += (1.0 - ratio) / W;
    if (phase >= 1.0) phase -= 1.0;
    if (phase < 0.0) phase += 1.0;
    return out;
}

//==============================================================================
void NuDoubleProcessor::snapshotTrace (std::array<float, kTraceLen>& waveOut) const
{
    const int count = juce::jmin (traceCount.load(), kTraceLen);
    const int w = traceWrite.load();
    for (int i = 0; i < kTraceLen; ++i)
    {
        if (i < kTraceLen - count) { waveOut[(size_t) i] = 0.0f; continue; }
        const int idx = (w - count + (i - (kTraceLen - count)) + kTraceLen * 2) % kTraceLen;
        waveOut[(size_t) i] = traceWave[(size_t) idx].load();
    }
}

void NuDoubleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    float inPk[2] = { 0.0f, 0.0f };
    for (int ch = 0; ch < numCh; ++ch)
    {
        auto* d = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            inPk[juce::jmin (1, ch)] = juce::jmax (inPk[juce::jmin (1, ch)], std::abs (d[i]));
    }
    inPeaks[0].store (inPk[0]); inPeaks[1].store (inPk[numCh > 1 ? 1 : 0]);

    if (isBypassed())
    {
        // True bypass: samples pass untouched (bench proves bit-exact).
        outPeaks[0].store (inPk[0]); outPeaks[1].store (inPk[numCh > 1 ? 1 : 0]);
        return;
    }

    const double sr = currentSampleRate;
    const bool two = isTwoDoubles();
    const bool on = isDoubleOn();
    const double smoothCoeff = 1.0 - std::exp (-1.0 / (0.020 * sr)); // 20 ms param smoothing
    const int hop = juce::jmax (1, (int) (sr * 0.010));
    const double copyNorm = two ? 0.70710678118654752 : 1.0; // 1/sqrt(nCopies)

    float outPk[2] = { 0.0f, 0.0f };
    const int bufSize = (int) delayBuf.size();

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = buffer.getSample (0, i);
        const float r = numCh > 1 ? buffer.getSample (1, i) : l;
        const float mono = 0.5f * (l + r);

        // Smooth the knob values per-sample (no zipper on the blend).
        smoothAmount  += smoothCoeff * ((*amountParam / 100.0) - smoothAmount);
        smoothDetune  += smoothCoeff * ((double) *detuneParam - smoothDetune);
        smoothTimingMs += smoothCoeff * ((double) *timingParam - smoothTimingMs);
        smoothWidth   += smoothCoeff * ((*widthParam / 100.0) - smoothWidth);
        smoothOutLin  += smoothCoeff * (juce::Decibels::decibelsToGain ((double) *outputParam) - smoothOutLin);

        // Write the mono source, then read everything off the history.
        delayBuf[(size_t) writePos] = mono;

        const double timingSamples = smoothTimingMs * sr / 1000.0;

        float copyL = 0.0f, copyR = 0.0f;
        if (on)
        {
            const double ratioUp = std::pow (2.0, smoothDetune / 1200.0);
            const double ratioDn = std::pow (2.0, -smoothDetune / 1200.0);
            // The copy is read from a virtual write head offset back by
            // TIMING: total copy delay = tapDelay + TIMING, tap mean is
            // W/2 — exactly the dry delay — so the copy lands TIMING ms
            // behind the dry voice, as the knob states. (TIMING is
            // rounded to the nearest sample: < 1 sample error.)
            const int wpA = (int) ((writePos - (int) std::round (timingSamples)) % bufSize + bufSize) % bufSize;
            const float vA = voiceA.process (delayBuf, wpA, ratioUp, pitchWindow);
            float aL, aR, bL = 0.0f, bR = 0.0f;
            // Equal-power pan for copy A.
            if (two)
            {
                const double panA = -smoothWidth, panB = smoothWidth;
                aL = (float) std::cos ((panA + 1.0) * juce::MathConstants<double>::pi / 4.0);
                aR = (float) std::sin ((panA + 1.0) * juce::MathConstants<double>::pi / 4.0);
                const float vB = voiceB.process (delayBuf, wpA, ratioDn, pitchWindow);
                bL = (float) (vB * std::cos ((panB + 1.0) * juce::MathConstants<double>::pi / 4.0));
                bR = (float) (vB * std::sin ((panB + 1.0) * juce::MathConstants<double>::pi / 4.0));
                copyL = (float) ((vA * aL + bL) * smoothAmount * copyNorm);
                copyR = (float) ((vA * aR + bR) * smoothAmount * copyNorm);
            }
            else
            {
                const double pan = smoothWidth; // single copy panned right per WIDTH
                aL = (float) std::cos ((pan + 1.0) * juce::MathConstants<double>::pi / 4.0);
                aR = (float) std::sin ((pan + 1.0) * juce::MathConstants<double>::pi / 4.0);
                copyL = (float) (vA * aL * smoothAmount * copyNorm);
                copyR = (float) (vA * aR * smoothAmount * copyNorm);
            }
        }
        else
        {
            // Keep the pitch voices' phases advancing is unnecessary when
            // off; leave them parked (they re-fade via param smoothing on
            // the copy gain when re-enabled — amount of the copies is
            // gated by `on` only, so advance phases to avoid a stale-tap
            // burst: run them silently.)
            const double ratioUp = std::pow (2.0, smoothDetune / 1200.0);
            const double ratioDn = std::pow (2.0, -smoothDetune / 1200.0);
            const int wpA = (int) ((writePos - (int) std::round (timingSamples)) % bufSize + bufSize) % bufSize;
            (void) voiceA.process (delayBuf, wpA, ratioUp, pitchWindow);
            (void) voiceB.process (delayBuf, wpA, ratioDn, pitchWindow);
        }

        // Stereo dry, delayed by dryDelay samples (own ring buffers).
        dryRingL[(size_t) dryWrite] = l;
        dryRingR[(size_t) dryWrite] = r;
        const int dryRead = (dryWrite - dryDelay + (int) dryRingL.size()) % (int) dryRingL.size();
        const float dryL = dryRingL[(size_t) dryRead];
        const float dryR = dryRingR[(size_t) dryRead];
        dryWrite = (dryWrite + 1) % (int) dryRingL.size();

        const float ol = (float) ((dryL + copyL) * smoothOutLin);
        const float orr = (float) ((dryR + copyR) * smoothOutLin);
        buffer.setSample (0, i, ol);
        if (numCh > 1) buffer.setSample (1, i, orr);
        outPk[0] = juce::jmax (outPk[0], std::abs (ol));
        outPk[1] = juce::jmax (outPk[1], std::abs (orr));

        writePos = (writePos + 1) % bufSize;

        traceBlockPeak = juce::jmax (traceBlockPeak, std::abs (mono));
        if (++traceHopCounter >= hop)
        {
            traceHopCounter = 0;
            const int w = traceWrite.load();
            traceWave[(size_t) w].store (traceBlockPeak);
            traceWrite.store ((w + 1) % kTraceLen);
            if (traceCount.load() < kTraceLen) traceCount.store (traceCount.load() + 1);
            traceBlockPeak = 0.0f;
        }
    }

    outPeaks[0].store (outPk[0]); outPeaks[1].store (outPk[1]);
    const float pkDb = juce::Decibels::gainToDecibels (juce::jmax (outPk[0], outPk[1]), -120.0f);
    if (pkDb > outPeakHoldDb.load()) outPeakHoldDb.store (pkDb);
}

juce::AudioProcessorEditor* NuDoubleProcessor::createEditor()
{
    return new NuDoubleEditor (*this);
}

void NuDoubleProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void NuDoubleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NuDoubleProcessor();
}
