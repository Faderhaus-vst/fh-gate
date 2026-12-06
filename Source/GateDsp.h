#pragma once

#include "DynCore.h"

/**
    DSP von FH Gate: Gate ohne Latenz, Kanäle gekoppelt.

      Pegel     = lauteste Kanal-Spitze
      Aufgehen  = sobald der Pegel den Threshold erreicht
      Zugehen   = erst wenn der Pegel Hold lang durchgehend unter Threshold - Hysterese lag
                  (mindestens 10 ms, damit tiefe Töne nicht bei jedem Nulldurchgang "flattern")
      Verstärkung:
        auf -> linear in der Amplitude von der Range auf 1 in Attack-Zeit (kein Klick)
        zu  -> gleichmäßig in dB von 0 dB auf die Range in Release-Zeit (natürliches Ausklingen);
               bei Range -80 dB (= ganz zu) bis -80 dB, danach exakt 0

    Look-ahead (an/aus): das Audio läuft 5 ms verzögert, die Erkennung sieht es vorher - das Gate ist bei einem
    Einsatz schon offen, Anschläge werden nicht angeschnitten. Latenz dann 5 ms (getLatencySamples), Hold verlängert
    sich um dieselben 5 ms, damit das Ende nicht früher abgeschnitten wird.
    Flip: umgekehrt - laute Stellen werden auf die Range abgesenkt, leise gehen durch (Verstärkung 1 + Range - g),
    beim Umschalten über 20 ms überblendet.

    Offen ist der Ausgang bitgenau der (ggf. verzögerte) Eingang. Die Range wird über 50 ms geglättet.
*/
class GateDsp
{
public:
    struct Settings
    {
        float thresholdDb = -40.0f;
        float attackMs = 1.0f;
        float holdMs = 30.0f;
        float releaseMs = 150.0f;
        float rangeDb = -80.0f;      // <= -80 = ganz zu
        float hysteresisDb = 4.0f;
        bool lookahead = false;
        bool flip = false;
    };

    static constexpr float minRangeDb = -80.0f;
    static constexpr float minHoldMs = 10.0f;
    static constexpr double lookaheadMs = 5.0;

    /** Latenz für eine Look-ahead-Einstellung. */
    int latencyFor (bool lookahead) const noexcept { return lookahead ? lookaheadSamples : 0; }
    int getLatencySamples() const noexcept         { return latencyFor (lookaheadOn); }

    static float rangeGain (float rangeDb) noexcept
    {
        return rangeDb <= minRangeDb ? 0.0f : juce::Decibels::decibelsToGain (rangeDb, -1000.0f);
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>&, const Settings&);

    bool isOpen() const noexcept    { return open; }          // für Tests
    float getGain() const noexcept  { return (float) gain; }

    dyn::Meter meter;   // reduction = Absenkung in dB (positiv, bis 80)

private:
    double sampleRate = 44100.0;
    bool first = true, open = false;
    int belowCount = 0;
    double gain = 0.0;
    juce::SmoothedValue<float> floorGain, flipAmount;

    int lookaheadSamples = 0, writePos = 0;
    bool lookaheadOn = false;
    std::vector<float> delay[2];
};
