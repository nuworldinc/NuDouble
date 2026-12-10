#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

namespace
{
    juce::Image assetImage (const char* data, int size)
    {
        return juce::ImageCache::getFromMemory (data, size);
    }
    const juce::Image& faceBg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::face_bg_png, BinaryData::face_bg_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::face_bg_grey_png, BinaryData::face_bg_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& knobImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::knob_png, BinaryData::knob_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::knob_grey_png, BinaryData::knob_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& panelTexImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::panel_tex_png, BinaryData::panel_tex_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::panel_tex_grey_png, BinaryData::panel_tex_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& screwImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::screw_png, BinaryData::screw_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::screw_grey_png, BinaryData::screw_grey_pngSize);
        return grey ? greyImg : live;
    }

    const juce::Colour gold      { 0xffc9a227 };
    const juce::Colour goldLight { 0xffe8c96a };
    const juce::Colour panel     { 0xff17181c };
    const juce::Colour panelEdge { 0xff3a3d45 };
    const juce::Colour ink       { 0xfff2ead2 };
    const juce::Colour greyMid   { 0xff83848a };

    //==========================================================================
    /** House black-and-gold look (same family as NuLevel/NuReel/NuVerb):
        gradient pills (BYPASS stays lit gold in both states), rotary
        knobs use the artwork EXTRACTED FROM THE APPROVED FACE with the
        pointer line drawn clean in code. */
    struct NuDoubleLookAndFeel : public juce::LookAndFeel_V4
    {
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
        {
            return juce::Font (juce::jmin (13.0f, buttonHeight * 0.52f), juce::Font::bold);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                   const juce::Colour&, bool highlighted, bool down) override
        {
            auto bounds = b.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
            const bool on = b.getToggleState();
            const bool enabled = b.isEnabled();
            const bool isBypass = b.getComponentID() == "bypass";
            juce::Colour top, bottom, border;

            if (isBypass)
            {
                top = goldLight; bottom = gold; border = goldLight;
            }
            else if (! enabled)
            {
                top = juce::Colour (0xff35353b); bottom = juce::Colour (0xff222227);
                border = juce::Colour (0xff55565c);
            }
            else if (on)
            {
                top = goldLight; bottom = gold; border = goldLight;
            }
            else
            {
                top = juce::Colour (0xff26272c); bottom = juce::Colour (0xff141518);
                border = panelEdge;
            }
            if (down && enabled) { top = top.darker (0.15f); bottom = bottom.darker (0.15f); }
            if (highlighted && enabled) { top = top.brighter (0.1f); bottom = bottom.brighter (0.06f); }

            if ((isBypass || on) && enabled)
            {
                g.setColour (gold.withAlpha (0.35f));
                g.fillRoundedRectangle (bounds.expanded (3.0f), 9.0f);
            }
            g.setGradientFill (juce::ColourGradient (top, bounds.getCentreX(), bounds.getY(),
                                                     bottom, bounds.getCentreX(), bounds.getBottom(), false));
            g.fillRoundedRectangle (bounds, 7.0f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawLine (bounds.getX() + 7.0f, bounds.getY() + 1.0f,
                        bounds.getRight() - 7.0f, bounds.getY() + 1.0f, 1.0f);
            g.setColour (border);
            g.drawRoundedRectangle (bounds, 7.0f, 1.2f);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                               juce::Slider& slider) override
        {
            const bool enabled = slider.isEnabled();
            auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
            const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 8.0f;
            if (diameter <= 8.0f) return;
            auto knob = juce::Rectangle<float> (bounds.getCentreX() - diameter * 0.5f,
                                                bounds.getCentreY() - diameter * 0.5f,
                                                diameter, diameter);
            const float cx = knob.getCentreX(), cy = knob.getCentreY();
            const float r = diameter * 0.5f;
            const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

            g.setColour (enabled ? gold.withAlpha (0.75f) : greyMid.withAlpha (0.5f));
            for (int t = 0; t <= 10; ++t)
            {
                const float a = rotaryStartAngle + (rotaryEndAngle - rotaryStartAngle) * (float) t / 10.0f;
                const float r1 = r + 4.0f, r2 = r + (t % 5 == 0 ? 9.0f : 7.0f);
                g.drawLine (cx + std::sin (a) * r1, cy - std::cos (a) * r1,
                            cx + std::sin (a) * r2, cy - std::cos (a) * r2, 1.2f);
            }

            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillEllipse (knob.translated (0.0f, 3.5f).expanded (1.0f));
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillEllipse (knob.translated (0.0f, 7.0f).expanded (3.0f));
            g.setOpacity (1.0f);
            {
                const auto& img = knobImg (! enabled);
                const float iw = (float) img.getWidth(), ih = (float) img.getHeight();
                auto t = juce::AffineTransform::translation (-iw * 0.5f, -ih * 0.5f)
                             .followedBy (juce::AffineTransform::rotation (angle))
                             .followedBy (juce::AffineTransform::scale (knob.getWidth() / iw,
                                                                        knob.getHeight() / ih))
                             .followedBy (juce::AffineTransform::translation (cx, cy));
                g.drawImageTransformed (img, t);
            }

            // Pointer line — drawn clean in code per the spec's build note.
            const float px = cx + std::sin (angle) * r * 0.78f;
            const float py = cy - std::cos (angle) * r * 0.78f;
            g.setColour (juce::Colour (0xff1c1402));
            g.drawLine (cx + std::sin (angle) * r * 0.24f, cy - std::cos (angle) * r * 0.24f,
                        px, py, 3.2f);
        }
    };

    NuDoubleLookAndFeel& nudoubleLnf()
    {
        static NuDoubleLookAndFeel lnf;
        return lnf;
    }

    void styleKnob (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setLookAndFeel (&nudoubleLnf());
    }
    void styleLabel (juce::Label& l, float size = 10.5f)
    {
        l.setColour (juce::Label::textColourId, gold);
        l.setFont (juce::Font (size, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
    }
    void styleChip (juce::Label& l)
    {
        l.setColour (juce::Label::textColourId, ink);
        l.setColour (juce::Label::backgroundColourId, juce::Colour (0xff0b0b0d));
        l.setColour (juce::Label::outlineColourId, gold.withAlpha (0.8f));
        l.setFont (juce::Font (12.0f, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
    }
    void stylePill (juce::TextButton& b, const char* id)
    {
        b.setComponentID (id);
        b.setClickingTogglesState (true);
        b.setColour (juce::TextButton::buttonColourId, panel);
        b.setColour (juce::TextButton::buttonOnColourId, gold);
        b.setColour (juce::TextButton::textColourOffId, ink);
        b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        b.setLookAndFeel (&nudoubleLnf());
    }
}

//==============================================================================
NuDoubleEditor::NuDoubleEditor (NuDoubleProcessor& p) : AudioProcessorEditor (&p), processor (p)
{
    setSize (1024, 640);

    stylePill (bypassButton, "bypass");
    bypassButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff241a04));
    bypassButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff241a04));
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<ButtonAttachment> (processor.parameters, "bypass", bypassButton);

    stylePill (doubleOnButton, "doubleOn");
    addAndMakeVisible (doubleOnButton);
    doubleOnAtt = std::make_unique<ButtonAttachment> (processor.parameters, "doubleOn", doubleOnButton);

    // Mode pills: one line of text each (spec build note), driven onto
    // the choice parameter directly.
    stylePill (oneButton, "mode");
    stylePill (twoButton, "mode");
    oneButton.setClickingTogglesState (false);
    twoButton.setClickingTogglesState (false);
    oneButton.onClick = [this] { setMode (0); };
    twoButton.onClick = [this] { setMode (1); };
    addAndMakeVisible (oneButton);
    addAndMakeVisible (twoButton);

    styleKnob (amountSlider); styleKnob (detuneSlider); styleKnob (timingSlider);
    styleKnob (widthSlider); styleKnob (outputSlider);
    amountAtt = std::make_unique<SliderAttachment> (processor.parameters, "amount", amountSlider);
    detuneAtt = std::make_unique<SliderAttachment> (processor.parameters, "detune", detuneSlider);
    timingAtt = std::make_unique<SliderAttachment> (processor.parameters, "timing", timingSlider);
    widthAtt  = std::make_unique<SliderAttachment> (processor.parameters, "width", widthSlider);
    outputAtt = std::make_unique<SliderAttachment> (processor.parameters, "output", outputSlider);
    for (auto* s : { &amountSlider, &detuneSlider, &timingSlider, &widthSlider, &outputSlider })
        addAndMakeVisible (*s);

    for (auto* c : { &amountChip, &detuneChip, &timingChip, &widthChip, &outputChip })
    {
        styleChip (*c);
        addAndMakeVisible (*c);
    }
    for (auto* l : { &amountLabel, &detuneLabel, &timingLabel, &widthLabel, &outputLabel })
    {
        styleLabel (*l);
        addAndMakeVisible (*l);
    }

    outPeakLabel.setColour (juce::Label::textColourId, ink);
    outPeakLabel.setFont (juce::Font (10.5f, juce::Font::bold));
    outPeakLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (outPeakLabel);

    startTimerHz (30);
    timerCallback();
}

