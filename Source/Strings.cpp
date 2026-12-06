// FH Gate: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter (Host und Editor)
        { "param.threshold",  "Threshold",  "Threshold" },
        { "param.attack",     "Attack",     "Attack" },
        { "param.hold",       "Hold",       "Hold" },
        { "param.release",    "Release",    "Release" },
        { "param.range",      "Range",      "Range" },
        { "param.hysteresis", "Hysteresis", "Hysterese" },
        { "param.lookahead",  "Lookahead",  "Look-ahead" },
        { "param.flip",       "Flip",       "Flip" },

        // Anzeige
        { "label.open",  "Open",  "Auf" },
        { "label.close", "Close", "Zu" },
        // Anzeige (gemeinsame HistoryDisplay)
        { "label.legendIn", "In", "Ein" },
        { "label.legendOut", "Out", "Aus" },
        { "label.gainHistory", "Gain history", "Gain-Verlauf" },
        { "label.signal", "Signal", "Signal" },
        { "tip.history", "History: signal after the gate - coloured where the gate is open, grey where it is closed. "
                         "Drag the \"Open\" line; below \"Close\" the gate closes after Hold. Range -80 dB = fully closed.",
                         "Verlauf: Signal nach dem Gate - farbig, wo das Gate offen ist, grau, wo es zu ist. "
                         "Linie \"Auf\" zum Ziehen; unter \"Zu\" schließt das Gate nach Hold. Range -80 dB = ganz zu." },

        // Preset-Kategorie (nicht im Kit)
        { "Spuren", "Tracks", "Spuren" },

        // Werks-Presets (Schlüssel = bisheriger deutscher Name)
        { "Kick trocken",                "Dry Kick",                 "Kick trocken" },
        { "Snare ohne Hi-Hat",           "Snare without Hi-Hat",     "Snare ohne Hi-Hat" },
        { "Toms freistellen",            "Isolate Toms",             "Toms freistellen" },
        { "Gesang: Pausen sanft leiser", "Vocals: Softer Pauses",    "Gesang: Pausen sanft leiser" },
        { "Sprache ohne Raum",           "Speech without Room",      "Sprache ohne Raum" },
        { "Gitarre ohne Brummen",        "Guitar without Hum",       "Gitarre ohne Brummen" },
        { "Bass sauber",                 "Clean Bass",               "Bass sauber" },
        { "Zerhackt",                    "Chopped",                  "Zerhackt" },
        { "Nur der Ausklang",            "Only the Tail",            "Nur der Ausklang" },
    };
    return table;
}
