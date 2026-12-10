#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>

//==============================================================================
/**
    NuDouble v1.0.0 — vocal doubler. "NuDouble by Nu Legacy", NuWorld Inc.

    One vocal take made to feel like a believable double: pitch-shifted,
    timing-offset copies of the (mono-summed) voice blended beside the dry
    voice and spread in stereo. NOT a chorus: the copies are static-offset
    (fixed detune, fixed delay), with no LFO modulation anywhere.

    ENGINE DESIGN (choices made where the face spec was silent):
    - DETUNE scheme: symmetric. In TWO DOUBLES mode copy A is shifted
      +DETUNE cents and copy B -DETUNE cents. In ONE DOUBLE mode the single
      copy is shifted +DETUNE cents. Pitch shifting is a real two-tap
      Hann-crossfaded delay-line shifter (window W samples, see below) —
      the copies' pitch genuinely moves by the stated cents.
    - TIMING: both copies sit exactly TIMING ms behind the dry voice
      (their pitch-tap mean delay equals the dry delay, so the offset the
      knob states is the offset measured). Decorrelation between the two
      copies comes from the opposite detune, not hidden extra delays.
    - WIDTH: 0..100 (default 100 = "Wide" on the face). Equal-power pan:
      TWO DOUBLES pans copy A to -WIDTH and copy B to +WIDTH; ONE DOUBLE
      pans its single copy to +WIDTH (right). WIDTH 0 collapses both
      copies to centre (honest mono sum — with TIMING > 0 that sums into
      comb filtering against the dry voice; see README/bench notes).
    - AMOUNT: dry gain is always 1.0; each copy's gain is AMOUNT/100,
      scaled by 1/sqrt(numCopies) so ONE and TWO DOUBLES sit at a
      comparable blend level.
    - LATENCY: the pitch window is W = round(21.33 ms * sr) samples
      (1024 @ 48 kHz). The dry voice is delayed by exactly W/2 samples so
      it aligns with the copies' mean tap delay; the copies then sit a
      further TIMING ms behind. Reported latency = W/2 samples
      (512 @ 48 kHz), set via setLatencySamples and returned by
      getLatencySamples(). The plugin delays the dry path deliberately —
      that is the honest cost of aligning a pitch-shifted double.
    - Bypass is bit-exact (samples pass untouched). DOUBLE ON off = the
      plain (latency-delayed) dry voice with no copies.
*/
class NuDoubleProcessor : public juce::AudioProcessor
{
public:
    NuDoubleProcessor();
    ~NuDoubleProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NuDouble"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;

    std::atomic<float>* amountParam  = nullptr; // 0..100 %
    std::atomic<float>* detuneParam  = nullptr; // 0..25 cents
    std::atomic<float>* timingParam  = nullptr; // 0..40 ms
    std::atomic<float>* widthParam   = nullptr; // 0..100 (100 = Wide)
    std::atomic<float>* outputParam  = nullptr; // dB
    std::atomic<float>* modeParam    = nullptr; // choice 0 One / 1 Two
    std::atomic<float>* doubleOnParam = nullptr; // bool
    std::atomic<float>* bypassParam  = nullptr; // bool

    bool isBypassed() const { return bypassParam != nullptr && *bypassParam > 0.5f; }
    bool isDoubleOn() const { return doubleOnParam != nullptr && *doubleOnParam > 0.5f; }
    bool isTwoDoubles() const { return modeParam != nullptr && *modeParam > 0.5f; }

    float getInPeak (int ch) const { return inPeaks[(size_t) juce::jlimit (0, 1, ch)].load(); }
    float getOutPeak (int ch) const { return outPeaks[(size_t) juce::jlimit (0, 1, ch)].load(); }
    float getOutPeakHoldDb() const { return outPeakHoldDb.load(); }
    void resetOutPeakHold() { outPeakHoldDb.store (-120.0f); }
    double getSampleRate() const { return currentSampleRate; }
    int getPitchWindowSamples() const { return pitchWindow; }

    // Trace history for the editor: per ~10 ms hop input peak.
    static constexpr int kTraceLen = 512;
    void snapshotTrace (std::array<float, kTraceLen>& waveOut) const;
    int getTraceCount() const { return traceCount.load(); }

private:
    // One pitch-shifted voice: two Hann-crossfaded delay taps over the
    // shared circular buffer, phase drifting at (1 - ratio) / W.
    struct PitchVoice
    {
        double phase = 0.0; // 0..1 across the window
        float readTap (const std::vector<float>& buf, int writePos, double delaySamples) const;
        float process (const std::vector<float>& buf, int writePos, double ratio, int window);
    };

    double currentSampleRate = 48000.0;
    int pitchWindow = 1024;              // W samples (~21.33 ms @ 48 k)
    int dryDelay = 512;                  // W/2
    std::vector<float> delayBuf;         // mono source history
    int writePos = 0;
    std::vector<float> dryRingL, dryRingR; // stereo dry delay (dryDelay samples)
    int dryWrite = 0;
    PitchVoice voiceA, voiceB;
    double smoothAmount = 0.65, smoothDetune = 8.0, smoothTimingMs = 18.0,
           smoothWidth = 1.0, smoothOutLin = 1.0;

    float readDelay (double delaySamples) const;

    std::array<std::atomic<float>, 2> inPeaks { 0.0f, 0.0f };
    std::array<std::atomic<float>, 2> outPeaks { 0.0f, 0.0f };
    std::atomic<float> outPeakHoldDb { -120.0f };

    std::array<std::atomic<float>, kTraceLen> traceWave {};
    std::atomic<int> traceWrite { 0 };
    std::atomic<int> traceCount { 0 };
    int traceHopCounter = 0;
    float traceBlockPeak = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuDoubleProcessor)
};