void NuDoubleEditor::setMode (int modeIndex)
{
    if (auto* param = processor.parameters.getParameter ("mode"))
        param->setValueNotifyingHost (modeIndex == 1 ? 1.0f : 0.0f);
}

void NuDoubleEditor::timerCallback()
{
    ++timerCallCount;
    const bool bypass = processor.isBypassed();
    if (bypass != lastBypassSeen)
    {
        lastBypassSeen = bypass;
        for (auto* s : { &amountSlider, &detuneSlider, &timingSlider, &widthSlider, &outputSlider })
            s->setEnabled (! bypass);
        doubleOnButton.setEnabled (! bypass);
        oneButton.setEnabled (! bypass);
        twoButton.setEnabled (! bypass);
        const auto chipText = bypass ? greyMid : ink;
        const auto chipEdge = bypass ? panelEdge : gold.withAlpha (0.8f);
        for (auto* c : { &amountChip, &detuneChip, &timingChip, &widthChip, &outputChip })
        {
            c->setColour (juce::Label::textColourId, chipText);
            c->setColour (juce::Label::outlineColourId, chipEdge);
        }
        const auto labText = bypass ? greyMid : gold;
        for (auto* l : { &amountLabel, &detuneLabel, &timingLabel, &widthLabel, &outputLabel })
            l->setColour (juce::Label::textColourId, labText);
        outPeakLabel.setColour (juce::Label::textColourId, chipText);
    }

    // Mode pills reflect the choice parameter (one line each).
    const bool two = processor.isTwoDoubles();
    oneButton.setToggleState (! two, juce::dontSendNotification);
    twoButton.setToggleState (two, juce::dontSendNotification);

    // Chips carry the values, in the face's own formats.
    amountChip.setText (juce::String ((int) std::round (*processor.amountParam)) + "%", juce::dontSendNotification);
    detuneChip.setText ("+" + juce::String ((int) std::round (*processor.detuneParam)) + " cents", juce::dontSendNotification);
    timingChip.setText (juce::String ((int) std::round (*processor.timingParam)) + " ms", juce::dontSendNotification);
    const float w = *processor.widthParam;
    widthChip.setText (w >= 66.0f ? "Wide" : (w >= 33.0f ? "Medium" : "Narrow"), juce::dontSendNotification);
    outputChip.setText (juce::String (*processor.outputParam, 1) + " dB", juce::dontSendNotification);
    outPeakLabel.setText ("peak " + juce::String (processor.getOutPeakHoldDb(), 1) + " dB",
                          juce::dontSendNotification);

    for (int ch = 0; ch < 2; ++ch)
    {
        meterDecayIn[ch] = juce::jmax (processor.getInPeak (ch), meterDecayIn[ch] * 0.88f);
        meterDecayOut[ch] = juce::jmax (processor.getOutPeak (ch), meterDecayOut[ch] * 0.88f);
    }
    repaint();
}

