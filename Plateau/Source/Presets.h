#pragma once
#include <array>
namespace lvl
{
struct Preset { const char* name; const char* group; float mn, mx, floor, strength, boost, look, hold, release, hpf, lpf, mix, out; };
inline const std::array<Preset, 10>& presets()
{
    static const std::array<Preset, 10> p {{
        // name                group     min    max   floor  str   boost look hold  rel   hpf   lpf    mix  out
        { "Kick - Even",       "DRUMS", -14.f, -10.5f, -45.f, 1.0f, 18.f, 10.f, 120.f, 150.f,  20.f,  3000.f, 1.0f, 0.f },
        { "Kick - Dead Flat",  "DRUMS", -12.f, -11.f,  -45.f, 1.0f, 24.f, 10.f, 120.f, 150.f,  20.f,  3000.f, 1.0f, 0.f },
        { "Snare - Even",      "DRUMS", -12.f,  -9.f,  -40.f, 1.0f, 18.f,  6.f, 110.f, 120.f, 120.f, 20000.f, 1.0f, 0.f },
        { "Ghost Note Lift",   "DRUMS", -26.f,  -8.f,  -42.f, 0.8f, 14.f,  6.f,  90.f, 100.f, 120.f, 20000.f, 1.0f, 0.f },
        { "Toms - Even",       "DRUMS", -14.f, -10.f,  -42.f, 1.0f, 18.f,  9.f, 250.f, 250.f,  60.f, 20000.f, 1.0f, 0.f },
        { "Percussion Evener", "DRUMS", -20.f, -14.f,  -48.f, 1.0f, 18.f,  4.f,  60.f,  80.f, 200.f, 20000.f, 1.0f, 0.f },
        { "Hi-hat Tamer",      "DRUMS", -30.f, -20.f,  -45.f, 1.0f, 12.f,  3.f,  40.f,  60.f, 500.f, 20000.f, 1.0f, 0.f },
        { "Bass Notes",        "BASS",  -18.f, -12.f,  -45.f, 1.0f, 18.f, 12.f, 250.f, 250.f,  30.f,  2000.f, 1.0f, 0.f },
        { "Vocal Phrases",     "VOCALS",-22.f, -14.f,  -50.f, 0.7f, 14.f,  8.f, 300.f, 400.f, 100.f, 20000.f, 1.0f, 0.f },
        { "Gentle Smooth",     "MIX",   -20.f, -12.f,  -45.f, 0.5f, 12.f,  8.f, 120.f, 200.f,  20.f, 20000.f, 1.0f, 0.f },
    }};
    return p;
}
}
