#pragma once
#include "Common.h"

// 48 resonant materials. Each is a set of 16 partials: ratio to the played pitch, level, decay time.
namespace prism
{
enum class Fam { String, FreeBar, Tine, Bowl, Bell, Plate, OddTube, Tuned, Chime, Lattice, Octaves, Water };

struct MatterDef
{
    const char* name; int group; Fam fam;
    float inharm;   // family parameter
    float t60;      // seconds at A4
    float slope;    // how much faster high partials decay
    float tilt;     // how much quieter high partials are
    float doublet;  // cents between paired modes (beating)
    float noise;    // share of noise in the strike
};

constexpr int kMatters = 48;
constexpr int kMatterGroups = 8;
inline const char* const matterGroups[kMatterGroups] = { "Glass", "Metal", "Crystal", "Bells", "Tines", "Strings", "Air and water", "Sugar" };

inline const MatterDef matterDefs[kMatters] = {
    { "Spun glass",     0, Fam::Bowl,    0.96f, 2.6f, 0.45f, 0.85f, 6.0f, 0.10f },
    { "Wine glass",     0, Fam::Bowl,    1.00f, 5.0f, 0.75f, 1.30f, 3.0f, 0.04f },
    { "Glass harp",     0, Fam::Bowl,    0.90f, 6.5f, 0.90f, 1.70f, 2.0f, 0.02f },
    { "Bottle",         0, Fam::OddTube, 0.99f, 0.9f, 0.60f, 1.10f, 0.0f, 0.18f },
    { "Window pane",    0, Fam::Plate,   1.00f, 1.1f, 0.55f, 0.75f, 5.0f, 0.22f },
    { "Glass beads",    0, Fam::FreeBar, 0.92f, 0.7f, 0.25f, 0.55f, 9.0f, 0.12f },
    { "Liquid chrome",  1, Fam::String,  0.0009f, 4.2f, 0.35f, 0.70f, 11.0f, 0.06f },
    { "Steel plate",    1, Fam::Plate,   0.94f, 4.8f, 0.40f, 0.60f, 4.0f, 0.10f },
    { "Aluminium bar",  1, Fam::FreeBar, 1.00f, 6.0f, 0.80f, 1.10f, 0.0f, 0.03f },
    { "Copper bowl",    1, Fam::Bowl,    0.86f, 5.5f, 0.60f, 1.00f, 7.0f, 0.05f },
    { "Brass rod",      1, Fam::FreeBar, 0.97f, 3.4f, 0.50f, 0.80f, 3.0f, 0.06f },
    { "Titanium sheet", 1, Fam::Plate,   0.88f, 3.0f, 0.20f, 0.45f, 8.0f, 0.16f },
    { "Quartz",         2, Fam::Lattice, 1.00f, 3.6f, 0.45f, 0.80f, 2.0f, 0.05f },
    { "Crystal chimes", 2, Fam::Chime,   1.00f, 4.4f, 0.35f, 0.60f, 5.0f, 0.04f },
    { "Ice",            2, Fam::Lattice, 1.12f, 0.8f, 0.30f, 0.50f, 6.0f, 0.24f },
    { "Icicle",         2, Fam::Tine,    0.62f, 1.5f, 0.35f, 0.70f, 4.0f, 0.10f },
    { "Snow crystal",   2, Fam::Octaves, 1.003f, 2.2f, 0.15f, 0.55f, 10.0f, 0.14f },
    { "Diamond",        2, Fam::Lattice, 0.90f, 2.8f, 0.10f, 0.35f, 1.0f, 0.03f },
    { "Church bell",    3, Fam::Bell,    1.00f, 7.0f, 0.70f, 0.70f, 4.0f, 0.05f },
    { "Hand bell",      3, Fam::Tuned,   1.00f, 4.5f, 0.65f, 0.90f, 2.0f, 0.03f },
    { "Sleigh bell",    3, Fam::Bell,    1.09f, 0.6f, 0.15f, 0.30f, 14.0f, 0.20f },
    { "Glass bell",     3, Fam::Bell,    0.97f, 3.6f, 0.45f, 0.85f, 5.0f, 0.03f },
    { "Temple bowl",    3, Fam::Bowl,    1.04f, 9.0f, 0.85f, 1.10f, 9.0f, 0.02f },
    { "Bicycle bell",   3, Fam::Plate,   1.06f, 1.6f, 0.25f, 0.40f, 7.0f, 0.06f },
    { "Music box",      4, Fam::Tine,    1.00f, 2.4f, 0.55f, 0.75f, 2.0f, 0.05f },
    { "Kalimba",        4, Fam::Tine,    0.88f, 1.5f, 0.75f, 1.05f, 0.0f, 0.12f },
    { "Celesta",        4, Fam::Tuned,   0.98f, 2.2f, 0.80f, 1.25f, 0.0f, 0.03f },
    { "Toy piano",      4, Fam::Tine,    0.74f, 1.2f, 0.40f, 0.60f, 6.0f, 0.10f },
    { "Vibraphone",     4, Fam::Tuned,   1.01f, 6.0f, 0.95f, 1.40f, 0.0f, 0.02f },
    { "Marimba",        4, Fam::Tuned,   0.96f, 0.7f, 0.90f, 1.45f, 0.0f, 0.08f },
    { "Harp string",    5, Fam::String,  0.0001f, 3.2f, 0.75f, 1.15f, 0.0f, 0.06f },
    { "Piano wire",     5, Fam::String,  0.0006f, 5.0f, 0.65f, 0.95f, 3.0f, 0.05f },
    { "Koto string",    5, Fam::String,  0.0003f, 1.8f, 0.45f, 0.70f, 0.0f, 0.12f },
    { "Steel string",   5, Fam::String,  0.0002f, 3.8f, 0.50f, 0.75f, 2.0f, 0.08f },
    { "Bowed string",   5, Fam::String,  0.0f,   1.4f, 0.20f, 0.90f, 5.0f, 0.02f },
    { "Rubber string",  5, Fam::String,  0.0002f, 0.4f, 0.95f, 1.30f, 0.0f, 0.10f },
    { "Pipe",           6, Fam::OddTube, 1.00f, 0.9f, 0.40f, 0.85f, 0.0f, 0.20f },
    { "Flute tube",     6, Fam::String,  0.0f,   0.7f, 0.55f, 1.50f, 0.0f, 0.28f },
    { "Water drop",     6, Fam::Water,   1.00f, 0.35f, 0.40f, 1.10f, 0.0f, 0.10f },
    { "Water glass",    6, Fam::Water,   0.93f, 2.0f, 0.65f, 1.00f, 8.0f, 0.06f },
    { "Bubble",         6, Fam::Water,   1.10f, 0.22f, 0.30f, 1.40f, 0.0f, 0.04f },
    { "Bamboo",         6, Fam::OddTube, 1.03f, 0.5f, 0.55f, 0.80f, 0.0f, 0.26f },
    { "Rock sugar",     7, Fam::Octaves, 1.00f, 1.6f, 0.25f, 0.45f, 3.0f, 0.18f },
    { "Spun sugar",     7, Fam::Octaves, 1.006f, 3.8f, 0.20f, 0.65f, 14.0f, 0.06f },
    { "Lollipop",       7, Fam::Octaves, 0.999f, 0.6f, 0.60f, 1.00f, 0.0f, 0.03f },
    { "Pearl",          7, Fam::Tuned,   0.99f, 2.8f, 0.55f, 1.00f, 5.0f, 0.02f },
    { "Porcelain",      7, Fam::Bowl,    1.08f, 1.0f, 0.45f, 0.70f, 3.0f, 0.12f },
    { "Neon tube",      7, Fam::String,  0.0f,   6.0f, 0.10f, 0.60f, 7.0f, 0.02f },
};

struct Partials { float logRatio[kModes], logGain[kModes], logT60[kModes]; float noise; };

inline float familyRatio (Fam f, float p, int k)   // k from 0
{
    static const float bell[kModes]  = { 1.0f, 0.5f, 1.19f, 1.5f, 2.0f, 2.52f, 2.66f, 3.01f, 4.03f, 4.17f, 5.43f, 6.79f, 8.21f, 9.72f, 11.3f, 12.9f };
    static const float plate[kModes] = { 1.0f, 1.73f, 2.33f, 3.91f, 4.11f, 6.30f, 6.71f, 7.34f, 9.12f, 10.2f, 11.5f, 12.8f, 14.1f, 16.0f, 17.4f, 19.2f };
    static const float tuned[kModes] = { 1.0f, 2.0f, 3.98f, 4.02f, 6.0f, 9.2f, 10.0f, 12.1f, 14.2f, 16.3f, 18.1f, 20.3f, 22.1f, 24.4f, 26.2f, 28.5f };
    static const float chime[kModes] = { 1.0f, 2.0f, 2.76f, 2.99f, 4.07f, 5.40f, 5.44f, 6.74f, 8.21f, 8.93f, 9.82f, 11.6f, 13.3f, 15.6f, 17.8f, 20.1f };
    static const float octs[kModes]  = { 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f, 5.0f, 10.0f, 9.0f, 18.0f, 20.0f, 24.0f, 7.0f, 14.0f };
    static const float water[kModes] = { 1.0f, 1.52f, 2.01f, 2.71f, 3.03f, 3.88f, 4.52f, 5.06f, 6.13f, 7.07f, 8.11f, 9.2f, 10.4f, 11.7f, 13.2f, 14.8f };
    const float n = (float) (k + 1);
    switch (f)
    {
        case Fam::String:  return n * std::sqrt ((1.0f + p * n * n) / (1.0f + p));
        case Fam::FreeBar: { const float a = (2.0f * n + 1.0f) / 3.0112f; return k == 0 ? 1.0f : std::pow (a * a, p); }
        case Fam::Tine:    { static const float t[8] = { 1.0f, 6.267f, 17.55f, 34.39f, 2.0f, 4.0f, 11.2f, 24.8f };
                             return k < 8 ? std::pow (t[k], p) : std::pow (t[k - 8], p) * 1.0015f; }
        case Fam::Bowl:    { const float m = n + 1.0f; return std::pow (m * m / 4.0f * (1.0f + 0.04f * (n - 1.0f)), p); }
        case Fam::Bell:    return k == 0 ? 1.0f : std::pow (bell[k], p);
        case Fam::Plate:   return std::pow (plate[k], p);
        case Fam::OddTube: return std::pow (2.0f * n - 1.0f, p);
        case Fam::Tuned:   return std::pow (tuned[k], p);
        case Fam::Chime:   return std::pow (chime[k], p);
        case Fam::Lattice: return std::pow (std::sqrt (n * (n + 1.0f) * 0.5f) * (1.0f + 0.22f * (n - 1.0f)), p);
        case Fam::Octaves: return octs[k] * std::pow (p, (float) (k % 4));
        case Fam::Water:   return std::pow (water[k], p);
    }
    return n;
}

inline const std::array<Partials, kMatters>& matterTable()
{
    static const std::array<Partials, kMatters> table = []
    {
        std::array<Partials, kMatters> t {};
        for (int m = 0; m < kMatters; ++m)
        {
            const auto& d = matterDefs[m];
            struct R { float r, g; }; std::array<R, kModes> rs {};
            // Paired modes: with a doublet, the four strongest partials get a slightly detuned twin.
            const bool dbl = d.doublet > 0.0f;
            const int own = dbl ? kModes - 4 : kModes;
            for (int k = 0; k < own; ++k)
            {
                const float r = familyRatio (d.fam, d.inharm, k);
                rs[(size_t) k] = { r, std::pow (std::max (r, 1.0f), -d.tilt) * (d.fam == Fam::Bell && k == 1 ? 0.45f : 1.0f) };
            }
            if (dbl)
                for (int k = 0; k < 4; ++k)
                    rs[(size_t) (own + k)] = { rs[(size_t) k].r * std::exp2 (d.doublet / 1200.0f), rs[(size_t) k].g * 0.55f };
            std::sort (rs.begin() + 1, rs.end(), [] (const R& a, const R& b) { return a.r < b.r; });
            float e = 0; for (auto& r : rs) e += r.g * r.g;
            const float norm = 1.0f / std::sqrt (e);
            for (int k = 0; k < kModes; ++k)
            {
                const float r = rs[(size_t) k].r;
                t[(size_t) m].logRatio[k] = std::log2 (r);
                t[(size_t) m].logGain[k]  = std::log2 (std::max (1.0e-5f, rs[(size_t) k].g * norm));
                t[(size_t) m].logT60[k]   = std::log2 (d.t60 * std::pow (std::max (r, 0.5f), -d.slope));
            }
            t[(size_t) m].noise = d.noise;
        }
        return t;
    }();
    return table;
}

// The pad: four materials at the corners, mixed by position.
struct MatterBlend { float ratio[kModes], gain[kModes], t60[kModes]; float noise; };

inline void blendMatter (const int corner[4], float x, float y, float overtones, float stretch, float decay, MatterBlend& out)
{
    const auto& t = matterTable();
    const float w[4] = { (1 - x) * y, x * y, (1 - x) * (1 - y), x * (1 - y) };   // top left, top right, bottom left, bottom right
    out.noise = 0;
    const float lz = overtones * 1.7f - 0.55f, ld = std::log2 (decay);
    float e = 0;
    for (int c = 0; c < 4; ++c) out.noise += w[c] * t[(size_t) corner[c]].noise;
    for (int k = 0; k < kModes; ++k)
    {
        float r = 0, g = 0, d = 0;
        for (int c = 0; c < 4; ++c)
        {
            const auto& p = t[(size_t) corner[c]];
            r += w[c] * p.logRatio[k]; g += w[c] * p.logGain[k]; d += w[c] * p.logT60[k];
        }
        out.ratio[k] = std::exp2 (r * (1.0f + stretch * 0.35f));
        out.gain[k]  = std::exp2 (g + lz * std::max (0.0f, r));
        out.t60[k]   = std::exp2 (d + ld + (overtones - 0.4f) * 0.35f * std::max (0.0f, r));
        e += out.gain[k] * out.gain[k];
    }
    const float n = 1.0f / std::sqrt (e + 1.0e-9f);
    for (int k = 0; k < kModes; ++k) out.gain[k] *= n;
}

struct MatterVoice
{
    alignas (16) float re[kModes], im[kModes], a[kModes], b[kModes], gs[kModes], gf[kModes], pl[kModes], pr[kModes];
    float energy = 0, hamPhase = 1, hamInc = 0, nz = 0, noiseAmt = 0, noiseDec = 0, vel = 0, noiseA = 0.5f;
    bool fresh = true;