//==============================================================================
void NuDoubleEditor::resized()
{
    bypassButton.setBounds (874, 14, 128, 34);
    doubleOnButton.setBounds (54, 118, 118, 32);
    oneButton.setBounds (386, 366, 110, 28);
    twoButton.setBounds (502, 366, 134, 28);

    // Bottom row (approved order): IN | AMOUNT | DETUNE | TIMING | WIDTH | OUTPUT | OUT
    // Knob centres are the approved still's centres scaled to the editor:
    // still x 520/735/960/1165/1393 @1920 -> 277/392/512/621/743 @1024.
    const int centres[5] = { 277, 392, 512, 621, 743 };
    juce::Slider* sliders[5] = { &amountSlider, &detuneSlider, &timingSlider, &widthSlider, &outputSlider };
    juce::Label* chips[5] = { &amountChip, &detuneChip, &timingChip, &widthChip, &outputChip };
    juce::Label* labels[5] = { &amountLabel, &detuneLabel, &timingLabel, &widthLabel, &outputLabel };
    for (int i = 0; i < 5; ++i)
    {
        chips[i]->setBounds (centres[i] - 48, 436, 96, 22);
        labels[i]->setBounds (centres[i] - 58, 460, 116, 14);
        sliders[i]->setBounds (centres[i] - 38, 476, 76, 76);
    }
    outPeakLabel.setBounds (880, 458, 112, 14);
}

