#pragma once
#include "Params.h"
#include "Calibration.h"
#include "Wavetable.h"

namespace prism
{
struct SampleData
{
    std::shared_ptr<std::vector<float>> d; // mono, with 4 guard samples at each end; shared between retuned copies
    int len = 0; float sr = 48000, root = 261.6256f, confidence = 0; std::string name;
    std::vector<float> peaks;             // 512 columns, for drawing
    void setAudio (const float* x, int n, float rate)
    {
        len = n; sr = rate; d = std::make_shared<std::vector<float>> ((size_t) n + 8, 0.0f); auto& v = *d; std::copy (x, x + n, v.begin() + 4);
        float pk = 1.0e-6f; for (float s : v) pk = std::max (pk, std::fabs (s));
        double e = 0; int cnt = 0; for (float s : v) if (std::fabs (s) > pk * 0.05f) { e += (double) s * s; ++cnt; }
        const float rms = (float) std::sqrt (e / std::max (1, cnt));
        const float g = std::min (0.95f / pk, 0.22f / std::max (1.0e-6f, rms));    // even loudness across sources
        for (float& s : v) s *= g;
        peaks.assign (512, 0.0f);
        float pm = 1.0e-6f;
        for (int c = 0; c < 512; ++c)
        {
            const int a = (int) ((int64_t) c * n / 512), b = std::max (a + 1, (int) ((int64_t) (c + 1) * n / 512));
            for (int i = a; i < b && i < n; ++i) peaks[(size_t) c] = std::max (peaks[(size_t) c], std::fabs (v[(size_t) i + 4]));
            pm = std::max (pm, peaks[(size_t) c]);
        }
        for (float& p : peaks) p /= pm;
    }
    inline float read (double pos) const   // cubic Hermite
    {
        const int i = (int) pos; if (i < 0 || i >= len) return 0.0f;
        const float t = (float) (pos - i); const float* s = d->data() + 4 + i;
        const float c1 = 0.5f * (s[1] - s[-1]), c2 = s[-1] - 2.5f * s[0] + 2.0f * s[1] - 0.5f * s[2], c3 = 0.5f * (s[2] - s[-1]) + 1.5f * (s[0] - s[1]);
        return ((c3 * t + c2) * t + c1) * t + s[0];
    }
};

struct LayerSettings { int sound = 0; float colour = 0.5f, shape = 0.5f, width = 0.5f, decay = 1; };

struct LayerVoice
{
    static constexpr int kUni = 7, kDelay = 4096;
    int layer = 0, sound = 0; float vel = 1;
    float ph[kUni] {}, ph2[kUni] {}, amp[8] {}, det[kUni] {}, gl[kUni] {}, gr[kUni] {};
    Svf fL, fR, form[5]; OnePole op1, op2, dc; float aux = 0, aux2 = 0, t = 0; int wr = 0; float ksPrev = 0, brk = 0;
    std::array<float, kDelay> dl {}; Rng rng; const SampleData* smp = nullptr; double pos = 0; float modEnv = 1; int nUni = 1;
    Svf mv[5];

    struct Bell { float r[4], g[4], dec[4], mr[4], mi[4], md; };   // partial ratio, level, relative decay; modulator ratio and depth; modulator decay in seconds

    static const Bell& bell (int s)
    {
        static const Bell b[16] = {
            { { 1, 1, 2, 4 },            { 1.0f, 0.32f, 0.10f, 0.02f }, { 1, 0.45f, 0.5f, 0.2f },  { 1, 14, 1, 1 },        { 0.75f, 0.45f, 0.3f, 0 },  0.35f },
            { { 1, 2.0f, 3.01f, 5.43f }, { 1.0f, 0.30f, 0.22f, 0.10f }, { 1, 0.7f, 0.5f, 0.3f },   { 3.5f, 2, 1, 1 },      { 0.9f, 0.5f, 0.2f, 0 },    0.8f },
            { { 1, 6.27f, 2, 17.5f },    { 1.0f, 0.20f, 0.12f, 0.05f }, { 1, 0.35f, 0.6f, 0.12f }, { 1, 1, 1, 1 },         { 0.10f, 0, 0, 0 },         0.1f },
            { { 1, 2, 4, 8.1f },         { 1.0f, 0.24f, 0.24f, 0.05f }, { 1, 0.6f, 0.35f, 0.15f }, { 1, 1, 4, 1 },         { 0.2f, 0, 0.2f, 0 },       0.15f },
            { { 1, 4.7f, 7.9f, 2 },      { 1.0f, 0.34f, 0.18f, 0.12f }, { 1, 0.3f, 0.2f, 0.5f },   { 1, 1, 1, 7 },         { 0.35f, 0.2f, 0, 0.5f },   0.08f },
            { { 1, 2.0f, 2.76f, 5.4f },  { 0.9f, 0.45f, 0.38f, 0.22f }, { 1, 0.9f, 0.7f, 0.4f },   { 1, 1, 1, 1 },         { 0.05f, 0.05f, 0, 0 },     0.3f },
            { { 1, 3.0f, 6.02f, 9.03f }, { 1.0f, 0.40f, 0.26f, 0.16f }, { 1, 0.9f, 0.8f, 0.7f },   { 2, 1, 1, 1 },         { 0.25f, 0.3f, 0.2f, 0.1f },1.2f },
            { { 1, 1.003f, 2, 3 },       { 0.7f, 0.55f, 0.10f, 0.05f }, { 1, 0.8f, 0.5f, 0.4f },   { 1, 13, 3, 1 },        { 1.3f, 0.7f, 0.4f, 0 },    0.55f },
            { { 1, 2.02f, 2.74f, 4.11f }, { 1.0f, 0.42f, 0.36f, 0.20f }, { 1, 0.8f, 0.55f, 0.4f },   { 1.41f, 1, 1, 1 },     { 0.45f, 0.1f, 0, 0 },      0.3f },      // Gamelan
            { { 1, 2.76f, 5.40f, 8.93f }, { 0.8f, 0.60f, 0.34f, 0.16f }, { 1, 0.75f, 0.45f, 0.25f }, { 1, 1, 1, 1 },         { 0.02f, 0, 0, 0 },         0.2f },      // Wind chime
            { { 1, 2.0f, 3.0f, 4.2f },   { 1.0f, 0.50f, 0.30f, 0.16f }, { 1, 0.6f, 0.4f, 0.3f },    { 1, 3, 1, 1 },         { 0.12f, 0.25f, 0, 0 },     0.5f },      // Hand bell
            { { 1, 3.98f, 9.6f, 1.004f }, { 1.0f, 0.22f, 0.07f, 0.35f }, { 1, 0.3f, 0.12f, 0.9f },   { 1, 1, 1, 1 },         { 0.05f, 0, 0, 0 },         0.2f },      // Vibraphone
            { { 1, 1.5f, 4.03f, 6.71f },  { 0.8f, 0.40f, 0.34f, 0.28f }, { 1, 0.9f, 0.7f, 0.5f },    { 0.5f, 1.5f, 2, 1 },   { 0.9f, 0.6f, 0.3f, 0 },    1.4f },      // Wire
            { { 1, 2.0f, 4.0f, 7.0f },    { 1.0f, 0.36f, 0.30f, 0.24f }, { 1, 0.6f, 0.5f, 0.3f },    { 7, 5, 3, 1 },         { 0.8f, 0.7f, 0.5f, 0 },    0.25f },     // Digital bell
            { { 1, 2.41f, 3.93f, 6.2f },  { 0.9f, 0.44f, 0.36f, 0.30f }, { 1, 0.35f, 0.25f, 0.15f }, { 2.9f, 1, 1, 1 },      { 0.5f, 0.2f, 0, 0 },       0.06f },     // Ice
            { { 1, 2.0f, 1.002f, 3.0f },  { 1.0f, 0.16f, 0.50f, 0.05f }, { 1, 0.7f, 0.95f, 0.4f },   { 1, 1, 1, 1 },         { 0.25f, 0.1f, 0.2f, 0 },   0.6f } };    // Soft keys
        return b[s >= 0 && s < 16 ? s : 0];
    }

