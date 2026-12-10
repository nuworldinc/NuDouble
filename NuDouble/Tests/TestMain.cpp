//==============================================================================
/** NuDouble bench harness (Duke's verification). Instantiates the real
    processor headless and measures, on synthetic signals:
      1. Bypass is bit-exact.
      2. Latency: getLatencySamples() and the measured dry-path delay of
         an impulse (AMOUNT 0) agree — W/2 = 512 samples @ 48 kHz.
      3. DETUNE is a real pitch shift: 1000 Hz sine, TWO DOUBLES, WIDTH
         wide — the left channel carries only the +DETUNE copy beside the
         dry, the right only the -DETUNE copy. FFT (Hann, parabolic peak)
         finds the shifted peaks at +25 / -25 cents and at the +8 cent
         face default.
      4. TIMING is a real delay offset: impulse, DETUNE 0, ONE DOUBLE,
         WIDTH 0 — the copy impulse lands TIMING ms after the dry
         impulse (checked at 10 ms and 30 ms).
      5. AMOUNT blends honestly: copy-only energy (processed minus the
         AMOUNT-0 render) at 50% is half that at 100%; AMOUNT 0 output
         RMS equals the input RMS (delay-aligned).
      6. WIDTH: side/mid energy on mono noise — WIDTH 0 gives ~zero side
         energy (copies collapsed to centre); WIDTH Wide gives real side
         energy. Plus the narrow-width comb check: at WIDTH 0, DETUNE 0,
         TIMING 18 ms the mono sum shows the classic comb notch at
         (9.5)/0.018 = 527.8 Hz vs the peak at 500 Hz (phasey hollowing,
         measured and reported, not hidden).
      7. ONE vs TWO DOUBLES: ONE puts copy energy on the right only
         (single copy panned per WIDTH); TWO puts it on both sides.
      8. DOUBLE ON off = the plain delayed dry voice (bit-equal to the
         AMOUNT 0 render).
      9. OUTPUT trim +6 dB applies after the blend.
     10. Stability soak: silence + full-scale noise, finite & bounded.
    Exit code 0 = all pass. Prints one line per check with numbers.
    NOTE: parameters are set BEFORE prepareToPlay so the processor's
    smoothed values start exactly on the stated settings.
*/
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    int failures = 0;
    void check (bool ok, const juce::String& name, const juce::String& detail = {})
    {
        std::printf ("%s  %s%s%s\n", ok ? "PASS" : "FAIL", name.toRawUTF8(),
                     detail.isEmpty() ? "" : "  -- ", detail.toRawUTF8());
        std::fflush (stdout);
        if (! ok) ++failures;
    }

    constexpr double SR = 48000.0;

    struct Settings
    {
        float amount = 65.0f, detune = 8.0f, timing = 18.0f, width = 100.0f, output = 0.0f;
        int mode = 1; bool on = true, bypass = false;
    };

    std::unique_ptr<NuDoubleProcessor> makeProc (const Settings& s)
    {
        auto p = std::make_unique<NuDoubleProcessor>();
        p->amountParam->store (s.amount);
        p->detuneParam->store (s.detune);
        p->timingParam->store (s.timing);
        p->widthParam->store (s.width);
        p->outputParam->store (s.output);
        p->modeParam->store ((float) s.mode);
        p->doubleOnParam->store (s.on ? 1.0f : 0.0f);
        p->bypassParam->store (s.bypass ? 1.0f : 0.0f);
        p->setPlayConfigDetails (2, 2, SR, 512);
        p->prepareToPlay (SR, 512);
        return p;
    }

    // Render an input (interleaved per-channel vectors) through the proc.
    std::vector<std::array<float, 2>> render (NuDoubleProcessor& p,
                                              const std::vector<std::array<float, 2>>& in)
    {
        std::vector<std::array<float, 2>> out (in.size());
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        size_t pos = 0;
        while (pos < in.size())
        {
            int n = (int) juce::jmin ((size_t) 512, in.size() - pos);
            buf.setSize (2, n, false, false, true);
            for (int i = 0; i < n; ++i)
            {
                buf.setSample (0, i, in[pos + (size_t) i][0]);
                buf.setSample (1, i, in[pos + (size_t) i][1]);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < n; ++i)
                out[pos + (size_t) i] = { buf.getSample (0, i), buf.getSample (1, i) };
            pos += (size_t) n;
        }
        return out;
    }

    std::vector<std::array<float, 2>> sineIn (double seconds, double freq, float amp)
    {
        int total = (int) (seconds * SR);
        std::vector<std::array<float, 2>> in ((size_t) total);
        double phase = 0.0;
        for (int i = 0; i < total; ++i)
        {
            phase += 2.0 * juce::MathConstants<double>::pi * freq / SR;
            float s = (float) (std::sin (phase) * amp);
            in[(size_t) i] = { s, s };
        }
        return in;
    }

    std::vector<std::array<float, 2>> noiseIn (double seconds, unsigned seed = 42)
    {
        int total = (int) (seconds * SR);
        std::vector<std::array<float, 2>> in ((size_t) total);
        unsigned lcg = seed * 2654435761u + 12345u;
        for (int i = 0; i < total; ++i)
        {
            lcg = lcg * 1664525u + 1013904223u;
            float s = (float) ((double) (lcg >> 8) / 16777216.0 * 2.0 - 1.0) * 0.5f;
            in[(size_t) i] = { s, s };
        }
        return in;
    }

    double rmsOf (const std::vector<std::array<float, 2>>& x, int ch, double fromSec, double toSec)
    {
        int a = (int) (fromSec * SR), b = juce::jmin ((int) (toSec * SR), (int) x.size());
        double acc = 0.0; int cnt = 0;
        for (int i = a; i < b; ++i) { acc += (double) x[(size_t) i][(size_t) ch] * x[(size_t) i][(size_t) ch]; ++cnt; }
        return cnt ? std::sqrt (acc / cnt) : 0.0;
    }

    // Hann-windowed DFT magnitude at one frequency over a segment.
    double dftMag (const std::vector<std::array<float, 2>>& x, int ch,
                   int start, int len, double freq)
    {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < len; ++i)
        {
            double w = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (len - 1));
            double ph = 2.0 * juce::MathConstants<double>::pi * freq * i / SR;
            double s = x[(size_t) (start + i)][(size_t) ch] * w;
            re += s * std::cos (ph);
            im -= s * std::sin (ph);
        }
        return std::sqrt (re * re + im * im);
    }

    // Peak frequency near `centre` (scan +-range Hz in 0.25 Hz steps,
    // parabolic interpolation on log magnitude).
    double findPeakFreq (const std::vector<std::array<float, 2>>& x, int ch,
                         int start, int len, double centre, double range)
    {
        double bestF = centre, bestM = -1.0;
        std::vector<double> freqs, mags;
        for (double f = centre - range; f <= centre + range; f += 0.25)
        {
            double m = dftMag (x, ch, start, len, f);
            freqs.push_back (f); mags.push_back (m);
            if (m > bestM) { bestM = m; bestF = f; }
        }
        // Parabolic refinement around the best bin.
        for (size_t k = 1; k + 1 < mags.size(); ++k)
        {
            if (freqs[k] == bestF && mags[k] > 0.0)
            {
                double a = std::log (mags[k - 1]), b = std::log (mags[k]), c = std::log (mags[k + 1]);
                double denom = a - 2.0 * b + c;
                if (std::abs (denom) > 1.0e-12)
                    bestF += 0.25 * 0.5 * (a - c) / denom;
                break;
            }
        }
        return bestF;
    }

    juce::String f1 (double v) { return juce::String (v, 1); }
    juce::String f2 (double v) { return juce::String (v, 2); }
    juce::String f3 (double v) { return juce::String (v, 3); }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    // 1. Bypass bit-exact -----------------------------------------------------
    {
        Settings s; s.bypass = true;
        auto p = makeProc (s);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        juce::Random rng (7);
        bool exact = true;
        for (int blk = 0; blk < 20 && exact; ++blk)
        {
            std::vector<float> in0 (512), in1 (512);
            for (int i = 0; i < 512; ++i)
            {
                in0[(size_t) i] = rng.nextFloat() * 2.0f - 1.0f;
                in1[(size_t) i] = rng.nextFloat() * 2.0f - 1.0f;
                buf.setSample (0, i, in0[(size_t) i]);
                buf.setSample (1, i, in1[(size_t) i]);
            }
            p->processBlock (buf, midi);
            for (int i = 0; i < 512; ++i)
                if (buf.getSample (0, i) != in0[(size_t) i] || buf.getSample (1, i) != in1[(size_t) i])
                    exact = false;
        }
        check (exact, "1. Bypass bit-exact (20 blocks random stereo, sample-identical)");
    }

    // 2. Latency ---------------------------------------------------------------
    {
        Settings s; s.amount = 0.0f;
        auto p = makeProc (s);
        const int reported = p->getLatencySamples();
        std::vector<std::array<float, 2>> in ((size_t) (1.0 * SR), { 0.0f, 0.0f });
        in[4800] = { 1.0f, 1.0f };
        auto out = render (*p, in);
        int first = -1;
        for (int i = 0; i < (int) out.size(); ++i)
            if (out[(size_t) i][0] != 0.0f) { first = i; break; }
        const int measured = first - 4800;
        check (reported == 512 && measured == reported,
               "2. Latency: reported = measured dry-path delay (impulse, AMOUNT 0)",
               "reported " + juce::String (reported) + " samples, measured "
                   + juce::String (measured) + " samples (" + f2 (measured / SR * 1000.0) + " ms @ 48 kHz)");
    }

    // 3. DETUNE is a real pitch shift -------------------------------------------
    {
        auto runDetune = [] (float cents, double scanRange, double& upHz, double& dnHz) {
            Settings s; s.detune = cents; s.amount = 100.0f; s.timing = 18.0f; s.width = 100.0f; s.mode = 1;
            auto p = makeProc (s);
            auto in = sineIn (4.0, 1000.0, 0.4f);
            auto out = render (*p, in);
            const int start = (int) (1.0 * SR), len = (int) (2.0 * SR);
            // Left channel: dry 1000 Hz + copy A at +cents; right channel:
            // dry + copy B at -cents. The scan window is centred on the
            // expected copy frequency and kept clear of the dry peak
            // (at 8 cents a +/-6 Hz window would swallow the dry peak
            // itself — that was a harness bug, not an engine result).
            upHz = findPeakFreq (out, 0, start, len, 1000.0 * std::pow (2.0, cents / 1200.0), scanRange);
            dnHz = findPeakFreq (out, 1, start, len, 1000.0 * std::pow (2.0, -cents / 1200.0), scanRange);
        };
        double up, dn;
        runDetune (25.0f, 6.0, up, dn);
        const double expUp = 1000.0 * std::pow (2.0, 25.0 / 1200.0);
        const double expDn = 1000.0 * std::pow (2.0, -25.0 / 1200.0);
        check (std::abs (up - expUp) < 3.0 && std::abs (dn - expDn) < 3.0,
               "3a. DETUNE 25 cents: copies measure at +25 / -25 cents (FFT peak)",
               "up " + f2 (up) + " Hz (expect " + f2 (expUp) + "), down " + f2 (dn)
                   + " Hz (expect " + f2 (expDn) + ")");
        runDetune (8.0f, 3.0, up, dn);
        const double expUp8 = 1000.0 * std::pow (2.0, 8.0 / 1200.0);
        const double expDn8 = 1000.0 * std::pow (2.0, -8.0 / 1200.0);
        check (std::abs (up - expUp8) < 1.5 && std::abs (dn - expDn8) < 1.5,
               "3b. DETUNE +8 cents (face default): copies measure at +/-8 cents",
               "up " + f2 (up) + " Hz (expect " + f2 (expUp8) + "), down " + f2 (dn)
                   + " Hz (expect " + f2 (expDn8) + ")");
    }

    // 4. TIMING is a real delay offset -------------------------------------------
    for (float tMs : { 10.0f, 30.0f })
    {
        Settings s; s.detune = 0.0f; s.amount = 100.0f; s.timing = tMs; s.width = 0.0f; s.mode = 0;
        auto p = makeProc (s);
        std::vector<std::array<float, 2>> in ((size_t) (1.0 * SR), { 0.0f, 0.0f });
        in[4800] = { 1.0f, 1.0f };
        auto out = render (*p, in);
        // Dry impulse at 4800 + latency; find the copy impulse after it.
        const int dryAt = 4800 + p->getLatencySamples();
        int copyAt = -1; float copyAmp = 0.0f;
        for (int i = dryAt + 24; i < (int) out.size(); ++i)
            if (std::abs (out[(size_t) i][0]) > copyAmp) { copyAmp = std::abs (out[(size_t) i][0]); copyAt = i; }
        const double measuredMs = copyAt >= 0 ? (copyAt - dryAt) / SR * 1000.0 : -1.0;
        check (copyAt >= 0 && std::abs (measuredMs - tMs) < 0.5,
               "4. TIMING " + juce::String ((int) tMs) + " ms: copy impulse lands TIMING after dry impulse",
               "measured " + f2 (measuredMs) + " ms (copy amp " + f2 (copyAmp) + ")");
    }

    // 5. AMOUNT blend --------------------------------------------------------------
    {
        auto in = sineIn (2.0, 300.0, 0.4f);
        Settings s0; s0.amount = 0.0f;
        auto p0 = makeProc (s0);
        auto out0 = render (*p0, in);
        Settings s50; s50.amount = 50.0f;
        auto p50 = makeProc (s50);
        auto out50 = render (*p50, in);
        Settings s100; s100.amount = 100.0f;
        auto p100 = makeProc (s100);
        auto out100 = render (*p100, in);
        auto diffRms = [&] (const std::vector<std::array<float, 2>>& a) {
            double acc = 0.0; int cnt = 0;
            for (int i = (int) (1.0 * SR); i < (int) (2.0 * SR); ++i)
                for (int ch = 0; ch < 2; ++ch)
                {
                    double d = (double) a[(size_t) i][(size_t) ch] - out0[(size_t) i][(size_t) ch];
                    acc += d * d; ++cnt;
                }
            return std::sqrt (acc / cnt);
        };
        const double d50 = diffRms (out50), d100 = diffRms (out100);
        const double ratio = d100 > 0.0 ? d50 / d100 : 0.0;
        // AMOUNT 0: output RMS (delay-aligned window) equals input RMS.
        const double inRms = rmsOf (in, 0, 0.5, 1.5);
        const double out0Rms = rmsOf (out0, 0, 0.5 + 512.0 / SR, 1.5 + 512.0 / SR);
        check (std::abs (ratio - 0.5) < 0.06 && std::abs (out0Rms / inRms - 1.0) < 0.02,
               "5. AMOUNT: copy energy at 50% is half of 100%; AMOUNT 0 = dry level",
               "copy RMS 50% " + f3 (d50) + ", 100% " + f3 (d100) + ", ratio " + f3 (ratio)
                   + "; AMOUNT-0 out/in RMS " + f3 (out0Rms / inRms));
    }

    // 6. WIDTH -----------------------------------------------------------------------
    {
        auto in = noiseIn (2.0);
        auto sideMid = [&] (float width) {
            Settings s; s.width = width; s.detune = 12.0f; s.amount = 100.0f; s.mode = 1;
            auto p = makeProc (s);
            auto out = render (*p, in);
            double side = 0.0, mid = 0.0; int cnt = 0;
            for (int i = (int) (1.0 * SR); i < (int) (2.0 * SR); ++i)
            {
                double sd = 0.5 * (out[(size_t) i][0] - out[(size_t) i][1]);
                double md = 0.5 * (out[(size_t) i][0] + out[(size_t) i][1]);
                side += sd * sd; mid += md * md; ++cnt;
            }
            return std::sqrt (side / cnt) / std::sqrt (mid / cnt);
        };
        const double sm0 = sideMid (0.0f), sm100 = sideMid (100.0f);
        check (sm0 < 0.01 && sm100 > 0.15,
               "6a. WIDTH: 0 collapses copies to centre (side/mid ~0); Wide gives real side energy",
               "side/mid @0 " + f3 (sm0) + ", @Wide " + f3 (sm100));

        // Narrow-width comb (phasey hollowing), measured honestly and
        // deterministically with sines (a noise-DFT version read only
        // -5.7 dB because per-bin noise magnitudes swamp the comb):
        // a pure delayed copy (DETUNE 0) summed in mono at TIMING 18 ms
        // peaks at 500 Hz (= 9/T) and notches at 527.8 Hz (= 9.5/T).
        // Theory for the measured gains: |1 + 0.707 e^-i2pi fT| gives
        // 1.707 at the peak and 0.293 at the notch, i.e. -15.3 dB.
        auto sineMonoRms = [] (double freq) {
            Settings s; s.detune = 0.0f; s.amount = 100.0f; s.timing = 18.0f; s.width = 0.0f; s.mode = 0;
            auto p = makeProc (s);
            auto in = sineIn (2.0, freq, 0.4f);
            auto out = render (*p, in);
            double acc = 0.0; int cnt = 0;
            for (int i = (int) (1.0 * SR); i < (int) (2.0 * SR); ++i)
            {
                double m = 0.5 * (out[(size_t) i][0] + out[(size_t) i][1]);
                acc += m * m; ++cnt;
            }
            return std::sqrt (acc / cnt);
        };
        const double mPeak = sineMonoRms (500.0);
        const double mNotch = sineMonoRms (527.78);
        const double depthDb = juce::Decibels::gainToDecibels (mNotch / juce::jmax (mPeak, 1.0e-9), -120.0);
        check (depthDb < -6.0,
               "6b. Narrow WIDTH comb: mono sum notches at 527.8 Hz vs 500 Hz peak (TIMING 18 ms)",
               "notch depth " + f1 (depthDb) + " dB — phasey hollowing at narrow width is REAL and documented");
    }

    // 7. ONE vs TWO DOUBLES -------------------------------------------------------------
    {
        auto in = sineIn (2.0, 300.0, 0.4f);
        Settings s0; s0.amount = 0.0f;
        auto p0 = makeProc (s0);
        auto out0 = render (*p0, in);
        auto copyRms = [&] (int mode) {
            Settings s; s.amount = 100.0f; s.detune = 15.0f; s.mode = mode; s.width = 100.0f;
            auto p = makeProc (s);
            auto out = render (*p, in);
            std::array<double, 2> r { 0.0, 0.0 };
            for (int ch = 0; ch < 2; ++ch)
            {
                double acc = 0.0; int cnt = 0;
                for (int i = (int) (1.0 * SR); i < (int) (2.0 * SR); ++i)
                {
                    double d = (double) out[(size_t) i][(size_t) ch] - out0[(size_t) i][(size_t) ch];
                    acc += d * d; ++cnt;
                }
                r[(size_t) ch] = std::sqrt (acc / cnt);
            }
            return r;
        };
        auto one = copyRms (0), two = copyRms (1);
        check (one[0] < 0.004 && one[1] > 0.05 && two[0] > 0.05 && two[1] > 0.05,
               "7. ONE DOUBLE: copy energy right side only; TWO DOUBLES: both sides",
               "one L " + f3 (one[0]) + " R " + f3 (one[1])
                   + "; two L " + f3 (two[0]) + " R " + f3 (two[1]));
    }

    // 8. DOUBLE ON off = plain delayed dry -------------------------------------------------
    {
        auto in = noiseIn (1.0);
        Settings sOff; sOff.on = false; sOff.amount = 100.0f;
        auto pOff = makeProc (sOff);
        auto outOff = render (*pOff, in);
        Settings s0; s0.amount = 0.0f;
        auto p0 = makeProc (s0);
        auto out0 = render (*p0, in);
        double maxDiff = 0.0;
        for (size_t i = 0; i < in.size(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                maxDiff = juce::jmax (maxDiff, (double) std::abs (outOff[i][(size_t) ch] - out0[i][(size_t) ch]));
        check (maxDiff == 0.0,
               "8. DOUBLE ON off = plain delayed dry voice (bit-equal to AMOUNT 0)",
               "max abs diff " + juce::String (maxDiff, 6));
    }

    // 9. OUTPUT trim ---------------------------------------------------------------------------
    {
        Settings s; s.on = false; s.output = 6.0f;
        auto p = makeProc (s);
        auto in = sineIn (1.5, 300.0, 0.2f);
        auto out = render (*p, in);
        const double ratio = rmsOf (out, 0, 0.5, 1.5) / rmsOf (in, 0, 0.5, 1.5);
        const double db = juce::Decibels::gainToDecibels (ratio, -120.0);
        check (std::abs (db - 6.0) < 0.25,
               "9. OUTPUT trim +6 dB applies after the blend",
               "measured " + f2 ((double) db) + " dB");
    }

    // 10. Stability soak ---------------------------------------------------------------------------
    {
        bool ok = true;
        Settings s; s.amount = 100.0f; s.detune = 25.0f; s.timing = 40.0f;
        auto p = makeProc (s);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        juce::Random rng (3);
        for (int blk = 0; blk < 1000 && ok; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                float smp = blk < 500 ? 0.0f : (rng.nextFloat() * 2.0f - 1.0f);
                buf.setSample (0, i, smp); buf.setSample (1, i, smp);
            }
            p->processBlock (buf, midi);
            for (int i = 0; i < 512; ++i)
                if (! std::isfinite (buf.getSample (0, i)) || std::abs (buf.getSample (0, i)) > 4.0f)
                    ok = false;
        }
        check (ok, "10. Stability soak: 500 blocks silence then 500 full-scale noise (max settings), finite & bounded");
    }

    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PASS" : "FAILURES PRESENT", failures);
    return failures == 0 ? 0 : 1;
}
