#pragma once
#include "Common.h"

namespace prism
{
struct DelayLine
{
    std::vector<float> d; int mask = 0, w = 0;
    void init (int n) { int s = 1; while (s < n + 8) s <<= 1; d.assign ((size_t) s, 0.0f); mask = s - 1; w = 0; }
    void clear() { std::fill (d.begin(), d.end(), 0.0f); }
    inline void push (float x) { d[(size_t) w] = x; w = (w + 1) & mask; }
    inline float at (int k) const { return d[(size_t) ((w - k) & mask)]; }
    inline float read (float k) const { const int i = (int) k; const float f = k - (float) i; return at (i) + f * (at (i + 1) - at (i)); }
};

// Reverb whose tail feeds a pitch shifter, so each pass climbs by the chosen interval.
struct ShimmerReverb
{
    static constexpr int N = 8;
    DelayLine line[N], ap[4], shift[2], pre; OnePole damp[N], low[N], stone[2]; float sr = 48000, lfo = 0, grain[2] = { 0, 0 }; float sizeS = 0.6f, fb[N] {};
    void prepare (float rate)
    {
        sr = rate; for (auto& l : line) l.init ((int) (sr * 0.17f)); for (auto& a : ap) a.init ((int) (sr * 0.03f)); for (auto& s : shift) s.init ((int) (sr * 0.12f)); pre.init ((int) (sr * 0.1f)); reset();
    }
    void reset() { for (auto& l : line) l.clear(); for (auto& a : ap) a.clear(); for (auto& s : shift) s.clear(); pre.clear(); for (auto& o : damp) o.z = 0; for (auto& o : low) o.z = 0; for (auto& o : stone) o.z = 0; std::fill (fb, fb + N, 0.0f); }

    void process (float* L, float* R, int n, float size, float decay, float shimmer, float semis, float tone, float mix)
    {
        static const float base[N] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0719f, 0.0797f }, apT[4] = { 0.0047f, 0.0036f, 0.0127f, 0.0093f };
        sizeS += (size - sizeS) * 0.02f; const float sz = 0.35f + 1.45f * sizeS;
        const float fDamp = 900.0f * std::exp2 (tone * 4.3f), ratio = std::exp2 (semis / 12.0f), win = 0.085f * sr;
        float g[N], len[N];
        for (int i = 0; i < N; ++i) { damp[i].setHz (fDamp, sr); low[i].setHz (90, sr); len[i] = base[i] * sz * sr; g[i] = std::pow (10.0f, -3.0f * len[i] / (decay * sr)); }
        for (auto& s : stone) s.setHz (std::min (9000.0f, fDamp * 1.3f), sr);
        const float dry = std::cos (mix * kPi * 0.5f), wet = std::sin (mix * kPi * 0.5f) * 0.9f, sh = shimmer * 0.62f, keep = 1.0f - 0.45f * shimmer;
        for (int s = 0; s < n; ++s)
        {
            lfo += 0.37f / sr; if (lfo >= 1) lfo -= 1;
            pre.push (0.5f * (L[s] + R[s])); float x = pre.at ((int) (0.012f * sr));
            for (int a = 0; a < 4; ++a) { const float d = ap[a].at ((int) (apT[a] * sr)), v = x + 0.62f * d; ap[a].push (v); x = d - 0.62f * v; }
            float o[N], sum = 0;
            for (int i = 0; i < N; ++i)
            {
                const float m = len[i] + (i < 4 ? 6.0f : 3.5f) * fsin (lfo * (1 + (float) (i % 3)) + 0.13f * (float) i) + 8.0f;
                float y = line[i].read (m); y = damp[i].lp (y); y -= low[i].lp (y); o[i] = y * g[i]; sum += o[i];
            }
            sum *= 2.0f / N;                                                   // Householder feedback
            // two overlapping read heads per channel form the pitch shifter
            float up[2];
            for (int c = 0; c < 2; ++c)
            {
                shift[c].push (c == 0 ? o[0] + o[2] + o[4] : o[1] + o[3] + o[5]);
                grain[c] += (ratio - 1) / win; if (grain[c] >= 1) grain[c] -= 1;
                const float p1 = grain[c], p2 = p1 < 0.5f ? p1 + 0.5f : p1 - 0.5f;
                const float w1 = 1 - std::fabs (2 * p1 - 1), w2 = 1 - w1;
                up[c] = stone[c].lp (shift[c].read ((1 - p1) * win + 2) * std::sqrt (w1) + shift[c].read ((1 - p2) * win + 2) * std::sqrt (w2)) * 0.62f;
            }
            for (int i = 0; i < N; ++i) line[i].push (softClip ((o[i] - sum) * keep + x * 0.42f + (i & 1 ? up[1] : up[0]) * sh * g[i] * ((i & 2) ? 1.0f : -1.0f)));
            const float wl = o[0] + o[2] - o[4] + o[6] + up[0] * shimmer * 0.7f, wr = o[1] + o[3] - o[5] + o[7] + up[1] * shimmer * 0.7f;
            L[s] = L[s] * dry + wl * wet; R[s] = R[s] * dry + wr * wet;
        }
    }
};

