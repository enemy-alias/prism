#pragma once
#include "Common.h"

// Eight morphing wavetables: 24 frames each, band-limited per octave, built from spectra at start-up.
namespace prism
{
struct Wavetables
{
    static constexpr int Tables = 8, Frames = 24, Levels = 9, Size = 1024, Harm = 400;
    std::vector<float> d = std::vector<float> ((size_t) Tables * Frames * Levels * (Size + 1));
    float* at (int t, int f, int l) { return d.data() + ((size_t) ((t * Frames + f) * Levels + l)) * (Size + 1); }
    const float* at (int t, int f, int l) const { return d.data() + ((size_t) ((t * Frames + f) * Levels + l)) * (Size + 1); }

    Wavetables()
    {
        Fft fft; fft.init (Size); std::vector<float> re (Size), im (Size), hr (Size), hi (Size), tr (Size), ti (Size);
        for (int t = 0; t < Tables; ++t) for (int f = 0; f < Frames; ++f)
        {
            const float x = (float) f / (Frames - 1); std::fill (hr.begin(), hr.end(), 0.0f); std::fill (hi.begin(), hi.end(), 0.0f);
            if (t == 5 || t == 7)            // drawn in time, then analysed
            {
                for (int i = 0; i < Size; ++i)
                {
                    const float p = (float) i / Size; float v;
                    if (t == 5) { const float n = std::exp2 (6.0f - 5.0f * x); v = std::floor (fsin (p) * n + 0.5f) / n; }
                    else { const float q = p * (1 + 7 * x); v = (2 * (q - std::floor (q)) - 1) * (1 - p * p * 0.85f); }
                    tr[(size_t) i] = v; ti[(size_t) i] = 0;
                }
                fft.run (tr.data(), ti.data(), false); for (int h = 1; h <= Harm; ++h) { hr[(size_t) h] = tr[(size_t) h]; hi[(size_t) h] = ti[(size_t) h]; }
            }
            else for (int h = 1; h <= Harm; ++h)
            {
                const float lh = std::log2 ((float) h), n = (float) h; float a = 0, ph = 0; auto hash = [] (int k) { uint32_t q = (uint32_t) k * 2654435761u; q ^= q >> 15; q *= 2246822519u; q ^= q >> 13; return (float) (q & 0xffff) / 65535.0f; };
                auto peak = [&] (float c, float w) { const float z = (lh - c) / w; return std::exp (-z * z); };
                switch (t)
                {
                    case 0: a = 1 / n * (0.55f + 6.5f * peak (0.4f + 6.2f * x, 0.42f)); break;
                    case 1:
                    {
                        static const float F[5][3] = { { 2.0f, 5.6f, 17 }, { 2.4f, 6.2f, 18 }, { 5.6f, 8.4f, 20 }, { 3.6f, 13.5f, 20 }, { 2.1f, 16.0f, 21 } }; const float q = x * 3.999f; const int k = (int) q; const float m = q - (float) k;
                        a = 0.10f / n; for (int z = 0; z < 3; ++z) { const float c = lerp (F[k][z], F[k + 1][z], m), w = 0.9f + 0.10f * c, y = (n - c) / w; a += (z == 0 ? 1.0f : z == 1 ? 0.55f : 0.20f) * std::exp (-y * y); } break;
                    }
                    case 2: { const float st = 1 + 3.2f * x; for (int k = 0; k < 9; ++k) { const float c = 1 + (float) k * st, y = (n - c) / 0.55f; a += std::exp (-y * y) / (1 + 0.55f * (float) k); } ph = hash (h * 3); break; }
                    case 3: a = std::fabs (std::cos (kPi * n * (0.5f - 0.44f * x))) / std::pow (n, 0.85f); break;
                    case 4: { const float q = x * 5.999f; const int k = (int) q; const float m = q - (float) k; auto r = [&] (int s) { const float z = hash (h * 7 + s * 911); return z * z * z; }; a = lerp (r (k), r (k + 1), m) / std::pow (n, 0.75f) * 2.2f + (h == 1 ? 0.6f : 0.0f); ph = hash (h); break; }
                    default: a = (h == 1 ? 0.8f : 0.0f) + 0.9f * peak (1.0f + 1.0f * x, 0.30f) + 0.6f * peak (2.6f + 0.8f * x, 0.20f) + 0.35f * peak (3.7f + x, 0.16f) + 0.05f / n; ph = hash (h * 5); break;
                }
                hr[(size_t) h] = a * std::sin (kTwoPi * ph); hi[(size_t) h] = -a * std::cos (kTwoPi * ph);
            }
            float norm = 0;
            for (int l = 0; l < Levels; ++l)
            {
                const int top = std::max (1, Harm >> l); std::fill (re.begin(), re.end(), 0.0f); std::fill (im.begin(), im.end(), 0.0f);
                for (int h = 1; h <= top; ++h) { const float fade = h > top * 3 / 4 && top > 8 ? 1 - (float) (h - top * 3 / 4) / ((float) top * 0.25f + 1) : 1.0f; re[(size_t) h] = hr[(size_t) h] * fade; im[(size_t) h] = hi[(size_t) h] * fade; re[(size_t) (Size - h)] = re[(size_t) h]; im[(size_t) (Size - h)] = -im[(size_t) h]; }
                fft.run (re.data(), im.data(), true);
                if (l == 0) { float e = 0; for (float v : re) e += v * v; norm = 0.5f / std::sqrt (e / Size + 1.0e-12f); }
                float* o = at (t, f, l); for (int i = 0; i < Size; ++i) o[i] = re[(size_t) i] * norm; o[Size] = o[0];
            }
        }
    }
    static const Wavetables& get() { static const Wavetables w; return w; }
    static int level (float f, float sr) { int l = 0; while (l < Levels - 1 && f * (float) (Harm >> l) > sr * 0.48f) ++l; return l; }
    inline float read (const float* a, const float* b, float mix, float ph) const
    {
        const float x = ph * Size; const int i = (int) x; const float t = x - (float) i; return lerp (a[i] + t * (a[i + 1] - a[i]), b[i] + t * (b[i + 1] - b[i]), mix);
    }
};
} // namespace prism
