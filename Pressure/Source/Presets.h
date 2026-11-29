#pragma once
#include <array>

namespace comp
{
struct Preset
{
    const char* name;
    const char* group;
    int style;   // 0 Clean, 1 Glue, 2 Vintage
    float threshold, ratio, knee, attack, release, lookahead, hpf, mix, makeup, autoGain;
};

inline const std::array<Preset, 12>& presets()
{
    static const std::array<Preset, 12> p {{
        //  name                  group      style thresh ratio knee attack release look hpf   mix   makeup auto
        { "Vocal Leveler",        "VOCALS",   0,  -24.f,  3.5f,  8.f,  8.f,  120.f, 2.f, 100.f, 1.0f,  2.f, 0.f },
        { "Smooth Vocal",         "VOCALS",   2,  -20.f,  3.0f, 10.f, 15.f,  200.f, 0.f,  80.f, 1.0f,  3.f, 0.f },
        { "Radio Vocal",          "VOCALS",   0,  -30.f,  6.0f,  4.f,  3.f,   80.f, 2.f, 150.f, 1.0f,  6.f, 0.f },

        { "Drum Bus Glue",        "DRUMS",    1,  -16.f,  2.5f,  6.f, 25.f,   90.f, 0.f,  60.f, 1.0f,  2.f, 0.f },
        { "Punchy Drums",         "DRUMS",    0,  -18.f,  4.0f,  3.f, 30.f,  100.f, 1.f,  80.f, 1.0f,  3.f, 0.f },
        { "Smashed Room",         "DRUMS",    0,  -34.f, 10.0f,  2.f,  1.f,  120.f, 1.f, 100.f, 0.4f,  8.f, 0.f },

        { "Bass Control",         "BASS",     2,  -20.f,  4.0f,  6.f, 20.f,  150.f, 0.f,  30.f, 1.0f,  3.f, 0.f },
        { "Tight Bass",           "BASS",     0,  -22.f,  5.0f,  2.f,  5.f,   60.f, 2.f,  40.f, 1.0f,  4.f, 0.f },

        { "Mix Bus Glue",         "MIX",      1,  -14.f,  2.0f, 10.f, 30.f,  200.f, 0.f,  90.f, 1.0f,  1.f, 0.f },
        { "Gentle Master",        "MIX",      0,  -12.f,  1.8f, 12.f, 40.f,  250.f, 3.f,  60.f, 1.0f,  0.f, 1.f },
        { "Parallel Squash",      "MIX",      2,  -36.f, 12.0f,  4.f,  2.f,  150.f, 1.f, 100.f, 0.35f, 6.f, 0.f },
        { "Pumping Sidechain-ish","MIX",      0,  -26.f,  8.0f,  0.f,  0.5f, 400.f, 0.f, 120.f, 1.0f,  5.f, 0.f },
    }};
    return p;
}
} // namespace comp
