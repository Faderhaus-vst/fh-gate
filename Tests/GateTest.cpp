// Messprogramm für FH Gate - läuft im Release-CI, Release nur wenn alles grün ist.
#include "GateDsp.h"
#include "PbTest.h"
#include <memory>

using namespace pbtest;

namespace
{
    constexpr double sr = 48000.0;

    std::unique_ptr<GateDsp> make()
    {
        auto d = std::make_unique<GateDsp>();
        d->prepare (sr, 512, 2);
        return d;
    }

    /** Ton, dessen Pegel abschnittsweise wechselt: { bis Sekunde, Pegel dB } ... */
    Buffer toneSections (double hz, std::initializer_list<std::pair<double, float>> sections)
    {
        double total = 0.0;
        for (auto& s : sections)
            total = juce::jmax (total, s.first);
        auto b = sine (hz, total, sr, 1.0f);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            float db = -200.0f;
            for (auto& s : sections)
                if (t < s.first) { db = s.second; break; }
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, b.getSample (ch, i) * juce::Decibels::decibelsToGain (db, -200.0f));
        }
        return b;
    }

    std::vector<float> gainTrace (GateDsp& d, Buffer& x, const GateDsp::Settings& s, int hop)
    {
        std::vector<float> out;
        Buffer block (2, hop);
        for (int start = 0; start + hop <= x.getNumSamples(); start += hop)
        {
            for (int ch = 0; ch < 2; ++ch)
                block.copyFrom (ch, 0, x, ch, start, hop);
            d.process (block, s);
            for (int ch = 0; ch < 2; ++ch)
                x.copyFrom (ch, start, block, ch, 0, hop);
            out.push_back (d.getGain());
        }
        return out;
    }
}