    void reset()
    {
        for (int k = 0; k < kModes; ++k) { re[k] = im[k] = a[k] = b[k] = gs[k] = gf[k] = 0; pl[k] = pr[k] = 0.7f; }
        energy = 0; hamPhase = 1; noiseAmt = 0; nz = 0; fresh = true;
    }
    void strike (float velocity, float hardness, float noise, float sr)
    {
        const float ms = lerp (3.2f, 0.10f, std::sqrt (hardness));
        hamInc = 1000.0f / (ms * sr); hamPhase = 0; vel = velocity;
        noiseAmt = noise * (0.35f + hardness) * velocity * 0.5f; noiseDec = std::exp (-1.0f / (0.006f * sr)); noiseA = 0.15f + 0.8f * hardness;
    }
    void tune (const MatterBlend& m, float f0, float damp, float width, float sr)
    {
        const float pitchT = std::sqrt (440.0f / std::max (40.0f, f0));
        for (int k = 0; k < kModes; ++k)
        {
            const float f = f0 * m.ratio[k];
            const float audible = clampf ((sr * 0.46f - f) / (sr * 0.06f), 0.0f, 1.0f) * clampf (f / 25.0f, 0.0f, 1.0f);
            const float t = std::max (0.012f, m.t60[k] * pitchT * damp);
            const float r = std::exp (-6.9078f / (t * sr));
            const float w = kTwoPi * std::min (f, sr * 0.47f) / sr;
            a[k] = r * std::cos (w); b[k] = r * std::sin (w);
            gs[k] = m.gain[k] * audible;
            gf[k] = m.gain[k] * audible * (1.0f - r) * (5.0f + 14.0f * std::sqrt (std::min (1.0f, 0.5f / t)));
            const float p = (k == 0 ? 0.0f : ((k & 1) ? -1.0f : 1.0f) * width * 0.8f);
            pl[k] = std::sqrt (0.5f * (1.0f - p)); pr[k] = std::sqrt (0.5f * (1.0f + p));
        }
        fresh = false;
    }
    // feedIn: mono signal fed into the body
    void render (const float* feedIn, float feed, float level, float* L, float* R, int n, Rng& rng)
    {
        float e = 0;
        for (int s = 0; s < n; ++s)
        {
            float x = 0;
            if (hamPhase < 1.0f) { x = fsin (hamPhase * 0.5f) * vel * hamInc * 1.5708f; hamPhase += hamInc; }
            if (noiseAmt > 1.0e-5f) { nz += noiseA * (rng.bi() - nz); x += nz * noiseAmt; noiseAmt *= noiseDec; }
            const float y = feedIn[s] * feed;
            float l = 0, r = 0;
            for (int k = 0; k < kModes; ++k)
            {
                const float nr = a[k] * re[k] - b[k] * im[k] + x * gs[k] + y * gf[k];
                const float ni = b[k] * re[k] + a[k] * im[k];
                re[k] = nr; im[k] = ni;
                l += ni * pl[k]; r += ni * pr[k];
            }
            L[s] += l * level; R[s] += r * level;
            e = std::max (e, std::fabs (l) + std::fabs (r));
        }
        energy = e;
    }
};
} // namespace prism
