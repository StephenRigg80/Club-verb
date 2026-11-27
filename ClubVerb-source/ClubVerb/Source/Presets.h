#pragma once
#include <array>

namespace clubverb
{
struct Preset
{
    const char* name;
    int type;   // 0 = Room, 1 = Plate, 2 = Spring
    float size, decay, predelay, damping, early, mix;
    float lowcut, lowshelf, midfreq, midgain, midq, highshelf, highcut, output;
};

// grouped by type: rooms, plates, springs
inline const std::array<Preset, 13>& presets()
{
    static const std::array<Preset, 13> p {{
        //  name               type size  decay pre   damp   early mix   lowcut lshelf midHz midG  midQ  hshelf hcut   out
        { "Small Club",         0, 0.55f, 0.9f,  12.f,  4500.f, 0.6f, 0.25f, 120.f, -2.f, 1500.f,  0.f, 0.9f, -3.f, 12000.f,  0.f },
        { "Dive Bar",           0, 0.40f, 0.6f,   6.f,  3000.f, 0.7f, 0.30f, 150.f, -4.f, 1200.f, -2.f, 0.8f, -6.f,  8000.f,  0.f },
        { "Big Club",           0, 0.85f, 1.5f,  20.f,  5000.f, 0.5f, 0.28f, 100.f, -3.f, 2000.f,  1.f, 0.8f, -2.f, 12000.f,  0.f },
        { "Live Drums Room",    0, 0.70f, 1.1f,   8.f,  6000.f, 0.8f, 0.35f,  80.f,  0.f, 3000.f,  2.f, 1.0f,  0.f, 14000.f, -1.f },
        { "Vocal Room",         0, 0.75f, 1.8f,  25.f,  6500.f, 0.4f, 0.22f, 140.f, -3.f, 3500.f, 1.5f, 0.9f,  1.f, 14000.f,  0.f },

        { "Vocal Plate",        1, 0.80f, 1.8f,  15.f,  9000.f, 0.0f, 0.30f, 150.f, -2.f, 4000.f,  1.f, 0.8f, 1.5f, 16000.f,  0.f },
        { "Snare Plate",        1, 0.60f, 1.2f,   0.f, 10000.f, 0.0f, 0.35f, 200.f, -1.f, 5000.f,  2.f, 1.0f,  2.f, 16000.f,  0.f },
        { "Bright Plate",       1, 0.90f, 2.5f,  10.f, 14000.f, 0.0f, 0.30f, 180.f, -3.f, 6000.f,  0.f, 0.7f,  3.f, 18000.f,  0.f },
        { "Long Dark Plate",    1, 1.10f, 3.8f,  20.f,  5500.f, 0.0f, 0.30f, 100.f, -1.f,  800.f, -1.f, 0.8f, -4.f,  9000.f,  0.f },

        { "Surf Spring",        2, 0.55f, 1.6f,   0.f,  3800.f, 0.0f, 0.40f, 120.f,  0.f, 1200.f,  2.f, 0.9f,  1.f,  6500.f,  0.f },
        { "Amp Spring",         2, 0.45f, 1.0f,   0.f,  3000.f, 0.0f, 0.30f, 150.f, -1.f, 1500.f,  1.f, 1.0f, -2.f,  5500.f,  0.f },
        { "Dub Spring",         2, 0.90f, 3.5f,  15.f,  2800.f, 0.0f, 0.45f, 100.f, -2.f,  900.f,  2.f, 0.8f, -3.f,  5000.f,  0.f },
        { "Short Drip",         2, 0.30f, 0.6f,   0.f,  4200.f, 0.0f, 0.30f, 150.f,  0.f, 2000.f,  1.f, 1.0f,  0.f,  7000.f,  0.f },
    }};
    return p;
}
} // namespace clubverb
