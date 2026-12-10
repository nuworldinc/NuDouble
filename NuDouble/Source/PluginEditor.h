#pragma once

#include "PluginProcessor.h"

//==============================================================================
/** NuDouble editor — built to the approved v1 face (Leo design, Nia PASS,
    Sonny approved): black brushed metal + polished gold, VOICE TRACE hero
    window (one gold waveform enters as a single line, splits at a point
    that follows WIDTH into the original + copy traces spreading wider to
    the right over a gold stereo glow; copies sit behind the original per
    TIMING), DOUBLE ON pill top-left of the window, ONE DOUBLE /
    TWO DOUBLES mode pills (one line each) bottom-centre of the window,
    bottom row IN meter / AMOUNT / DETUNE / TIMING / WIDTH / OUTPUT /
    OUT meter with peak readout, house BYPASS pill top right.
    Bypassed: whole face dark grey, glow and meter lights out, traces
    collapse to one faint flat centre line, only BYPASS lit gold.
    Knob/panel/screw artwork is extracted from the approved still
    (Assets/extract_assets.py); live elements are drawn in code.
*/
class NuDoubleEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit NuDoubleEditor (NuDoubleProcessor& p);
    ~NuDoubleEditor() override = default;

    void paint (juce::Graphics& g) override;
    void resized() override;

    int getTimerCallCountForTest() const { return timerCallCount; }
    int timerCallCount = 0;

private:
    void timerCallback() override;
    void drawTraceWindow (juce::Graphics& g, juce::Rectangle<float> area);
    void drawMeter (juce::Graphics& g, juce::Rectangle<float> area,
                    bool isIn, float pkL, float pkR);
    void drawScrew (juce::Graphics& g, float cx, float cy, bool lit);
    void setMode (int modeIndex);

    NuDoubleProcessor& processor;

    juce::TextButton bypassButton { "BYPASS" };
    juce::TextButton doubleOnButton { "DOUBLE ON" };
    juce::TextButton oneButton { "ONE DOUBLE" };
    juce::TextButton twoButton { "TWO DOUBLES" };

    juce::Slider amountSlider, detuneSlider, timingSlider, widthSlider, outputSlider;
    juce::Label amountChip, detuneChip, timingChip, widthChip, outputChip;
    juce::Label amountLabel { {}, "AMOUNT" }, detuneLabel { {}, "DETUNE" },
                timingLabel { {}, "TIMING" }, widthLabel { {}, "WIDTH" },
                outputLabel { {}, "OUTPUT" };
    juce::Label outPeakLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> amountAtt, detuneAtt, timingAtt, widthAtt, outputAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt, doubleOnAtt;

    float meterDecayIn[2] = { 0.0f, 0.0f }, meterDecayOut[2] = { 0.0f, 0.0f };
    bool lastBypassSeen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuDoubleEditor)
};