    void start (int lay, const LayerSettings& s, float velocity, float f0, float sr, uint32_t seed, const SampleData* sample)
    {
        layer = lay; sound = s.sound; vel = velocity; rng.setSeed (seed); smp = sample; pos = 0; t = 0; modEnv = 1; aux = aux2 = 0; ksPrev = 0; brk = 0;
        fL.reset(); fR.reset(); for (auto& f : form) f.reset(); for (auto& f : mv) f.reset(); op1.z = op2.z = dc.z = 0;
        for (int i = 0; i < kUni; ++i) { ph[i] = rng.uni(); ph2[i] = rng.uni(); }
        for (auto& a : amp) a = 1;
        if (sound == kSample && smp != nullptr) { pos = (double) (std::max (0.0f, s.shape - 0.5f) * 1.8f * (float) smp->len); return; }
        if (layer == 2) for (float& p : ph) p = sound == 2 ? p : 0.0f;                 // basses start in phase
        if (layer == 4) for (int i = 0; i < kUni; ++i) ph[i] = ph2[i] = 0;
        if (layer == 1 && isString()) pluck (s, f0, sr);
        if (layer == 1 && (sound == 7 || sound >= 14)) for (float& p : ph) p = 0;
    }

    bool isString() const { return sound <= 4 || (sound >= 8 && sound <= 13); }
    int stringRow() const { return sound <= 4 ? sound : sound - 3; }
    void pluck (const LayerSettings& s, float f0, float sr)
    {
        //                                   Nylon  Steel  Harp   Koto   Pizz   Harps. Sitar  Muted  Glass  Clav   Banjo
        static const float bright[11] = { 0.35f, 0.95f, 0.55f, 0.85f, 0.25f, 1.00f, 0.90f, 0.70f, 1.00f, 0.80f, 0.95f }, pick[11] = { 0.28f, 0.13f, 0.42f, 0.08f, 0.5f, 0.09f, 0.06f, 0.18f, 0.50f, 0.11f, 0.22f };
        const int n = std::min (kDelay - 8, (int) std::ceil (sr / f0) + 2);
        dl.fill (0.0f); wr = n;
        const float a = clampf ((0.12f + 0.88f * bright[stringRow()]) * (0.25f + 1.1f * s.colour) * (0.5f + 0.5f * vel), 0.04f, 1.0f);
        float z = 0, mean = 0; std::array<float, kDelay> x {};
        for (int i = 0; i < n; ++i) { z += a * (rng.bi() - z); x[(size_t) i] = z; mean += z; }
        mean /= (float) n;
        const int pk = std::max (1, (int) (pick[stringRow()] * (float) n)); float e = 0;
        for (int i = 0; i < n; ++i) { const float v = (x[(size_t) i] - mean) - 0.85f * (x[(size_t) ((i + n - pk) % n)] - mean); dl[(size_t) i] = v; e += v * v; }
        const float g = 0.42f / std::sqrt (e / (float) n + 1.0e-9f);
        for (int i = 0; i < n; ++i) dl[(size_t) i] *= g;
    }