//==============================================================================
void NuDoubleEditor::drawScrew (juce::Graphics& g, float cx, float cy, bool lit)
{
    const float d = 26.0f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (cx - d * 0.5f, cy - d * 0.5f + 1.8f, d, d);
    const auto& img = screwImg (! lit);
    g.setOpacity (1.0f);
    g.drawImage (img, cx - d * 0.5f, cy - d * 0.5f, d, d,
                 0, 0, img.getWidth(), img.getHeight());
}

void NuDoubleEditor::drawMeter (juce::Graphics& g, juce::Rectangle<float> area,
                                bool isIn, float pkL, float pkR)
{
    const bool bypass = processor.isBypassed();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (area.translated (0.0f, 2.5f).expanded (0.5f), 6.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff131418), area.getX(), area.getY(),
                                             juce::Colour (0xff08080a), area.getX(), area.getBottom(), false));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (area, 5.0f, 1.1f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawLine (area.getX() + 5.0f, area.getY() + 0.75f, area.getRight() - 5.0f, area.getY() + 0.75f, 1.0f);

    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText (isIn ? "IN" : "OUT", area.getX(), area.getY() + 4.0f, area.getWidth(), 14.0f,
                juce::Justification::centred);

    const float pks[2] = { pkL, pkR };
    auto inner = area.reduced (10.0f, 0.0f);
    inner.removeFromTop (isIn ? 24.0f : 42.0f);
    inner.removeFromBottom (18.0f);
    const float barW = 20.0f, gap = 12.0f;
    const float totalW = barW * 2.0f + gap;
    const float x0 = area.getCentreX() - totalW * 0.5f;

    // Clean scale numbers on the OUT meter (spec build note).
    if (! isIn)
    {
        g.setColour (greyMid);
        g.setFont (juce::Font (8.0f));
        for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -48.0f })
        {
            const float frac = (db + 54.0f) / 54.0f;
            const float y = inner.getBottom() - frac * inner.getHeight();
            g.drawText (juce::String ((int) db), area.getRight() - 16.0f, y - 4.0f, 14.0f, 8.0f,
                        juce::Justification::centredRight);
        }
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = juce::Rectangle<float> (x0 + ch * (barW + gap), inner.getY(), barW, inner.getHeight());
        g.setColour (juce::Colour (0xff16171a));
        g.fillRoundedRectangle (bar, 3.0f);
        const float db = juce::Decibels::gainToDecibels (juce::jmax (pks[ch], 1.0e-5f), -54.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f);
        if (! bypass && frac > 0.01f)
        {
            const int segs = 18;
            const int lit = (int) std::round (frac * (float) segs);
            const float segH = bar.getHeight() / (float) segs;
            for (int sgm = 0; sgm < lit; ++sgm)
            {
                const float f = (float) sgm / (float) segs;
                g.setColour (f > 0.88f ? juce::Colour (0xffe23b2e)
                             : (f > 0.68f ? juce::Colour (0xfff2c230)
                                          : juce::Colour (0xff4fc94f)));
                auto seg = juce::Rectangle<float> (bar.getX() + 2.0f,
                                                   bar.getBottom() - (sgm + 1) * segH + 1.0f,
                                                   bar.getWidth() - 4.0f, segH - 2.0f);
                g.fillRoundedRectangle (seg, 1.5f);
            }
        }
        g.setColour (bypass ? greyMid : gold);
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        g.drawText (ch == 0 ? "L" : "R", bar.getX(), area.getBottom() - 16.0f, bar.getWidth(), 12.0f,
                    juce::Justification::centred);
    }
}

