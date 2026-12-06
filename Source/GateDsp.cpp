#include "GateDsp.h"

void GateDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    floorGain.reset (sr, 0.05);
    flipAmount.reset (sr, 0.02);
    lookaheadSamples = (int) std::lround (lookaheadMs * 0.001 * sr);
    for (auto& d : delay)
        d.assign ((size_t) lookaheadSamples + 1, 0.0f);
    reset();
}

void GateDsp::reset()
{
    open = false;
    belowCount = 0;
    gain = 0.0;
    writePos = 0;
    for (auto& d : delay)
        std::fill (d.begin(), d.end(), 0.0f);
    first = true;
}

void GateDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    if (numChannels <= 0 || n <= 0)
        return;

    const float floorTarget = rangeGain (s.rangeDb);
    const float flipTarget = s.flip ? 1.0f : 0.0f;
    if (first)
    {
        floorGain.setCurrentAndTargetValue (floorTarget);
        flipAmount.setCurrentAndTargetValue (flipTarget);
        gain = floorTarget;
        first = false;
    }
    floorGain.setTargetValue (floorTarget);
    flipAmount.setTargetValue (flipTarget);
    lookaheadOn = s.lookahead;
    const int ring = lookaheadSamples + 1;

    const float openLevel = juce::Decibels::decibelsToGain (s.thresholdDb);
    const float closeLevel = juce::Decibels::decibelsToGain (s.thresholdDb - juce::jmax (0.0f, s.hysteresisDb));
    const int holdSamples = (int) std::lround (juce::jmax (minHoldMs, s.holdMs) * 0.001 * sampleRate) + latencyFor (s.lookahead);
    const double attackStep = 1.0 / juce::jmax (1.0, s.attackMs * 0.001 * sampleRate);
    // Release: pro Sample derselbe dB-Schritt, von 0 dB bis zur Range (bzw. -80 dB) in Release-Zeit
    const double releaseDbSpan = -juce::jmax (minRangeDb, juce::jmin (-0.1f, s.rangeDb));
    const double releaseFactor = std::pow (10.0, -releaseDbSpan / 20.0 / juce::jmax (1.0, s.releaseMs * 0.001 * sampleRate));

    auto* l = buffer.getWritePointer (0);
    auto* r = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;
    float inMax = 0.0f, outMax = 0.0f, grMax = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float x = juce::jmax (std::abs (l[i]), r != nullptr ? std::abs (r[i]) : 0.0f);
        inMax = juce::jmax (inMax, x);
        const double fl = floorGain.getNextValue();

        if (x >= openLevel)
        {
            open = true;
            belowCount = 0;
        }
        else if (open)
        {
            if (x >= closeLevel)
                belowCount = 0;
            else if (++belowCount >= holdSamples)
                open = false;
        }

        if (open)
        {
            // linear in der Amplitude: von der Range auf 1 in Attack-Zeit
            gain = juce::jmin (1.0, gain + attackStep * (1.0 - fl));
        }
        else if (gain > fl)
        {
            gain *= releaseFactor;
            if (gain < fl || gain < 1.0e-4)   // unter -80 dB: ganz auf die Range
                gain = fl;
        }
        else
        {
            gain = fl;   // folgt einer geänderten Range
        }

        // Look-ahead: Audio aus der Verzögerung (die Erkennung oben hat das unverzögerte Signal gesehen)
        delay[0][(size_t) writePos] = l[i];
        if (r != nullptr)
            delay[1][(size_t) writePos] = r[i];
        if (lookaheadOn)
        {
            const int readPos = (writePos + 1) % ring;   // genau lookaheadSamples alt
            l[i] = delay[0][(size_t) readPos];
            if (r != nullptr)
                r[i] = delay[1][(size_t) readPos];
        }
        writePos = (writePos + 1) % ring;

        const float f = flipAmount.getNextValue();
        float g = (float) gain;
        if (f > 0.0f)
            g += f * ((float) (1.0 + fl) - 2.0f * g);   // Flip: 1 + Range - g
        if (g != 1.0f)
        {
            l[i] *= g;
            if (r != nullptr)
                r[i] *= g;
        }
        outMax = juce::jmax (outMax, juce::jmax (std::abs (l[i]), r != nullptr ? std::abs (r[i]) : 0.0f));
        grMax = juce::jmax (grMax, g > 1.0e-4f ? -20.0f * std::log10 (g) : 80.0f);
    }

    dyn::Meter::raise (meter.input, inMax);
    dyn::Meter::raise (meter.output, outMax);
    dyn::Meter::raise (meter.reduction, grMax);
}