    // Adds nothing: writes the raw layer signal into L and R.
    void render (float* L, float* R, int n, float fA, float fB, const LayerSettings& s, float sr)
    {
        const float dt = (float) n / sr, inv = 1.0f / sr; const float f = 0.5f * (fA + fB);
        if (sound == kSample) { sampler (L, R, n, f, s, sr); return; }
        switch (layer)
        {
            case 0: if (sound >= 8) table (L, R, n, f, s, sr, inv); else synth (L, R, n, f, s, sr, inv); break;
            case 1: if (isString()) string (L, R, n, f, s, sr); else pluckElectric (L, R, n, f, s, sr, inv, dt); break;
            case 2: bass (L, R, n, f, s, sr, inv, dt); break;
            case 3: vocal (L, R, n, f, s, sr, inv, dt); break;
            default: bells (L, R, n, f, s, sr, inv, dt); break;
        }
        const float g = calibration[layer][sound];
        for (int i = 0; i < n; ++i) { L[i] *= g; R[i] *= g; }
        t += dt;
    }

private:
    static float cutoff (float colour, float f, float sr) { return clampf (70.0f * std::exp2 (colour * 8.2f) * std::pow (f / 261.6f, 0.45f), 30.0f, sr * 0.45f); }

    void unison (int count, float cents, float width)
    {
        nUni = count;
        for (int i = 0; i < count; ++i)
        {
            const float x = count == 1 ? 0.0f : (2.0f * (float) i / (float) (count - 1) - 1.0f);
            det[i] = std::exp2 (x * (0.6f + 0.4f * std::fabs (x)) * cents / 1200.0f);
            const float p = count == 1 ? 0.0f : ((i & 1) ? 1.0f : -1.0f) * width * (0.35f + 0.65f * std::fabs (x));
            const float mix = (1.0f - 0.35f * std::fabs (x)) / std::sqrt ((float) count);
            gl[i] = mix * std::sqrt (0.5f * (1 - p)) * 1.414f; gr[i] = mix * std::sqrt (0.5f * (1 + p)) * 1.414f;
        }
    }

    void synth (float* L, float* R, int n, float f, const LayerSettings& s, float sr, float inv)
    {
        const float fc = cutoff (s.colour, f, sr) * (0.6f + 0.4f * vel); fL.set (fc, 0.75f, sr); fR.set (fc, 0.75f, sr);
        const float sh = s.shape;
        switch (sound)
        {
            case 0: case 1: case 2:
            {
                unison (sound == 0 ? 7 : 5, sound == 0 ? 6 + 62 * sh : 4 + 34 * sh, s.width);
                for (int i = 0; i < n; ++i)
                {
                    float l = 0, r = 0;
                    for (int u = 0; u < nUni; ++u)
                    {
                        const float d = std::min (0.45f, f * det[u] * inv); float o;
                        if (sound == 2) { const float q = ph[u] + 0.5f, q2 = q >= 1 ? q - 1 : q; o = ((ph[u] < 0.5f ? 1.0f : -1.0f) + polyBlep (ph[u], d) - polyBlep (q2, d)) * 0.7f; }
                        else o = 2 * ph[u] - 1 - polyBlep (ph[u], d);
                        ph[u] += d; if (ph[u] >= 1) ph[u] -= 1;
                        l += o * gl[u]; r += o * gr[u];
                    }
                    if (sound == 1) { ph2[0] += f * inv; if (ph2[0] >= 1) ph2[0] -= 1; const float b = fsin (ph2[0]) * 0.9f; l = l * 0.55f + b; r = r * 0.55f + b; }
                    L[i] = fL.lp (l); R[i] = fR.lp (r);
                }
                break;
            }
            case 3:
            {
                unison (3, 3 + 16 * s.width, s.width);
                aux += 0.31f * (float) n * inv; if (aux >= 1) aux -= 1;
                for (int i = 0; i < n; ++i)
                {
                    float l = 0, r = 0;
                    for (int u = 0; u < nUni; ++u)
                    {
                        const float d = std::min (0.45f, f * det[u] * inv), pw = clampf (lerp (0.5f, 0.08f, sh) + 0.05f * fsin (aux + 0.33f * (float) u), 0.04f, 0.96f);
                        const float q = ph[u] + 1.0f - pw, q2 = q >= 1 ? q - 1 : q;
                        const float o = (ph[u] < pw ? 1.0f : -1.0f) + polyBlep (ph[u], d) - polyBlep (q2, d) - (2 * pw - 1);
                        ph[u] += d; if (ph[u] >= 1) ph[u] -= 1;
                        l += o * gl[u]; r += o * gr[u];
                    }
                    L[i] = fL.lp (l * 0.8f); R[i] = fR.lp (r * 0.8f);
                }
                break;
            }
            case 4:
            {
                unison (3, 3 + 10 * s.width, s.width);
                const float ratio = 1.0f + sh * 4.0f;
                for (int i = 0; i < n; ++i)
                {
                    float l = 0, r = 0;
                    for (int u = 0; u < nUni; ++u)
                    {
                        const float d = std::min (0.3f, f * det[u] * inv), ds = std::min (0.45f, d * ratio);
                        float o = 2 * ph2[u] - 1 - polyBlep (ph2[u], ds);
                        ph[u] += d; ph2[u] += ds; if (ph2[u] >= 1) ph2[u] -= 1;
                        if (ph[u] >= 1)
                        {
                            ph[u] -= 1; const float frac = ph[u] / d, before = ph2[u];
                            ph2[u] = ph[u] * ratio; ph2[u] -= std::floor (ph2[u]);
                            const float jump = 2 * (ph2[u] - before);                       // band-limit the reset step
                            o += jump * 0.5f * (1 - frac) * (1 - frac); brk = jump;
                        }
                        l += o * gl[u]; r += o * gr[u];
                    }
                    L[i] = fL.lp (l); R[i] = fR.lp (r);
                }
                break;
            }
            case 5:
            {
                unison (3, 2 + 12 * s.width, s.width);
                const float idx = (0.05f + sh * 0.55f) * (0.35f + s.colour) * (0.6f + 0.4f * vel) * clampf (3000.0f / (f * 3.0f), 0.1f, 1.0f);
                for (int i = 0; i < n; ++i)
                {
                    float l = 0, r = 0;
                    for (int u = 0; u < nUni; ++u)
                    {
                        const float d = f * det[u] * inv;
                        const float o = fsin (ph[u] + 1.0f + idx * fsin (ph2[u])) * 1.1f;
                        ph[u] += d; if (ph[u] >= 1) ph[u] -= 1;
                        ph2[u] += d * 3.0f; ph2[u] -= std::floor (ph2[u]);
                        l += o * gl[u]; r += o * gr[u];
                    }
                    L[i] = l; R[i] = r;
                }
                break;
            }
            case 6:
            {
                nUni = 7; static const float ratio[7] = { 1, 2, 3, 4, 6, 8, 12 };
                float g[7], tot = 0;
                for (int k = 0; k < 7; ++k)
                {
                    const float centre = sh * 5.0f, d = ((float) k - centre) / 1.6f;
                    g[k] = (std::exp (-d * d) + (k == 0 ? 0.6f : 0.0f)) * std::pow (0.35f + 0.65f * s.colour, (float) k * 0.6f) * (f * ratio[k] < sr * 0.45f ? 1.0f : 0.0f); tot += g[k] * g[k];
                }
                const float nm = 1.0f / std::sqrt (tot + 1.0e-6f);
                for (int i = 0; i < n; ++i)
                {
                    float l = 0, r = 0;
                    for (int k = 0; k < 7; ++k)
                    {
                        const float spread = 1.0f + 0.0016f * s.width * (float) k;
                        ph[k] += f * ratio[k] * inv; ph[k] -= std::floor (ph[k]); ph2[k] += f * ratio[k] * spread * inv; ph2[k] -= std::floor (ph2[k]);
                        l += fsin (ph[k]) * g[k]; r += fsin (ph2[k]) * g[k];
                    }
                    L[i] = l * nm; R[i] = r * nm;
                }
                break;
            }
            default:
            {
                unison (3, 3 + 14 * s.width, s.width);
                const float fold = 0.25f + sh * 1.5f * clampf (1200.0f / f, 0.15f, 1.0f);
                for (int i = 0; i < n; ++i)
                {
                    float l = 0, r = 0;
                    for (int u = 0; u < nUni; ++u)
                    {
                        ph[u] += f * det[u] * inv; if (ph[u] >= 1) ph[u] -= 1;
                        const float o = fsin (4.0f + fold * fsin (ph[u]) + 0.06f);
                        l += o * gl[u]; r += o * gr[u];
                    }
                    L[i] = fL.lp (l); R[i] = fR.lp (r);
                }
            }
        }
    }