void NuDoubleEditor::drawTraceWindow (juce::Graphics& g, juce::Rectangle<float> area)
{
    const bool bypass = processor.isBypassed();
    const bool on = processor.isDoubleOn() && ! bypass;
    const bool two = processor.isTwoDoubles();
    const float widthNorm = juce::jlimit (0.0f, 1.0f, *processor.widthParam / 100.0f);
    const float timingMs = *processor.timingParam;

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0a0b0d), area.getX(), area.getY(),
                                             juce::Colour (0xff050506), area.getX(), area.getBottom(), false));
    g.fillRoundedRectangle (area, 6.0f);

    g.setColour (juce::Colours::white.withAlpha (0.055f));
    for (int gx = 1; gx < 16; ++gx)
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * (float) gx / 16.0f),
                            area.getY(), area.getBottom());
    for (int gy = 1; gy < 8; ++gy)
        g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * (float) gy / 8.0f),
                              area.getX(), area.getRight());

    std::array<float, NuDoubleProcessor::kTraceLen> wave;
    processor.snapshotTrace (wave);
    const int n = NuDoubleProcessor::kTraceLen;
    const float midY = area.getCentreY();

    if (! on)
    {
        // Bypassed / DOUBLE OFF: one faint flat centre line (house style).
        g.setColour (juce::Colour (0xff9a9ba1).withAlpha (0.4f));
        for (int i = 0; i < n; ++i)
        {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (n - 1);
            const float h = juce::jmax (0.6f, wave[(size_t) i] * area.getHeight() * 0.035f);
            g.drawVerticalLine ((int) std::lround (x), midY - h, midY + h);
        }
    }
    else
    {
        // Split point follows WIDTH: Wide (default) splits at ~46% across
        // (approved as-is); Narrow pushes the split to ~88% with almost
        // no spread.
        const float splitFrac = 0.88f - 0.42f * widthNorm;
        const float splitX = area.getX() + area.getWidth() * splitFrac;

        const float waveAmp = area.getHeight() * 0.22f;
        const float maxSpread = area.getHeight() * 0.335f * widthNorm;
        const int timingHops = (int) std::round (timingMs / 10.0f); // 10 ms per hop

        // Warm gold stereo glow: wedge GEOMETRY (narrow at the split,
        // widening left -> right) but NO filled wedge shape at all.
        // The glow is rendered into a low-resolution offscreen image
        // whose per-pixel alpha is a true 2D falloff: a Gaussian around
        // the centre line whose sigma grows with distance past the
        // split (so it is brightest along the centre line near the
        // traces and dissolves into black toward the wedge edges),
        // ramped in past the split and tapered toward the right edge.
        // The low-res image is drawn scaled up with high-quality
        // resampling, which feathers it further — there is no path
        // boundary anywhere, so no hard diagonal edge and no dark
        // triangular corner can appear in any mode.
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (area, 6.0f);
            g.reduceClipRegion (clip);

            const int glowW = juce::jmax (16, (int) std::ceil (area.getWidth() / 4.0f));
            const int glowH = juce::jmax (16, (int) std::ceil (area.getHeight() / 4.0f));
            juce::Image glowImg (juce::Image::ARGB, glowW, glowH, true);
            {
                juce::Image::BitmapData bd (glowImg, juce::Image::BitmapData::writeOnly);
                const float splitLow = (splitX - area.getX()) / 4.0f;
                const float midLow = (midY - area.getY()) / 4.0f;
                const float spanLow = juce::jmax (1.0f, (float) glowW - splitLow);
                const float peakAlpha = 0.34f + 0.08f * widthNorm;
                for (int gy = 0; gy < glowH; ++gy)
                {
                    for (int gx = 0; gx < glowW; ++gx)
                    {
                        float a = 0.0f;
                        if (gx >= (int) splitLow)
                        {
                            const float t = juce::jlimit (0.0f, 1.0f,
                                                          ((float) gx - splitLow) / spanLow);
                            // Sigma (in low-res px) grows from ~0 at the
                            // split to the wedge half-height at the right.
                            const float sigma = juce::jmax (0.6f,
                                (maxSpread + area.getHeight() * 0.10f) / 4.0f
                                    * std::pow (t, 0.75f));
                            const float dy = (float) gy - midLow;
                            const float gauss = std::exp (-(dy * dy) / (2.0f * sigma * sigma));
                            // Ramp in quickly past the split, taper
                            // gently toward the right edge.
                            const float rampIn = std::pow (t, 0.35f);
                            const float taper = 1.0f - 0.30f * juce::jmax (0.0f, (t - 0.70f) / 0.30f);
                            a = peakAlpha * rampIn * taper * gauss;
                        }
                        bd.setPixelColour (gx, gy, gold.withAlpha (juce::jlimit (0.0f, 1.0f, a)));
                    }
                }
            }
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.setOpacity (1.0f);
            g.drawImage (glowImg, area.getX(), area.getY(), area.getWidth(), area.getHeight(),
                         0, 0, glowW, glowH);
        }

        // Trace envelope: only a whisper of neighbour bleed (d <= 2,
        // shallow falloff) so syllable peaks and the near-silent gaps
        // between them stay distinct — heavy smoothing merged bursts
        // into one fat sustained ribbon. Shaping thins the valleys.
        std::array<float, NuDoubleProcessor::kTraceLen> env;
        for (int i = 0; i < n; ++i)
        {
            float m = wave[(size_t) i];
            for (int d = 1; d <= 2; ++d)
            {
                const float fall = 1.0f - 0.35f * (float) d;
                if (i - d >= 0) m = juce::jmax (m, wave[(size_t) (i - d)] * fall);
                if (i + d <  n) m = juce::jmax (m, wave[(size_t) (i + d)] * fall);
            }
            env[(size_t) i] = std::pow (juce::jlimit (0.0f, 1.0f, m), 1.25f);
        }
        auto sampleEnv = [&env] (float fi) -> float
        {
            fi = juce::jlimit (0.0f, (float) (NuDoubleProcessor::kTraceLen - 1), fi);
            const int i0 = (int) fi;
            const int i1 = juce::jmin (NuDoubleProcessor::kTraceLen - 1, i0 + 1);
            const float fr = fi - (float) i0;
            return env[(size_t) i0] * (1.0f - fr) + env[(size_t) i1] * fr;
        };

        // Signed fine oscillation (deterministic mix of sines, irregular
        // like a real voice waveform): the waveform's instantaneous
        // value, swinging above AND below the trace's centre line.
        auto waveOsc = [] (float p, float seed) -> float
        {
            const float v = 0.80f * std::sin (p * 0.72f + seed)
                          + 0.34f * std::sin (p * 1.91f + seed * 1.7f + 1.1f)
                          + 0.16f * std::sin (p * 0.19f + seed * 0.6f);
            return juce::jlimit (-1.0f, 1.0f, v * 0.92f);
        };

        auto drawTrace = [&] (float centreOffset, int indexShift, float ampScale,
                              juce::Colour col, bool isCopy)
        {
            // THIN OSCILLATING LINE, drawn the way a real waveform /
            // oscilloscope trace is drawn (redo round 3 — Nia's last
            // defect): the trace is a single polyline through the
            // waveform's INSTANTANEOUS value at each pixel column,
            // y = centre + envelope x signed oscillation. There is NO
            // vertical stroke spanning -envelope..+envelope anywhere,
            // so no column can merge with its neighbours into a solid
            // filled silhouette: inside a burst the line's rapid swing
            // leaves black showing through between swings, and the
            // voice shape comes from the swing following the envelope.
            // A small envelope floor keeps the line oscillating at low
            // amplitude in the quiet gaps too, so it never collapses
            // to a bare straight connector line, on any trace, all the
            // way to the right edge. Copies start exactly ON the
            // original at the split point and blend into their own
            // phase / TIMING-shifted envelope just past it, so the
            // incoming trace stays a single line until the split.
            const float seed = centreOffset * 0.05f + (float) indexShift * 0.37f;
            const int steps = (int) area.getWidth();
            const int startPx = isCopy ? (int) std::ceil (splitFrac * (float) steps) : 0;

            juce::Path path;
            for (int px = startPx; px <= steps; ++px)
            {
                const float xf = (float) px / (float) steps;
                const float x = area.getX() + (float) px;
                float off = 0.0f;
                if (xf > splitFrac)
                {
                    // Fast-opening spread (t^0.6): the copies visibly
                    // diverge AT the split point (~46% at Wide), then
                    // keep widening to full spread at the right edge.
                    const float t = (xf - splitFrac) / (1.0f - splitFrac);
                    off = centreOffset * std::pow (t, 0.6f);
                }
                // Blend factor: 0 at the split (copy == original),
                // 1 shortly past it (copy fully on its own phase).
                float bt = 1.0f;
                if (isCopy)
                {
                    const float btRaw = juce::jlimit (0.0f, 1.0f,
                        (xf - splitFrac) / juce::jmax (0.01f, 0.12f * (1.0f - splitFrac)));
                    bt = btRaw * btRaw * (3.0f - 2.0f * btRaw);
                }
                const float eOrig = sampleEnv (xf * (float) (n - 1));
                const float eOwn  = sampleEnv (xf * (float) (n - 1) - (float) indexShift);
                const float e = eOrig + (eOwn - eOrig) * bt;
                const float oscOrig = waveOsc ((float) px, 0.0f);
                const float oscOwn  = waveOsc ((float) px, seed * 40.0f);
                const float osc = oscOrig + (oscOwn - oscOrig) * bt;
                const float eEff = 0.055f + 0.945f * e; // quiet-gap floor
                const float y = midY + off + osc * eEff * waveAmp * ampScale;
                if (px == startPx) path.startNewSubPath (x, y);
                else               path.lineTo (x, y);
            }

            // Soft halo first, then the thin core line (approved gold).
            g.setColour (col.withAlpha (col.getFloatAlpha() * 0.16f));
            g.strokePath (path, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
            g.setColour (col);
            g.strokePath (path, juce::PathStrokeType (1.35f, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        };

        // Copies first (behind), then the original centre trace on top.
        // Copy traces sit behind the original per TIMING (index shift).
        drawTrace (-maxSpread, timingHops, 0.9f, goldLight.withAlpha (0.85f), true); // upper copy
        if (two)
            drawTrace (+maxSpread, timingHops, 0.9f, goldLight.withAlpha (0.85f), true); // lower copy
        drawTrace (0.0f, 0, 1.0f, gold.withAlpha (0.95f), false); // original
    }

    // Glass finish.
    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (area, 6.0f);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f),
                                             area.getX(), area.getY(),
                                             juce::Colours::black.withAlpha (0.0f),
                                             area.getX(), area.getY() + 26.0f, false));
    g.fillRect (area.getX(), area.getY(), area.getWidth(), 26.0f);
    if (! bypass)
    {
        // Subtle top-corner sheen ONLY (approved glass): a soft light
        // pooling in the top-left corner of the window, fading to
        // nothing well inside the first third — no broad diagonal band
        // across the window.
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.085f),
                                                 area.getX(), area.getY(),
                                                 juce::Colours::white.withAlpha (0.0f),
                                                 area.getX() + area.getWidth() * 0.38f,
                                                 area.getY() + area.getHeight() * 0.52f, false));
        g.fillRect (area);
    }
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawLine (area.getX() + 6.0f, area.getY() + 0.75f,
                area.getRight() - 6.0f, area.getY() + 0.75f, 1.0f);
}