int main()
{
    Report r ("FH Gate");

    // Auf / zu und Range
    {
        GateDsp::Settings s;
        s.thresholdDb = -40.0f;
        auto d = make();
        auto x = sine (1000.0, 1.0, sr, juce::Decibels::decibelsToGain (-30.0f));
        const auto original = x;
        d->process (x, s);
        float diff = 0.0f;
        for (int i = 24000; i < 48000; ++i)
            diff = juce::jmax (diff, std::abs (x.getSample (0, i) - original.getSample (0, i)));
        r.check (d->isOpen() && diff == 0.0f, "über Threshold: offen, Ausgang bitgenau (Latenz 0)");

        auto d2 = make();
        auto y = sine (1000.0, 1.0, sr, juce::Decibels::decibelsToGain (-50.0f));
        d2->process (y, s);
        r.check (! d2->isOpen() && peak (y) == 0.0f, "unter Threshold, Range -80 dB: ganz zu (exakt 0)");

        s.rangeDb = -20.0f;
        auto d3 = make();
        auto z = sine (1000.0, 1.0, sr, juce::Decibels::decibelsToGain (-50.0f));
        d3->process (z, s);
        const float got = peakDb (z, 24000, 12000);
        r.check (near (got, -70.0f, 0.05f), "Range -20 dB: zu = -20 dB leiser (" + fmt (got) + " dB, soll -70)");
    }

    // Attack 5 ms (linear auf), Hold 50 ms, Release 200 ms (0 -> -80 dB gleichmäßig)
    {
        GateDsp::Settings s;
        s.thresholdDb = -40.0f;
        s.attackMs = 5.0f;
        s.holdMs = 50.0f;
        s.releaseMs = 200.0f;
        const int hop = 4;
        auto d = make();
        auto x = toneSections (1000.0, { { 0.5, -60.0f }, { 1.0, -20.0f }, { 2.0, -60.0f } });
        const auto g = gainTrace (*d, x, s, hop);
        const auto msOf = [&] (int k) { return k * hop * 1000.0 / sr; };

        int full = -1;
        for (int k = (int) (0.5 * sr) / hop; k < (int) g.size(); ++k)
            if (g[(size_t) k] >= 1.0f) { full = k; break; }
        const double attack = msOf (full) - 500.0;
        r.check (std::abs (attack - 5.0) < 0.2, "Attack 5 ms: ganz offen nach " + fmt ((float) attack, 2) + " ms");

        int startClose = -1, minus40 = -1, closed = -1;
        for (int k = (int) (1.0 * sr) / hop; k < (int) g.size(); ++k)
        {
            if (startClose < 0 && g[(size_t) k] < 1.0f) startClose = k;
            if (minus40 < 0 && g[(size_t) k] <= 0.01f) minus40 = k;
            if (closed < 0 && g[(size_t) k] == 0.0f) { closed = k; break; }
        }
        const double hold = msOf (startClose) - 1000.0;
        const double half = msOf (minus40) - msOf (startClose), all = msOf (closed) - msOf (startClose);
        r.check (std::abs (hold - 50.0) < 0.3, "Hold 50 ms: schließt nach " + fmt ((float) hold, 2) + " ms");
        r.check (std::abs (half - 100.0) < 0.5, "Release 200 ms: -40 dB nach " + fmt ((float) half, 1) + " ms (soll 100, gleichmäßig in dB)");
        r.check (std::abs (all - 200.0) < 0.5, "Release 200 ms: ganz zu nach " + fmt ((float) all, 1) + " ms");
    }

    // Hysterese: zwischen Zu- und Auf-Schwelle bleibt der Zustand
    {
        GateDsp::Settings s;
        s.thresholdDb = -40.0f;
        s.hysteresisDb = 6.0f;
        auto d = make();
        auto x = toneSections (1000.0, { { 0.5, -30.0f }, { 1.5, -43.0f } });
        d->process (x, s);
        r.check (d->isOpen(), "Hysterese 6 dB: offen geblieben bei -43 dB (zu erst unter -46)");

        auto d2 = make();
        auto y = toneSections (1000.0, { { 1.0, -43.0f } });
        d2->process (y, s);
        r.check (! d2->isOpen(), "Hysterese 6 dB: zu geblieben bei -43 dB (auf erst ab -40)");
    }

    // tiefer Ton 50 Hz über der Schwelle: kein Flattern bei den Nulldurchgängen
    {
        GateDsp::Settings s;
        s.thresholdDb = -30.0f;
        s.holdMs = 10.0f;
        s.hysteresisDb = 0.0f;
        auto d = make();
        auto x = sine (50.0, 2.0, sr, 0.3f);
        const auto g = gainTrace (*d, x, s, 1);
        float minGain = 1.0f;
        for (size_t k = 4800; k < g.size(); ++k)
            minGain = juce::jmin (minGain, g[k]);
        r.check (minGain == 1.0f, "50 Hz über der Schwelle, Hold 10 ms: bleibt durchgehend offen");
    }

    // Look-ahead: Latenz 5 ms gemeldet = gemessen; beim Einsatz ist das Gate schon offen (nichts angeschnitten)
    {
        GateDsp::Settings s;
        s.thresholdDb = -40.0f;
        s.attackMs = 5.0f;
        s.lookahead = true;
        auto d = make();
        auto x = impulse (4800, 1000);
        x.applyGain (0.5f);
        // Gate ist zu, der Impuls öffnet es mit 5 ms Attack - nach 5 ms Verzögerung ist es ganz offen
        d->process (x, s);
        const int lat = d->getLatencySamples();
        r.check (lat == 240 && d->latencyFor (true) == 240 && d->latencyFor (false) == 0 && indexOfPeak (x) == 1000 + lat
                     && near (x.getSample (0, 1000 + lat), 0.5f, 1.0e-6f),
                 "Look-ahead: Latenz " + juce::String (lat) + " Samples (5 ms) gemessen = gemeldet, Impuls in voller Höhe ("
                     + fmt (x.getSample (0, 1000 + lat), 4) + ")");

        // ohne Look-ahead wird derselbe Impuls vom zugehenden Gate (Attack 5 ms) fast ganz geschluckt
        s.lookahead = false;
        auto d2 = make();
        auto y = impulse (4800, 1000);
        y.applyGain (0.5f);
        d2->process (y, s);
        r.check (std::abs (y.getSample (0, 1000)) < 0.01f, "ohne Look-ahead: Impuls beim Aufgehen angeschnitten (" + fmt (y.getSample (0, 1000), 4) + ")");

        // Hold zählt mit Look-ahead ab dem verzögerten Signal: Ende nicht früher abgeschnitten
        s.lookahead = true;
        s.attackMs = 1.0f;
        s.holdMs = 50.0f;
        auto d3 = make();
        auto z = toneSections (1000.0, { { 0.5, -20.0f }, { 1.0, -60.0f } });
        const auto g = gainTrace (*d3, z, s, 4);
        int closeAt = -1;
        for (int k = (int) (0.5 * sr) / 4; k < (int) g.size(); ++k)
            if (g[(size_t) k] < 1.0f) { closeAt = k; break; }
        const double holdMs = closeAt * 4 * 1000.0 / sr - 500.0 - 5.0;   // relativ zum verzögerten Ende
        r.check (std::abs (holdMs - 50.0) < 0.3, "Look-ahead + Hold 50 ms: schließt " + fmt ((float) holdMs, 2) + " ms nach dem (verzögerten) Ende");
    }

    // Flip: über Threshold wird auf die Range abgesenkt, darunter geht alles durch
    {
        GateDsp::Settings s;
        s.thresholdDb = -40.0f;
        s.rangeDb = -20.0f;
        s.flip = true;
        auto d = make();
        auto x = sine (1000.0, 1.0, sr, juce::Decibels::decibelsToGain (-30.0f));
        d->process (x, s);
        const float loud = peakDb (x, 24000, 12000);

        auto d2 = make();
        auto y = sine (1000.0, 1.0, sr, juce::Decibels::decibelsToGain (-50.0f));
        const auto original = y;
        d2->process (y, s);
        float diff = 0.0f;
        for (int i = 24000; i < 48000; ++i)
            diff = juce::jmax (diff, std::abs (y.getSample (0, i) - original.getSample (0, i)));
        r.check (near (loud, -50.0f, 0.05f), "Flip, Range -20: lauter Ton (-30 dB) wird auf " + fmt (loud) + " dB abgesenkt (soll -50)");
        r.check (diff == 0.0f, "Flip: leiser Ton (-50 dB) geht bitgenau durch");
    }

    // Mono, keine ungültigen Werte, Stille bleibt still
    {
        GateDsp::Settings s;
        auto d = make();
        auto m = sine (1000.0, 1.0, sr, 0.5f, 1);
        d->process (m, s);
        r.check (allFinite (m) && d->isOpen(), "Mono: läuft");

        s.attackMs = 0.1f;
        s.releaseMs = 5.0f;
        s.thresholdDb = -6.0f;
        auto d2 = make();
        auto x = noise (1.0, sr, 1.0f);
        d2->process (x, s);
        r.check (allFinite (x), "lautes Rauschen, schnellste Zeiten: keine ungültigen Werte");
        auto q = silence (1.0, sr);
        d2->process (q, s);
        r.check (peak (q) == 0.0f, "Stille bleibt still");
    }

    return r.finish();
}