    void table (float* L, float* R, int n, float f, const LayerSettings& s, float sr, float inv)
    {
        const auto& w = Wavetables::get(); const int t0 = sound - 8; unison (5, 1 + 22 * s.width, s.width);
        aux += 0.13f * (float) n * inv; if (aux >= 1) aux -= 1;
        const float pos = clampf (s.shape + 0.02f * fsin (aux), 0, 1) * (Wavetables::Frames - 1.001f); const int f0 = (int) pos; const float mix = pos - (float) f0; const int lv = Wavetables::level (f, sr); const float* a = w.at (t0, f0, lv); const float* b = w.at (t0, f0 + 1, lv);
        const float fc = cutoff (s.colour, f, sr) * (0.6f + 0.4f * vel); fL.set (fc, 0.75f, sr); fR.set (fc, 0.75f, sr);
        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0; for (int u = 0; u < nUni; ++u) { const float o = w.read (a, b, mix, ph[u]); ph[u] += std::min (0.45f, f * det[u] * inv); if (ph[u] >= 1) ph[u] -= 1; l += o * gl[u]; r += o * gr[u]; }
            L[i] = fL.lp (l); R[i] = fR.lp (r);
        }
    }

    void string (float* L, float* R, int n, float f, const LayerSettings& s, float sr)
    {
        static const float life[11] = { 0.9f, 1.6f, 1.5f, 1.0f, 0.22f, 1.2f, 2.0f, 0.30f, 2.6f, 0.8f, 0.45f }, damp[11] = { 0.42f, 0.16f, 0.30f, 0.12f, 0.5f, 0.06f, 0.10f, 0.34f, 0.02f, 0.18f, 0.14f }; const int k0 = stringRow(); const bool buzz = sound == 9, clav = sound == 12;
        const float t60 = std::max (0.05f, s.decay * life[k0] * 1.5f);
        const float g = std::pow (10.0f, -3.0f / (f * t60)), d = clampf (damp[k0] * (1.5f - s.colour), 0.02f, 0.5f);
        const float len = clampf (sr / f - d, 4.0f, (float) kDelay - 6.0f); const int il = (int) len; const float fr = len - (float) il;
        const float bend = 1.0f + s.shape * 0.6f;
        for (int i = 0; i < n; ++i)
        {
            auto at = [&] (int k) { return dl[(size_t) ((wr - k) & (kDelay - 1))]; };
            const float y0 = at (il - 1), y1 = at (il), y2 = at (il + 1), y3 = at (il + 2);      // third-order Lagrange
            const float a = fr + 1, x = y0 * (-(a - 1) * (a - 2) * (a - 3) / 6) + y1 * (a * (a - 2) * (a - 3) * 0.5f) + y2 * (-a * (a - 1) * (a - 3) * 0.5f) + y3 * (a * (a - 1) * (a - 2) / 6);
            float y = g * ((1 - d) * x + d * ksPrev); ksPrev = x; if (buzz) { const float lim = 0.16f + 0.25f * (1 - s.shape); if (y > lim) y = lim + (y - lim) * 0.35f; }
            dl[(size_t) (wr & (kDelay - 1))] = y; wr = (wr + 1) & (kDelay - 1);
            // Shape adds body: a slightly later tap gives a second pickup and stereo width
            const float tap = at (std::max (2, (int) (len * (0.18f + 0.2f * s.shape))));
            if (clav) { const float o = x - at (std::max (2, il / 2)); aux += 0.35f * (o - aux); L[i] = (o + aux * s.width * 0.3f) * bend; R[i] = (o - aux * s.width * 0.3f) * bend; continue; }
            L[i] = (x + tap * s.width * 0.6f) * bend; R[i] = (x - tap * s.width * 0.6f) * bend;
        }
    }