void NuDoubleEditor::paint (juce::Graphics& g)
{
    const bool bypass = processor.isBypassed();
    auto bounds = getLocalBounds().toFloat();

    {
        const auto& bg = faceBg (bypass);
        g.setOpacity (1.0f);
        g.drawImage (bg, 0.0f, 0.0f, bounds.getWidth(), bounds.getHeight(),
                     0, 0, bg.getWidth(), bg.getHeight());
    }

    auto frame = bounds.reduced (10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (frame.translated (0.0f, 1.5f), 12.0f, 2.0f);
    g.setColour (bypass ? greyMid.withAlpha (0.6f) : gold.withAlpha (0.85f));
    g.drawRoundedRectangle (frame, 12.0f, 1.4f);
    g.setColour (juce::Colours::white.withAlpha (bypass ? 0.05f : 0.13f));
    g.drawLine (frame.getX() + 12.0f, frame.getY() + 0.75f,
                frame.getRight() - 12.0f, frame.getY() + 0.75f, 1.0f);

    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.setFont (juce::Font (juce::FontOptions ("DejaVu Serif", 38.0f, juce::Font::plain)));
    g.drawText ("NuDouble", 0, 6, getWidth(), 42, juce::Justification::centred);
    g.setColour (bypass ? juce::Colour (0xff9a9ba1) : gold);
    g.drawText ("NuDouble", 0, 4, getWidth(), 42, juce::Justification::centred);
    g.setFont (juce::Font (13.0f));
    g.setColour (bypass ? greyMid : gold.withAlpha (0.9f));
    g.drawText ("by Nu Legacy", 0, 46, getWidth(), 16, juce::Justification::centred);

    // VOICE TRACE panel: thick bevelled black inset as approved.
    auto tracePanel = juce::Rectangle<float> (26.0f, 80.0f, (float) getWidth() - 52.0f, 340.0f);
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillRoundedRectangle (tracePanel.translated (0.0f, 4.0f).expanded (2.0f), 12.0f);
    {
        const auto& ptex = panelTexImg (bypass);
        g.setOpacity (1.0f);
        g.drawImage (ptex, tracePanel.getX(), tracePanel.getY(),
                     tracePanel.getWidth(), tracePanel.getHeight(),
                     0, 0, ptex.getWidth(), ptex.getHeight());
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xcc191a1e), 0.0f, tracePanel.getY(),
                                             juce::Colour (0xe608080a), 0.0f, tracePanel.getBottom(), false));
    g.fillRoundedRectangle (tracePanel, 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.drawRoundedRectangle (tracePanel.reduced (3.0f), 9.0f, 6.0f);
    g.setColour (juce::Colour (0xff232529).withAlpha (0.9f));
    g.drawRoundedRectangle (tracePanel.reduced (6.5f), 8.0f, 2.5f);
    g.setColour (bypass ? panelEdge : gold.withAlpha (0.55f));
    g.drawRoundedRectangle (tracePanel, 10.0f, 1.2f);
    g.setColour (juce::Colours::white.withAlpha (bypass ? 0.05f : 0.20f));
    g.drawLine (tracePanel.getX() + 12.0f, tracePanel.getY() + 4.0f,
                tracePanel.getRight() - 12.0f, tracePanel.getY() + 4.0f, 1.4f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawLine (tracePanel.getX() + 12.0f, tracePanel.getBottom() - 4.0f,
                tracePanel.getRight() - 12.0f, tracePanel.getBottom() - 4.0f, 2.0f);
    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("VOICE TRACE", tracePanel.getX() + 30.0f, tracePanel.getY() + 8.0f, 140.0f, 16.0f,
                juce::Justification::centredLeft);

    auto traceArea = juce::Rectangle<float> (tracePanel.getX() + 14.0f, tracePanel.getY() + 24.0f,
                                             tracePanel.getWidth() - 28.0f, tracePanel.getHeight() - 40.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (traceArea.expanded (4.0f), 8.0f, 7.0f);
    g.setColour (juce::Colour (0xff2a2c31).withAlpha (0.9f));
    g.drawRoundedRectangle (traceArea.expanded (1.5f), 7.0f, 2.0f);
    drawTraceWindow (g, traceArea);

    drawMeter (g, juce::Rectangle<float> (56.0f, 436.0f, 108.0f, 150.0f), true,
               meterDecayIn[0], meterDecayIn[1]);
    drawMeter (g, juce::Rectangle<float> (872.0f, 436.0f, 128.0f, 150.0f), false,
               meterDecayOut[0], meterDecayOut[1]);

    const juce::String bullet = " " + juce::String::charToString ((juce::juce_wchar) 0x2022) + " ";
    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    const int sr = (int) processor.getSampleRate();
    g.drawText ("SAMPLE RATE " + juce::String (sr / 1000) + "kHz" + bullet + "STEREO",
                38, getHeight() - 26, 340, 14, juce::Justification::centredLeft);
    g.drawText ("NuDouble v1.0.0" + bullet + "by Nu Legacy",
                getWidth() - 378, getHeight() - 26, 340, 14, juce::Justification::centredRight);

    drawScrew (g, 33.0f, 89.0f, ! bypass);
    drawScrew (g, (float) getWidth() - 33.0f, 89.0f, ! bypass);
    drawScrew (g, 33.0f, (float) getHeight() - 44.0f, ! bypass);
    drawScrew (g, (float) getWidth() - 33.0f, (float) getHeight() - 44.0f, ! bypass);
}