// Three bands, each compressed from above and lifted from below.
struct Multiband
{
    Svf xl[2][4], xh[2][4], al[2]; float env[3] { 1.0e-4f, 1.0e-4f, 1.0e-4f }, gain[3] { 1, 1, 1 }; float sr = 48000;
    void prepare (float rate)
    {
        sr = rate; for (int c = 0; c < 2; ++c) { for (int i = 0; i < 4; ++i) { xl[c][i].set (120, 0.7071f, sr); xh[c][i].set (2500, 0.7071f, sr); } al[c].set (2500, 0.7071f, sr); }
        reset();
    }
    void reset() { for (int c = 0; c < 2; ++c) { for (auto& f : xl[c]) f.reset(); for (auto& f : xh[c]) f.reset(); al[c].reset(); } for (int b = 0; b < 3; ++b) { env[b] = 1.0e-4f; gain[b] = 1; } }
    void process (float* L, float* R, int n, float depth, float time, float lowDb, float highDb, float outDb)
    {
        static const float at[3] = { 0.030f, 0.014f, 0.007f }, rl[3] = { 0.18f, 0.12f, 0.09f }, mk[3] = { 7.0f, 5.5f, 7.5f }, above[3] = { -24, -26, -30 }, below[3] = { -34, -37, -40 };
        const float out = dbToGain (outDb); float target[3];
        float b[3][2][kTick];
        for (int c = 0; c < 2; ++c)
        {
            float* x = c == 0 ? L : R;
            for (int i = 0; i < n; ++i)
            {
                const float lo = xl[c][1].lp (xl[c][0].lp (x[i])), rest = xl[c][3].hp (xl[c][2].hp (x[i]));
                float l2, b2; al[c].tick (lo, l2, b2); b[0][c][i] = lo - 2 * al[c].k * b2;      // match the upper crossover's phase
                b[1][c][i] = xh[c][1].lp (xh[c][0].lp (rest)); b[2][c][i] = xh[c][3].hp (xh[c][2].hp (rest));
            }
        }
        for (int k = 0; k < 3; ++k)
        {
            float e = 0; for (int i = 0; i < n; ++i) e += b[k][0][i] * b[k][0][i] + b[k][1][i] * b[k][1][i]; e = e / (float) (2 * n) + 1.0e-12f;
            const float tc = (e > env[k] ? at[k] : rl[k]) * time; env[k] += (1 - std::exp (-(float) n / (tc * sr))) * (e - env[k]);
            const float db = 10.0f * std::log10 (env[k] + 1.0e-12f); float g = 0;
            if (db > above[k]) g = (above[k] - db) * 0.85f;
            else if (db < below[k]) g = std::min (18.0f, (below[k] - db) * 0.55f) * clampf ((db + 82) / 18, 0, 1);
            target[k] = dbToGain (depth * (g + mk[k]) + (k == 0 ? lowDb : k == 2 ? highDb : 0.0f)) * out;
        }
        const float s = 1.0f / (float) n;
        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0;
            for (int k = 0; k < 3; ++k) { const float g = gain[k] + (target[k] - gain[k]) * ((float) i + 1) * s * 0.5f; l += b[k][0][i] * g; r += b[k][1][i] * g; }
            L[i] = l; R[i] = r;
        }
        for (int k = 0; k < 3; ++k) gain[k] += (target[k] - gain[k]) * 0.5f;
    }
};