    void pluckElectric (float* L, float* R, int n, float f, const LayerSettings& s, float sr, float inv, float dt)
    {
        const float dc1 = std::exp (-dt / std::max (0.01f, 0.05f + 0.30f * s.shape * std::min (2.0f, s.decay)));
        if (sound == 5)
        {
            unison (3, 2 + 10 * s.width, s.width);
            const float i0 = modEnv * (0.15f + 0.9f * s.colour) * vel * clampf (2600.0f / f, 0.15f, 1.0f); modEnv *= dc1; const float i1 = modEnv * (0.15f + 0.9f * s.colour) * vel * clampf (2600.0f / f, 0.15f, 1.0f);
            for (int i = 0; i < n; ++i)
            {
                float l = 0, r = 0; const float idx = lerp (i0, i1, (float) i / (float) n);
                for (int u = 0; u < 3; ++u) { const float d = f * det[u] * inv; const float o = fsin (ph[u] + 2.0f + idx * fsin (ph2[u])); ph[u] += d; if (ph[u] >= 1) ph[u] -= 1; ph2[u] += d * 2; ph2[u] -= std::floor (ph2[u]); l += o * gl[u]; r += o * gr[u]; }
                L[i] = l; R[i] = r;
            }
        }
        else if (sound == 6)
        {
            unison (5, 5 + 18 * s.width, s.width);
            const float fc = clampf (cutoff (s.colour * 0.55f, f, sr) * (1.0f + 14.0f * modEnv * modEnv * vel), 40, sr * 0.45f); modEnv *= dc1;
            fL.set (fc, 1.3f, sr); fR.set (fc, 1.3f, sr);
            for (int i = 0; i < n; ++i)
            {
                float l = 0, r = 0;
                for (int u = 0; u < nUni; ++u) { const float d = std::min (0.45f, f * det[u] * inv), o = 2 * ph[u] - 1 - polyBlep (ph[u], d); ph[u] += d; if (ph[u] >= 1) ph[u] -= 1; l += o * gl[u]; r += o * gr[u]; }
                L[i] = fL.lp (l); R[i] = fR.lp (r);
            }
        }
        else
        {
            static const float R3[3][4] = { { 1, 3.98f, 9.2f, 2.0f }, { 1, 5.6f, 11.3f, 2.0f }, { 1, 2.0f, 3.01f, 4.02f } }, V3[3][4] = { { 1, 0.35f, 0.16f, 0.12f }, { 1, 0.30f, 0.12f, 0.05f }, { 0.9f, 0.55f, 0.34f, 0.18f } }, D3[3][4] = { { 1, 0.22f, 0.07f, 0.4f }, { 1.4f, 0.14f, 0.05f, 0.3f }, { 1.6f, 0.9f, 0.5f, 0.35f } };
            const int m0 = sound == 14 ? 1 : sound == 15 ? 2 : 0; const float* ratio = R3[m0]; const float* lev = V3[m0]; const float* dk = D3[m0];
            for (int k = 0; k < 4; ++k) if (f * ratio[k] < sr * 0.45f)
            {
                const float g0 = amp[k], g1 = g0 * std::exp (-dt / (0.35f * s.decay * dk[k] + 0.005f)); amp[k] = g1;
                const float lv = lev[k] * (k == 0 ? 1.0f : 2.0f * s.colour * (0.4f + 0.6f * vel)), p = (k & 1 ? 1.0f : -1.0f) * s.width * (k ? 0.7f : 0.0f);
                const float r0 = ratio[k] * (1 + (k == 3 ? s.shape : 0.0f));
                for (int i = 0; i < n; ++i) { ph[k] += f * r0 * inv; ph[k] -= std::floor (ph[k]); const float o = fsin (ph[k]) * lerp (g0, g1, (float) i / (float) n) * lv; if (k == 0) { L[i] = o; R[i] = o; } else { L[i] += o * (1 - p); R[i] += o * (1 + p); } }
            }
        }
    }

