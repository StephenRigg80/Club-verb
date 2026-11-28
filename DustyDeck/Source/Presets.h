#pragma once
#include <array>

namespace deck
{
struct Preset
{
    const char* name;
    const char* group;
    int type;   // 0 = Tape, 1 = Tube, 2 = Crunch
    float drive, bias, bass, treble, wobble, hiss, mix, output;
};

inline const std::array<Preset, 15>& presets()
{
    static const std::array<Preset, 15> p {{
        //  name                 group     type drive  bias   bass  treble wobble hiss  mix   out
        { "Warm Bass",           "BASS",    0,  14.f,  0.10f,  2.f,  -3.f, 0.03f, 0.00f, 1.0f,  0.f },
        { "Fat Sub Bass",        "BASS",    1,  20.f,  0.25f,  4.f,  -6.f, 0.00f, 0.00f, 1.0f, -2.f },
        { "Gritty Bass",         "BASS",    2,  18.f,  0.00f,  1.f,  -2.f, 0.00f, 0.00f, 1.0f, -3.f },

        { "Smooth Vocal",        "VOCALS",  0,   8.f,  0.00f,  0.f,   1.5f, 0.08f, 0.05f, 1.0f,  0.f },
        { "Tube Vocal",          "VOCALS",  1,  12.f,  0.20f,  0.5f,  2.f,  0.05f, 0.03f, 0.8f, -1.f },
        { "Lo-Fi Vocal",         "VOCALS",  0,  16.f,  0.10f, -3.f,  -4.f,  0.45f, 0.35f, 1.0f,  0.f },

        { "Snare Crack",         "DRUMS",   2,  16.f,  0.00f, -2.f,   3.f,  0.00f, 0.00f, 0.7f, -2.f },
        { "Tape Snare",          "DRUMS",   0,  18.f,  0.15f,  0.f,   2.f,  0.10f, 0.05f, 1.0f, -1.f },
        { "Kick Punch",          "DRUMS",   1,  15.f,  0.10f,  3.f,   1.f,  0.00f, 0.00f, 1.0f, -2.f },
        { "Drum Bus Glue",       "DRUMS",   0,   8.f,  0.00f,  1.f,   1.f,  0.05f, 0.05f, 0.7f,  0.f },

        { "Mix Bus Warmth",      "MIX",     0,   5.f,  0.00f,  0.5f,  0.5f, 0.03f, 0.00f, 1.0f,  0.f },
        { "Overdriven Guitar",   "MIX",     2,  24.f,  0.10f,  0.f,   1.f,  0.05f, 0.05f, 1.0f, -4.f },
        { "Parallel Crush",      "MIX",     2,  28.f,  0.00f,  0.f,   2.f,  0.00f, 0.00f, 0.3f,  0.f },
        { "Cassette Demo",       "MIX",     0,  14.f,  0.00f, -2.f,  -3.f,  0.60f, 0.50f, 1.0f,  0.f },
        { "Melted Tape",         "MIX",     0,  30.f,  0.30f,  2.f,  -5.f,  1.00f, 0.60f, 1.0f, -4.f },
    }};
    return p;
}
} // namespace deck