// Every FFT bin has its own delay time, so an echo spreads across the spectrum.
struct SpectralDelay
{
    static constexpr int N = 1024, H = N / 4, B = N / 2 + 1;
    Fft fft; std::vector<float> win, in[2], out[2], re, im; std::vector<float> ringRe[2], ringIm[2]; int frames = 0, frame = 0, fill = 0, wpos = 0; float sr = 48000; Rng rng { 5 };
    float mixS = 0;
    void prepare (float rate)
    {
        sr = rate; fft.init (N); win.resize (N); for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / N);
        frames = (int) (2.6f * sr / H) + 4;
        for (int c = 0; c < 2; ++c) { in[c].assign (N, 0); out[c].assign (N * 2, 0); ringRe[c].assign ((size_t) (frames * B), 0); ringIm[c].assign ((size_t) (frames * B), 0); }
        re.resize (N); im.resize (N); frame = fill = wpos = 0;
    }
    void reset() { if (frames > 0) prepare (sr); }
    void process (float* L, float* R, int n, float secs, float feedback, float spread, float smear, float mix)
    {
        for (int i = 0; i < n; ++i)
        {
            mixS += (mix - mixS) * 0.002f;
            in[0][(size_t) wpos] = L[i]; in[1][(size_t) wpos] = R[i];
            const float wl = out[0][(size_t) fill], wr = out[1][(size_t) fill];
            L[i] += wl * mixS * 1.6f; R[i] += wr * mixS * 1.6f;
            wpos = (wpos + 1) & (N - 1);
            if (++fill == H) { fill = 0; hop (secs, feedback, spread, smear); }
        }
    }
private:
    void hop (float secs, float feedback, float spread, float smear)
    {
        // both channels share one complex transform
        for (int i = 0; i < N; ++i) { const int k = (wpos + i) & (N - 1); re[(size_t) i] = in[0][(size_t) k] * win[(size_t) i]; im[(size_t) i] = in[1][(size_t) k] * win[(size_t) i]; }
        fft.run (re.data(), im.data(), false);
        const float base = std::max (1.0f, secs * sr / H - 3.0f);
        std::array<float, B> lr, li, rr, ri;
        for (int k = 0; k < B; ++k)
        {
            const int m = (N - k) & (N - 1); const float a = re[(size_t) k], b = im[(size_t) k], c = re[(size_t) m], d = im[(size_t) m];
            const float xl[2] = { 0.5f * (a + c), 0.5f * (a + d) }, yl[2] = { 0.5f * (b - d), 0.5f * (c - a) };
            const float pos = std::log2 (1.0f + (float) k) / 9.0f;                        // 0 low .. 1 high
            const float curve = spread >= 0 ? 1 + spread * pos * 1.4f : 1 - spread * (1 - pos) * 1.4f;
            const float jitter = smear > 0 ? smear * 0.5f * rng.bi() : 0.0f;
            for (int c2 = 0; c2 < 2; ++c2)
            {
                const float stereo = c2 == 0 ? 1.0f : 1.0f + 0.03f * std::fabs (spread) * (float) (k & 3);
                const int dly = std::max (1, std::min (frames - 2, (int) (base * curve * stereo * (1 + jitter) + 0.5f)));
                const int rd = (frame - dly + frames) % frames; const size_t ri2 = (size_t) (rd * B + k), wi = (size_t) (frame * B + k);
                float yr = ringRe[c2][ri2], yi = ringIm[c2][ri2];
                if (smear > 0) { const float ph = smear * 0.45f * rng.bi(), cs = fcos (ph + 1), sn = fsin (ph + 1), t = yr * cs - yi * sn; yi = yr * sn + yi * cs; yr = t; }
                // the phase each bin gains over the delay keeps repeats coherent enough for feedback
                ringRe[c2][wi] = (c2 == 0 ? xl[0] : yl[0]) + feedback * yr; ringIm[c2][wi] = (c2 == 0 ? xl[1] : yl[1]) + feedback * yi;
                (c2 == 0 ? lr : rr)[(size_t) k] = yr; (c2 == 0 ? li : ri)[(size_t) k] = yi;
            }
        }
        frame = (frame + 1) % frames;
        for (int k = 0; k < B; ++k)
        {
            re[(size_t) k] = lr[(size_t) k] - ri[(size_t) k]; im[(size_t) k] = li[(size_t) k] + rr[(size_t) k];
            if (k > 0 && k < N / 2) { re[(size_t) (N - k)] = lr[(size_t) k] + ri[(size_t) k]; im[(size_t) (N - k)] = -li[(size_t) k] + rr[(size_t) k]; }
        }
        fft.run (re.data(), im.data(), true);
        for (int c = 0; c < 2; ++c)
        {
            auto& o = out[c]; std::memmove (o.data(), o.data() + H, sizeof (float) * (size_t) (2 * N - H)); std::fill (o.end() - H, o.end(), 0.0f);
            const float* x = c == 0 ? re.data() : im.data(); for (int i = 0; i < N; ++i) o[(size_t) i] += x[i] * win[(size_t) i] * (2.0f / 3.0f);
        }
    }
};