    void bass (float* L, float* R, int n, float f, const LayerSettings& s, float sr, float inv, float dt)
    {
        const float fc = cutoff (s.colour, f * 2, sr);
        switch (sound)
        {
            case 0: for (int i = 0; i < n; ++i) { ph[0] += f * inv; if (ph[0] >= 1) ph[0] -= 1; const float x = fsin (ph[0]); L[i] = R[i] = softClip (x * (1 + 2.5f * s.shape) + 0.12f * s.colour * fsin (ph[0] * 2)); } break;
            case 1:
                fL.set (fc, 0.8f, sr);
                for (int i = 0; i < n; ++i) { ph[0] += f * inv; if (ph[0] >= 1) ph[0] -= 1; const float tri = 4 * std::fabs (ph[0] - 0.5f) - 1, sq = (ph[0] < 0.5f ? 1.0f : -1.0f) + polyBlep (ph[0], f * inv) - polyBlep (ph[0] >= 0.5f ? ph[0] - 0.5f : ph[0] + 0.5f, f * inv);
                    L[i] = R[i] = fL.lp (tri * 1.1f + sq * 0.45f * s.shape); }
                break;
            case 2:
                unison (3, 10 + 40 * s.shape, s.width); fL.set (fc, 1.0f, sr); fR.set (fc, 1.0f, sr);
                for (int i = 0; i < n; ++i) { float l = 0, r = 0; for (int u = 0; u < 3; ++u) { const float d = f * det[u] * inv, o = 2 * ph[u] - 1 - polyBlep (ph[u], d); ph[u] += d; if (ph[u] >= 1) ph[u] -= 1; l += o * gl[u]; r += o * gr[u]; }
                    ph2[0] += f * inv; if (ph2[0] >= 1) ph2[0] -= 1; const float b = fsin (ph2[0]) * 0.5f; L[i] = fL.lp (l) + b; R[i] = fR.lp (r) + b; }
                break;
            case 3:
            {
                const float idx = (0.1f + 0.5f * s.shape) * (0.5f + s.colour); fL.set (fc * 1.6f, 0.8f, sr);
                for (int i = 0; i < n; ++i) { ph[0] += f * inv; if (ph[0] >= 1) ph[0] -= 1; const float m = fsin (ph[0] * 1.0f + 0.12f * fsin (ph[0] * 2)); L[i] = R[i] = fL.lp (fsin (ph[0] + 2 + idx * m + idx * 0.4f * fsin (ph[0] * 3))); }
                break;
            }
            case 4:
            {
                const float drop = 1.0f + (1.5f + 2 * s.shape) * std::exp (-t / 0.028f), f2 = f * drop;
                for (int i = 0; i < n; ++i) { ph[0] += f2 * inv; ph[0] -= std::floor (ph[0]); L[i] = R[i] = softClip (fsin (ph[0]) * (1.2f + 4 * s.colour)) * 0.95f; }
                break;
            }
            case 5:
                fL.set (fc * 1.4f, 0.8f, sr);
                for (int i = 0; i < n; ++i) { const float d = f * inv, pw = 0.5f - 0.4f * s.shape; ph[0] += d; if (ph[0] >= 1) ph[0] -= 1; const float q = ph[0] + 1 - pw; L[i] = R[i] = fL.lp (((ph[0] < pw ? 1.0f : -1.0f) + polyBlep (ph[0], d) - polyBlep (q >= 1 ? q - 1 : q, d) - (2 * pw - 1)) * 0.8f); }
                break;
            case 6:
            {
                const float env = std::exp (-t / (0.08f + 0.35f * s.shape)); fL.set (clampf (cutoff (s.colour * 0.5f, f * 2, sr) * (1 + 9 * env * vel), 40, sr * 0.45f), 2.6f, sr);
                for (int i = 0; i < n; ++i) { const float d = f * inv; ph[0] += d; if (ph[0] >= 1) ph[0] -= 1; ph2[0] = ph[0]; L[i] = R[i] = softClip (fL.lp ((2 * ph[0] - 1 - polyBlep (ph[0], d)) * 0.8f) + 0.35f * fsin (ph2[0])); }
                break;
            }
            case 8:
            {
                // Acid: saw into a screaming filter
                const float env = std::exp (-t / (0.06f + 0.4f * s.shape)); fL.set (clampf (cutoff (s.colour * 0.42f, f * 2, sr) * (1 + 14 * env * vel), 40, sr * 0.44f), 7.0f, sr);
                for (int i = 0; i < n; ++i) { const float d = f * inv; ph[0] += d; if (ph[0] >= 1) ph[0] -= 1; L[i] = R[i] = softClip (fL.lp ((2 * ph[0] - 1 - polyBlep (ph[0], d)) * 0.5f) * 1.6f); }
                break;
            }
            case 9:
            {
                // Hoover: three detuned pulse-saws with a falling pitch start
                unison (5, 18 + 40 * s.shape, std::max (0.3f, s.width)); const float f2 = f * (1 + 0.5f * std::exp (-t / 0.06f)); fL.set (fc * 2, 0.9f, sr); fR.set (fc * 2, 0.9f, sr); aux += 5.1f * (float) n * inv; aux -= std::floor (aux);
                for (int i = 0; i < n; ++i) { float l = 0, r = 0; for (int u = 0; u < 5; ++u) { const float d = f2 * det[u] * inv, pw = 0.5f + 0.35f * fsin (aux + 0.2f * (float) u); ph[u] += d; if (ph[u] >= 1) ph[u] -= 1; const float q = ph[u] + 1 - pw, q2 = q >= 1 ? q - 1 : q; const float o = (2 * ph[u] - 1 - polyBlep (ph[u], d)) - (2 * q2 - 1 - polyBlep (q2, d)); l += o * gl[u]; r += o * gr[u]; } L[i] = fL.lp (l * 0.7f); R[i] = fR.lp (r * 0.7f); }
                break;
            }
            case 10: { const float idx = (0.04f + 0.4f * s.colour) * (0.35f + 0.65f * std::exp (-t / 0.25f)); for (int i = 0; i < n; ++i) { ph[0] += f * inv; if (ph[0] >= 1) ph[0] -= 1; L[i] = R[i] = fsin (ph[0] + 2 + idx * fsin (ph[0] * (s.shape < 0.5f ? 1.0f : 2.0f))); } break; }
            case 11:
            {
                const float env = std::exp (-t / (0.05f + 0.2f * s.shape)); fL.set (clampf (cutoff (s.colour * 0.55f, f * 2, sr) * (0.4f + 7 * env * vel), 40, sr * 0.45f), 1.1f, sr);
                for (int i = 0; i < n; ++i) { const float d = f * inv; ph[0] += d; if (ph[0] >= 1) ph[0] -= 1; const float q = ph[0] >= 0.5f ? ph[0] - 0.5f : ph[0] + 0.5f, sq = (ph[0] < 0.5f ? 1.0f : -1.0f) + polyBlep (ph[0], d) - polyBlep (q, d); L[i] = R[i] = fL.lp (sq * 0.7f + (2 * ph[0] - 1 - polyBlep (ph[0], d)) * 0.4f) + 0.25f * fsin (ph[0]); }
                break;
            }
            case 12:
            {
                const float sw = 0.5f + 0.5f * fsin (t * (1.5f + 5 * s.shape)); form[0].set (lerp (300, 850, sw), 5, sr); form[1].set (lerp (750, 1900, sw) * (0.7f + 0.6f * s.colour), 7, sr);
                for (int i = 0; i < n; ++i) { const float d = f * inv; ph[0] += d; if (ph[0] >= 1) ph[0] -= 1; const float x = 2 * ph[0] - 1 - polyBlep (ph[0], d); L[i] = R[i] = softClip (form[0].bpn (x) * 2.0f + form[1].bpn (x) * 1.5f + 0.5f * fsin (ph[0])); }
                break;
            }
            case 13:
                unison (7, 24 + 60 * s.shape, std::max (0.6f, s.width)); fL.set (fc * 1.3f, 0.9f, sr); fR.set (fc * 1.3f, 0.9f, sr);
                for (int i = 0; i < n; ++i) { float l = 0, r = 0; for (int u = 0; u < 7; ++u) { const float d = f * det[u] * inv, o = 2 * ph[u] - 1 - polyBlep (ph[u], d); ph[u] += d; if (ph[u] >= 1) ph[u] -= 1; l += o * gl[u]; r += o * gr[u]; } aux2 += f * inv; if (aux2 >= 1) aux2 -= 1; const float b0 = fsin (aux2) * 0.6f; L[i] = fL.lp (l) + b0; R[i] = fR.lp (r) + b0; }
                break;
            case 14:
            {
                const float click = std::exp (-t / 0.004f) * (0.3f + 1.2f * s.colour);
                for (int i = 0; i < n; ++i) { ph[0] += f * (1 + 3 * std::exp (-t / 0.012f)) * inv; ph[0] -= std::floor (ph[0]); L[i] = R[i] = softClip (fsin (ph[0]) * (1 + 1.5f * s.shape)) + click * rng.bi() * 0.5f; }
                break;
            }
            case 15:
                fL.set (fc * 2, 0.8f, sr); for (int i = 0; i < n; ++i) { ph[0] += f * inv; if (ph[0] >= 1) ph[0] -= 1; L[i] = R[i] = fL.lp (fsin (4 + (0.25f + 1.6f * s.shape) * fsin (ph[0]) + 0.08f)) * 0.8f + 0.35f * fsin (ph[0]); }
                break;
            default:
            {
                // Donk: a hard FM pipe hit over a sine
                const float env = std::exp (-t / (0.018f + 0.07f * s.shape)), idx = (0.4f + 1.4f * s.colour) * env * vel, body = 0.55f + 0.45f * std::exp (-t / 0.12f);
                for (int i = 0; i < n; ++i) { ph[0] += f * inv; ph[0] -= std::floor (ph[0]); ph2[0] += f * 2.0f * inv; ph2[0] -= std::floor (ph2[0]);
                    L[i] = R[i] = (fsin (ph2[0] + 2 + idx * fsin (ph[0] * 3)) * 0.55f * env * 1.6f + fsin (ph[0]) * 0.8f) * body; }
            }
        }
        (void) dt;
    }

