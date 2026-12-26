#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace prism
{
constexpr int kTick = 32;       // control-rate chunk, in samples
constexpr int kTones = 6;       // notes per chord
constexpr int kLayers = 5;      // Synth, Pluck, Bass, Vocal, Bells
constexpr int kColumns = 6;     // the five layers plus Grains
constexpr int kVoices = 48;     // chord notes sounding at once
constexpr int kModes = 16;      // partials per resonator
constexpr int kGrains = 14;     // grains per chord note
constexpr int kRoutes = 32;
constexpr int kLfos = 4;
constexpr int kEnvs = 3;
constexpr int kDrawn = 32;       // points in a drawn LFO
constexpr int kSeqSteps = 16;
constexpr int kProg = 8;
constexpr int kFx = 8;
constexpr int kNoTone = -128;
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-7f)); }
inline float midiToHz (float n) { return 440.0f * std::exp2 ((n - 69.0f) / 12.0f); }
inline float hzToMidi (float hz) { return 69.0f + 12.0f * std::log2 (hz / 440.0f); }

// The engine is compiled with fast maths, where isfinite() is optimised away, so test the bits.
inline bool finiteBits (float x)
{
    uint32_t u; std::memcpy (&u, &x, 4);
    return (u & 0x7f800000u) != 0x7f800000u;
}

struct Rng
{
    uint32_t s = 0x9e3779b9u;
    explicit Rng (uint32_t seed = 1) { setSeed (seed); }
    void setSeed (uint32_t seed) { s = seed * 2654435761u + 0x9e3779b9u; if (s == 0) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float bi() { return uni() * 2.0f - 1.0f; }
    int range (int n) { return n <= 0 ? 0 : (int) (next() % (uint32_t) n); }
    bool chance (float p) { return uni() < p; }
    float gauss()
    {
        const float u = std::max (1.0e-6f, uni()), v = uni();
        return std::sqrt (-2.0f * std::log (u)) * std::cos (kTwoPi * v);
    }
};

// sine of a phase given in turns; error below 0.0002 for any non-negative phase
inline float fsin (float t)
{
    t -= std::floor (t);
    float x = t < 0.5f ? t : t - 1.0f;               // -0.5 .. 0.5
    x = x > 0.25f ? 0.5f - x : (x < -0.25f ? -0.5f - x : x);
    const float a = x * kTwoPi, a2 = a * a;
    return a * (1.0f + a2 * (-0.16666654f + a2 * (0.0083321608f - a2 * 0.00019515296f)));
}
inline float fcos (float t) { return fsin (t + 0.25f); }

inline float fastLog2 (float x)
{
    union { float f; uint32_t i; } v { x };
    const float e = (float) (int) ((v.i >> 23) & 255) - 128.0f;
    v.i = (v.i & 0x007fffffu) | 0x3f800000u;
    return e + ((-0.33582878f * v.f + 2.0f) * v.f - 0.65871759f);
}

inline float softClip (float x)
{
    x = clampf (x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

inline float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// state variable filter (trapezoidal)
struct Svf
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1, s1 = 0, s2 = 0;
    void set (float hz, float q, float sr)
    {
        const float g = std::tan (kPi * clampf (hz, 12.0f, sr * 0.46f) / sr);
        k = 1.0f / q; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline void tick (float x, float& lp, float& bp)
    {
        const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2; lp = v2; bp = v1;
    }
    inline float lp (float x) { float l, b; tick (x, l, b); return l; }
    inline float hp (float x) { float l, b; tick (x, l, b); return x - k * b - l; }
    inline float bpn (float x) { float l, b; tick (x, l, b); return b * k; }   // unity at centre
    void reset() { s1 = s2 = 0; }
};

struct OnePole
{
    float a = 1, z = 0;
    void setHz (float hz, float sr) { a = 1.0f - std::exp (-kTwoPi * std::min (hz, sr * 0.45f) / sr); }
    inline float lp (float x) { z += a * (x - z); return z; }
    inline float hp (float x) { z += a * (x - z); return x - z; }
};

struct Adsr
{
    enum Stage { Idle, Attack, Decay, Release };
    Stage st = Idle; float v = 0, ca = 0, cd = 0, cr = 0, sus = 1;
    void set (float a, float d, float s, float r, float sr)
    {
        ca = 1.0f - std::exp (-1.5f / (std::max (0.0008f, a) * sr));
        cd = 1.0f - std::exp (-4.6f / (std::max (0.002f, d) * sr));
        cr = 1.0f - std::exp (-4.6f / (std::max (0.004f, r) * sr));
        sus = s;
    }
    void on() { st = Attack; }
    void off() { if (st != Idle) st = Release; }
    void kill() { st = Idle; v = 0; }
    inline float next()
    {
        switch (st)
        {
            case Attack:  v += ca * (1.2872f - v); if (v >= 1.0f) { v = 1.0f; st = Decay; } break;
            case Decay:   v += cd * (sus - v); break;
            case Release: v -= cr * v; if (v < 1.0e-4f) { v = 0; st = Idle; } break;
            default: v = 0; break;
        }
        return v;
    }
    bool active() const { return st != Idle && ! (st == Decay && sus < 1.0e-4f && v < 1.0e-4f); }
};

// in-place complex radix-2 FFT, used by the spectral delay and the visualiser
struct Fft
{
    int n = 0; std::vector<float> c, s; std::vector<int> rev;
    void init (int size)
    {
        n = size; c.resize ((size_t) n / 2); s.resize ((size_t) n / 2); rev.resize ((size_t) n);
        for (int i = 0; i < n / 2; ++i) { c[(size_t) i] = (float) std::cos (2.0 * 3.141592653589793 * i / n); s[(size_t) i] = (float) std::sin (2.0 * 3.141592653589793 * i / n); }
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
    }
    void run (float* re, float* im, bool inverse) const
    {
        for (int i = 0; i < n; ++i) { const int r = rev[(size_t) i]; if (r > i) { std::swap (re[i], re[r]); std::swap (im[i], im[r]); } }
        const float sg = inverse ? 1.0f : -1.0f;
        for (int len = 2; len <= n; len <<= 1)
        {
            const int h = len >> 1, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < h; ++j)
                {
                    const float wr = c[(size_t) (j * step)], wi = sg * s[(size_t) (j * step)];
                    const float xr = re[i + j + h] * wr - im[i + j + h] * wi, xi = re[i + j + h] * wi + im[i + j + h] * wr;
                    re[i + j + h] = re[i + j] - xr; im[i + j + h] = im[i + j] - xi;
                    re[i + j] += xr; im[i + j] += xi;
                }
        }
        if (inverse) { const float g = 1.0f / (float) n; for (int i = 0; i < n; ++i) { re[i] *= g; im[i] *= g; } }
    }
};
} // namespace prism