// tanh with first-order antiderivative anti-aliasing; an asymmetric bias adds even harmonics.
struct Saturator
{
    float x1[2] {}, F1[2] {}; OnePole tone[2], dc[2]; float sr = 48000;
    static float lncosh (float x) { const float a = std::fabs (x); return a + std::log1p (std::exp (-2 * a)) - 0.693147f; }
    void prepare (float rate) { sr = rate; reset(); }
    void reset() { for (int c = 0; c < 2; ++c) { x1[c] = 0; F1[c] = 0; tone[c].z = dc[c].z = 0; dc[c].setHz (8, sr); } }
    void process (float* L, float* R, int n, float drive, float even, float toneAmt, float mix)
    {
        const float g = std::exp2 (drive * 5.5f), bias = even * 0.55f, comp = 1.0f / std::pow (g, 0.62f), fc = 700.0f * std::exp2 (toneAmt * 4.8f);
        for (int c = 0; c < 2; ++c)
        {
            tone[c].setHz (fc, sr); float* x = c == 0 ? L : R;
            for (int i = 0; i < n; ++i)
            {
                const float v = x[i] * g * 1.6f + bias, F = lncosh (v), d = v - x1[c];
                const float y = std::fabs (d) > 1.0e-3f ? (F - F1[c]) / d : std::tanh (0.5f * (v + x1[c])); x1[c] = v; F1[c] = F;
                const float w = tone[c].lp (dc[c].hp (y)) * comp * 0.95f; x[i] += (w - x[i]) * mix;
            }
        }
    }
};

struct Chorus
{
    DelayLine d[2]; float ph = 0, sr = 48000;
    void prepare (float rate) { sr = rate; for (auto& x : d) x.init ((int) (0.06f * sr)); }
    void reset() { for (auto& x : d) x.clear(); }
    void process (float* L, float* R, int n, float hz, float depth, float width, float mix)
    {
        const float a = depth * 0.0045f * sr, base = 0.009f * sr;
        for (int i = 0; i < n; ++i)
        {
            ph += hz / sr; if (ph >= 1) ph -= 1; d[0].push (L[i]); d[1].push (R[i]);
            const float l = d[0].read (base + a * (1 + fsin (ph)) ) + d[1].read (base * 1.6f + a * (1 + fsin (ph * 1 + 0.37f))) * 0.6f;
            const float r = d[1].read (base + a * (1 + fsin (ph + 0.5f * width))) + d[0].read (base * 1.6f + a * (1 + fsin (ph + 0.37f + 0.5f * width))) * 0.6f;
            L[i] = L[i] * (1 - 0.4f * mix) + l * mix * 0.62f; R[i] = R[i] * (1 - 0.4f * mix) + r * mix * 0.62f;
        }
    }
};

struct Limiter
{
    float g = 1, rel = 0.9995f; void prepare (float sr) { rel = std::exp (-1.0f / (0.09f * sr)); g = 1; }
    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float p = std::max (std::fabs (L[i]), std::fabs (R[i])), want = p > 0.80f ? 0.80f / p : 1.0f;
            if (want < g) g += (want - g) * 0.35f; else g = 1 - (1 - g) * rel;
            const float l = L[i] * g, r = R[i] * g;
            auto clip = [] (float x) { const float a = std::fabs (x); if (a < 0.8f) return x; const float t = (a - 0.8f) / 0.18f; return (x < 0 ? -1.0f : 1.0f) * (0.8f + 0.18f * t / (1 + t)); };
            L[i] = clip (l); R[i] = clip (r);
        }
    }
};
} // namespace prism