    void vocal (float* L, float* R, int n, float f, const LayerSettings& s, float sr, float inv, float dt)
    {
        static const float F[9][5] = { { 800, 1200, 2900, 3900, 4950 }, { 480, 1950, 2800, 3700, 4950 }, { 290, 2240, 3000, 3900, 4950 }, { 450, 830, 2830, 3800, 4950 }, { 330, 720, 2700, 3800, 4950 },
                                       { 740, 1750, 2700, 3800, 4950 }, { 640, 1190, 2600, 3700, 4950 }, { 500, 1350, 1700, 3400, 4600 }, { 270, 1000, 2300, 3400, 4600 } };
        static const float G[9][5] = { { 1, 0.55f, 0.16f, 0.13f, 0.05f }, { 1, 0.45f, 0.26f, 0.12f, 0.05f }, { 1, 0.36f, 0.24f, 0.14f, 0.05f }, { 1, 0.42f, 0.09f, 0.08f, 0.03f }, { 1, 0.28f, 0.06f, 0.05f, 0.02f }, { 1, 0.5f, 0.2f, 0.12f, 0.05f }, { 1, 0.45f, 0.12f, 0.1f, 0.04f }, { 1, 0.5f, 0.4f, 0.08f, 0.03f }, { 1, 0.06f, 0.03f, 0.02f, 0.01f } };
        static const float B[5] = { 85, 100, 130, 150, 190 };
        float va = 0, vb = 0, mix = 0;
        if (sound < 5) va = vb = (float) sound;
        else if (sound == 5) { va = 0; vb = 3; mix = 0.45f; }
        else if (sound == 6) { const float x = 1 - std::exp (-t / 0.16f); if (x < 0.5f) { va = 4; vb = 0; mix = x * 2; } else { va = 0; vb = 2; mix = (x - 0.5f) * 1.6f; } }
        else if (sound >= 8 && sound <= 11) va = vb = (float) (sound - 3);
        else if (sound == 13) { va = 0; vb = 2; mix = 0.25f; }
        else if (sound == 14 || sound == 15) { static const int seq[6] = { 4, 0, 2, 5, 3, 1 }; const float q = t * (sound == 14 ? 4.2f : 1.6f); const int k = (int) q; mix = clampf ((q - (float) k) * 3.0f, 0, 1); va = (float) seq[k % 6]; vb = (float) seq[(k + 1) % 6]; }
        const bool airy = sound == 7 || sound == 15, robot = sound == 12;
        const float shift = std::exp2 ((s.shape - 0.5f) * 1.5f + (sound == 13 ? 0.42f : 0.0f)), bright = 0.3f + 1.4f * s.colour;
        const int ia = (int) va, ib = (int) vb;
        float g[5];
        for (int k = 0; k < 5; ++k)
        {
            float fr = lerp (F[ia][k], F[ib][k], mix) * shift; if (k == 0) fr = std::max (fr, f * 1.01f);
            g[k] = lerp (G[ia][k], G[ib][k], mix) * (k == 0 ? 1.0f : std::pow (bright, 0.6f + 0.35f * (float) k)) * (fr < sr * 0.44f ? 1.0f : 0.0f);
            const float q = std::max (1.5f, fr / (B[k] * shift * (robot ? 0.7f : 1.25f))); form[k].set (fr, q, sr); mv[k].set (fr * 1.012f, q, sr);
        }
        const bool choir = sound == 5; unison (choir ? 5 : robot ? 1 : 3, choir ? 24 : 7, s.width);
        const float breath = airy ? 1.0f : robot ? 0.0f : 0.05f + 0.05f * s.colour, tone = airy ? 0.12f : 1.0f;
        op1.setHz (900 + 5200 * s.colour * s.colour, sr); op2.a = op1.a;
        const float scoop = sound == 6 ? 1.0f - 0.05f * std::exp (-t / 0.05f) : 1.0f;
        const float vib = robot ? 0.0f : clampf ((t - 0.25f) / 0.6f, 0, 1) * 0.0075f;
        for (int i = 0; i < n; ++i)
        {
            aux += 5.4f * inv; if (aux >= 1) aux -= 1;
            float l = 0, r = 0;
            for (int u = 0; u < nUni; ++u)
            {
                const float d = std::min (0.4f, f * scoop * det[u] * (1 + vib * fsin (aux + 0.21f * (float) u)) * inv);
                const float o = 2 * ph[u] - 1 - polyBlep (ph[u], d); ph[u] += d; if (ph[u] >= 1) ph[u] -= 1;
                l += o * gl[u]; r += o * gr[u];
            }
            const float nz = rng.bi() * breath;
            l = op1.lp (l) * tone + nz; r = op2.lp (r) * tone + (choir || airy ? rng.bi() * breath : nz);
            float yl = 0, yr = 0;
            for (int k = 0; k < 5; ++k) { yl += form[k].bpn (l) * g[k]; yr += mv[k].bpn (r) * g[k]; }
            L[i] = yl * 2.2f; R[i] = yr * 2.2f;
        }
        (void) dt;
    }

