#include "PbPlugin.h"
#include "GateDsp.h"
#include "DynDemo.h"

using namespace juce;

/** FH Gate: Threshold, Attack, Hold, Release, Range, Hysterese, Look-ahead (5 ms Latenz, abschaltbar), Flip. */
class GateProcessor : public pb::Processor
{
public:
    GateProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::dbParam ("threshold", "param.threshold", -80.0f, 0.0f, -40.0f));
        layout.add (pb::msParam ("attack", "param.attack", 0.1f, 50.0f, 1.0f));
        layout.add (pb::msParam ("hold", "param.hold", 10.0f, 500.0f, 30.0f));
        layout.add (pb::msParam ("release", "param.release", 5.0f, 2000.0f, 150.0f));
        layout.add (pb::dbParam ("range", "param.range", -80.0f, 0.0f, -80.0f));
        layout.add (pb::dbParam ("hysteresis", "param.hysteresis", 0.0f, 12.0f, 4.0f));
        layout.add (pb::boolParam ("lookahead", "param.lookahead", false));   // hinten angehängt (nach 1.0.0)
        layout.add (pb::boolParam ("flip", "param.flip", false));
        return layout;
    }

    Colour getPluginColour() const override { return Colour (0xff4cc9a6); }   // Schema §4: Gate

    StringArray getEditorParameters() const override
    {
        return { "threshold", "attack", "hold", "release", "range", "hysteresis", "lookahead", "flip" };
    }
    Point<int> getEditorSize() const override { return { 840, 340 }; }

    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (Threshold -40, Attack 1, Hold 30, Release 150, Range -80, Hysterese 4, Look-ahead aus, Flip aus).
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Drums", "Kick trocken",                { { "threshold", -30 }, { "attack", 0.3f }, { "hold", 40 },  { "release", 80 },  { "range", -40 }, { "lookahead", 1 } } },
            { "Drums", "Snare ohne Hi-Hat",           { { "threshold", -24 }, { "attack", 0.2f }, { "hold", 60 },  { "release", 120 }, { "range", -60 }, { "hysteresis", 6 }, { "lookahead", 1 } } },
            { "Drums", "Toms freistellen",            { { "threshold", -28 }, { "attack", 0.5f }, { "hold", 120 }, { "release", 300 }, { "range", -50 }, { "hysteresis", 6 }, { "lookahead", 1 } } },
            { "Drums", "Gated Room",                  { { "threshold", -26 }, { "attack", 0.1f }, { "hold", 180 }, { "release", 20 },  { "range", -80 } } },

            { "Gesang", "Gesang: Pausen sanft leiser", { { "threshold", -50 }, { "attack", 5 },   { "hold", 80 },  { "release", 400 }, { "range", -12 }, { "hysteresis", 6 } } },
            { "Gesang", "Sprache ohne Raum",          { { "threshold", -42 }, { "attack", 2 },    { "hold", 60 },  { "release", 250 }, { "range", -24 }, { "hysteresis", 5 }, { "lookahead", 1 } } },

            { "Spuren", "Gitarre ohne Brummen",  { { "threshold", -55 }, { "attack", 1 },    { "hold", 50 },  { "release", 200 }, { "range", -40 } } },
            { "Spuren", "Bass sauber",           { { "threshold", -45 }, { "attack", 2 },    { "hold", 40 },  { "release", 120 }, { "range", -30 } } },

            { "Kreativ", "Zerhackt",                  { { "threshold", -24 }, { "attack", 0.1f }, { "hold", 10 },  { "release", 5 } } },
            { "Kreativ", "Nur der Ausklang",          { { "threshold", -30 }, { "attack", 1 },    { "hold", 40 },  { "release", 150 }, { "flip", 1 } } },
        };
    }

    std::unique_ptr<Component> createDisplay() override
    {
        auto d = std::make_unique<pb::HistoryDisplay> ([this] { return dyn::takeFrame (dsp.meter); });
        d->floorDb = -84.0f;
        d->showMeter = false;                  // Soll-Bild: kein GR-Meter, Pegelskala rechts
        d->look = pb::HistoryDisplay::Look::gate;  // 7a: offene Abschnitte pc 8 %, Signal dort pc, sonst weiß 30 %
        d->lines.push_back ({ "label.open", [this] { return param ("threshold"); },
                              [this] (float db) { dyn::setParameter (params, "threshold", db); } });
        d->lines.push_back ({ "label.close", [this] { return param ("threshold") - param ("hysteresis"); }, {}, true });
        pb::setTooltipKey (*d, "tip.history");

        if (dyn::demoRequested())
        {
            auto demo = std::make_unique<GateDsp>();
            demo->prepare (48000.0, 1600, 2);
            const auto s = settings();
            d->fill (dyn::demoFrames ([&] (AudioBuffer<float>& b) { demo->process (b, s); },
                                      [&] { return dyn::takeFrame (demo->meter); }));
        }
        return d;
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
        setDspLatency (dsp.latencyFor (param ("lookahead") > 0.5f));
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, settings());
        setDspLatency (dsp.getLatencySamples());
    }

private:
    GateDsp::Settings settings() const
    {
        GateDsp::Settings s;
        s.thresholdDb = param ("threshold");
        s.attackMs = param ("attack");
        s.holdMs = param ("hold");
        s.releaseMs = param ("release");
        s.rangeDb = param ("range");
        s.hysteresisDb = param ("hysteresis");
        s.lookahead = param ("lookahead") > 0.5f;
        s.flip = param ("flip") > 0.5f;
        return s;
    }

    GateDsp dsp;
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GateProcessor(); }