    void bells (float* L, float* R, int n, float f, const LayerSettings& s, float sr, float inv, float dt)
    {
        const Bell& b = bell (sound); const float m0 = modEnv; modEnv *= std::exp (-dt / b.md); const float m1 = modEnv;
        for (int i = 0; i < n; ++i) L[i] = R[i] = 0;
        for (int k = 0; k < 4; ++k)
        {
            const float ratio = b.r[k] * (k == 0 ? 1.0f : 1.0f + (s.shape - 0.45f) * 0.03f * (float) k);
            if (f * ratio > sr * 0.44f) continue;
            const float g0 = amp[k], g1 = b.dec[k] >= 1 ? g0 : g0 * std::exp (-dt * (1 / b.dec[k] - 1) * 4.6f / std::max (0.1f, s.decay)); amp[k] = g1;
            const float lv = b.g[k] * (k == 0 ? 1.0f : 0.25f + 1.5f * s.colour);
            const float mi = b.mi[k] * (0.3f + 1.2f * s.colour) * (0.35f + 0.65f * vel) * clampf (sr * 0.36f / (f * (ratio + b.mr[k] * 2)), 0.0f, 1.0f) * 0.32f * (0.5f + 1.1f * s.shape);
            const float p = (k == 0 ? 0.0f : ((k & 1) ? 1.0f : -1.0f)) * s.width * 0.75f, d = f * ratio * inv, dm = f * b.mr[k] * inv, beat = 0.7f * s.width * inv;
            for (int i = 0; i < n; ++i)
            {
                const float x = (float) i / (float) n;
                ph[k] += d; ph[k] -= std::floor (ph[k]); ph2[k] += dm; ph2[k] -= std::floor (ph2[k]); aux2 += k == 0 ? beat : 0.0f; if (aux2 >= 1) aux2 -= 1;
                const float md = mi > 0 ? mi * lerp (m0, m1, x) * fsin (ph2[k]) : 0.0f, a = lerp (g0, g1, x) * lv;
                const float o = fsin (ph[k] + 2 + md) * a, o2 = k == 0 ? fsin (ph[k] + aux2 + 2 + md) * a : o;    // slow beat between channels on the fundamental
                L[i] += (k == 0 ? o : o * (1 - p)); R[i] += (k == 0 ? lerp (o, o2, 0.5f * s.width) : o * (1 + p));
            }
        }
    }

    void sampler (float* L, float* R, int n, float f, const LayerSettings& s, float sr)
    {
        if (smp == nullptr || smp->len < 8) { for (int i = 0; i < n; ++i) L[i] = R[i] = 0; return; }
        const double inc = (double) f / smp->root * smp->sr / sr; fL.set (cutoff (0.25f + 0.75f * s.colour, f, sr), 0.71f, sr);
        for (int i = 0; i < n; ++i) { const float x = fL.lp (smp->read (pos)); pos += inc; L[i] = R[i] = x * 1.1f; }
        t += (float) n / sr;
    }
};
} // namespace prism
