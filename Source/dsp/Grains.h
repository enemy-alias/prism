#pragma once
#include "Layers.h"

namespace prism
{
// ---- pitch detection: YIN over many windows, then the median of the clear ones --------------------------
struct PitchResult { float hz = 261.6256f, confidence = 0; };

inline PitchResult detectPitch (const float* x, int n, float sr)
{
    PitchResult out; if (n < 512) return out;
    const int dec = std::max (1, (int) (sr / 22050.0f)); const float fs = sr / (float) dec;
    std::vector<float> y ((size_t) (n / dec));
    { OnePole a, b; a.setHz (fs * 0.36f, sr); b.setHz (fs * 0.36f, sr); int j = 0; for (int i = 0; i < n && j < (int) y.size(); ++i) { const float v = b.lp (a.lp (x[i])); if (i % dec == 0) y[(size_t) j++] = v; } }
    const int m = (int) y.size(), W = std::min (1024, m / 3), maxLag = std::min ((int) (fs / 45.0f), W);
    if (maxLag < 32) return out;
    float total = 0; for (float v : y) total = std::max (total, std::fabs (v));
    if (total < 1.0e-5f) return out;
    struct C { float midi, w; }; std::vector<C> cands; float voiced = 0, all = 0;
    const int hops = 48, span = m - W - maxLag; if (span <= 0) return out;
    std::vector<float> d ((size_t) maxLag + 1);
    for (int h = 0; h < hops; ++h)
    {
        const int o = (int) ((int64_t) span * h / hops); const float* s = y.data() + o;
        float e = 0; for (int i = 0; i < W; ++i) e += s[i] * s[i]; e = std::sqrt (e / (float) W);
        if (e < total * 0.02f) continue;
        all += e;
        float run = 0; d[0] = 1;
        for (int lag = 1; lag <= maxLag; ++lag)
        {
            float a = 0; for (int i = 0; i < W; ++i) { const float q = s[i] - s[i + lag]; a += q * q; }
            run += a; d[(size_t) lag] = a * (float) lag / (run + 1.0e-12f);
        }
        int best = -1; const int minLag = std::max (2, (int) (fs / 2200.0f));
        for (int lag = minLag; lag < maxLag; ++lag) if (d[(size_t) lag] < 0.14f) { while (lag + 1 < maxLag && d[(size_t) lag + 1] < d[(size_t) lag]) ++lag; best = lag; break; }
        if (best < 2) continue;
        const float a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1], den = a - 2 * b + c;
        const float lag = (float) best + (std::fabs (den) > 1.0e-9f ? clampf (0.5f * (a - c) / den, -1, 1) : 0.0f);
        const float w = e * (1 - b); cands.push_back ({ hzToMidi (fs / lag), w }); voiced += w;
    }
    if (cands.empty()) return out;
    std::sort (cands.begin(), cands.end(), [] (const C& a, const C& b) { return a.midi < b.midi; });
    float half = 0, med = cands[0].midi; for (auto& c : cands) { half += c.w; if (half >= voiced * 0.5f) { med = c.midi; break; } }
    float sm = 0, sw = 0; for (auto& c : cands) if (std::fabs (c.midi - med) < 0.6f) { sm += c.midi * c.w; sw += c.w; }
    out.hz = midiToHz (sm / sw); out.confidence = clampf (sw / std::max (1.0e-9f, all), 0, 1);
    if (out.confidence < 0.25f) out.hz = 261.6256f;      // unpitched material plays from C4
    return out;
}

// ---- built-in grain sources, rendered with the plug-in's own voices at C4 -----------------------------------
constexpr int kFactorySamples = 14;
inline const char* const factorySampleNames[kFactorySamples] = { "Voice ah", "Voice oo", "Choir", "Vowel sweep", "Glass harp", "Music box", "Harp", "Koto", "Bowed string", "Crystal", "Neon tube", "Ice", "Electric piano", "Breath" };

inline std::shared_ptr<SampleData> renderFactorySample (int index)
{
    struct Spec { int layer, sound; float colour, shape; int matter; float mLevel, strike, feed; float secs, decay; };
    static const Spec sp[kFactorySamples] = {
        { 3, 0, 0.7f, 0.55f, -1, 0, 0, 0, 3.0f, 1 }, { 3, 4, 0.5f, 0.5f, -1, 0, 0, 0, 3.0f, 1 }, { 3, 5, 0.65f, 0.5f, 2, 0.3f, 0, 0.5f, 4.0f, 1 }, { 3, 6, 0.8f, 0.6f, -1, 0, 0, 0, 2.2f, 1 },
        { -1, 0, 0, 0, 2, 1.0f, 0.3f, 0, 4.0f, 1 }, { 4, 2, 0.6f, 0.45f, 24, 0.5f, 0.8f, 0, 2.6f, 2.4f }, { 1, 2, 0.7f, 0.4f, 30, 0.35f, 0.5f, 0, 3.0f, 3 }, { 1, 3, 0.8f, 0.3f, -1, 0, 0, 0, 2.4f, 2 },
        { 0, 1, 0.55f, 0.2f, 34, 0.5f, 0, 0.6f, 3.4f, 1 }, { 4, 6, 0.8f, 0.5f, 13, 0.6f, 0.9f, 0, 3.6f, 4 }, { 0, 6, 0.8f, 0.6f, 47, 0.7f, 0.2f, 0.5f, 4.0f, 1 }, { -1, 0, 0, 0, 14, 1.0f, 0.95f, 0, 1.6f, 1 },
        { 4, 0, 0.6f, 0.4f, -1, 0, 0, 0, 3.4f, 4 }, { 3, 7, 0.8f, 0.6f, 1, 0.4f, 0, 0.7f, 3.0f, 1 } };
    const auto& q = sp[index]; constexpr float sr = 48000, f = 261.6256f; const int n = (int) (q.secs * sr);
    std::vector<float> out ((size_t) n + kTick, 0.0f);
    auto lv = std::make_unique<LayerVoice>(); MatterVoice mv; Rng rng ((uint32_t) index + 7);
    LayerSettings ls { q.sound, q.colour, q.shape, 0.4f, q.decay };
    if (q.layer >= 0) lv->start (q.layer, ls, 0.85f, f, sr, (uint32_t) index + 11, nullptr);
    if (q.matter >= 0)
    {
        const int c[4] = { q.matter, q.matter, q.matter, q.matter }; MatterBlend b; blendMatter (c, 0, 0, 0.4f, 0, 1, b);
        mv.reset(); mv.tune (b, f, 1, 0, sr); if (q.strike > 0) mv.strike (0.85f, q.strike, b.noise, sr);
    }
    const bool sustained = q.layer == 0 || q.layer == 3;
    for (int o = 0; o < n; o += kTick)
    {
        float L[kTick] {}, R[kTick] {}, m[kTick] {}, ml[kTick] {}, mr[kTick] {};
        if (q.layer >= 0) lv->render (L, R, kTick, f, f, ls, sr);
        const float t = (float) o / sr;
        const float env = sustained ? std::min (1.0f, t / 0.05f) * std::min (1.0f, (q.secs - t) / 0.4f) : std::exp (-2.2f * t / q.decay) * std::min (1.0f, (q.secs - t) / 0.2f);
        for (int i = 0; i < kTick; ++i) m[i] = 0.5f * (L[i] + R[i]) * std::max (0.0f, env);
        if (q.matter >= 0) mv.render (m, q.feed, q.mLevel, ml, mr, kTick, rng);
        for (int i = 0; i < kTick; ++i) out[(size_t) (o + i)] = m[i] + 0.7f * (ml[i] + mr[i]) * std::min (1.0f, (q.secs - t) / 0.2f);
    }
    auto s = std::make_shared<SampleData>(); s->setAudio (out.data(), n, sr); s->name = factorySampleNames[index]; s->root = f; s->confidence = 1;
    return s;
}

// ---- granular playback for one chord note ---------------------------------------------------------------------
struct GrainEvent { float pan, pos, pitch; int slot; };

struct GrainSettings { float morph, posA, posB, scan, size, density, spray, pitch, octave, reverse, width, colour; int window = 0; bool even = false; };

struct GrainVoice
{
    struct G { double pos, inc; float ph, dph, gl, gr; const SampleData* s; bool on; };
    std::array<G, kGrains> g {}; float next = 0, scanPos = 0; Svf fL, fR; Rng rng;
    void start (uint32_t seed) { for (auto& x : g) x.on = false; next = 0; scanPos = 0; fL.reset(); fR.reset(); rng.setSeed (seed); }
    void killAll() { for (auto& x : g) x.on = false; }
    bool busy() const { for (auto& x : g) if (x.on) return true; return false; }

    template <typename Notify>
    void render (float* L, float* R, int n, float f, const GrainSettings& s, const SampleData* A, const SampleData* B, float sr, Notify&& notify)
    {
        for (int i = 0; i < n; ++i) L[i] = R[i] = 0;
        const float secs = (float) n / sr;
        const float overlap = std::min ((float) kGrains, s.size * s.density), density = std::min (s.density, (float) (kGrains - 1) / s.size);
        const float gain = 1.25f / std::sqrt (std::max (1.0f, overlap));
        next -= secs; scanPos += secs * s.scan;
        while (next <= 0)
        {
            next += (s.even ? 1.0f : 0.55f + 0.9f * rng.uni()) / density;
            // Grain Morph sets the odds that each new grain is cut from B instead of A
            const bool useB = rng.uni() < s.morph; const SampleData* d = useB ? (B ? B : A) : (A ? A : B);
            if (d == nullptr || d->len < 64) continue;
            for (auto& x : g) if (! x.on)
            {
                const float len = (float) d->len / d->sr;
                float p = (useB ? s.posB : s.posA) + scanPos / std::max (0.05f, len) + s.spray * 0.5f * rng.bi();
                p -= std::floor (p);
                float oct = 1; if (rng.uni() < s.octave) oct = rng.uni() < 0.7f ? 2.0f : 4.0f;
                const float rate = f / d->root * oct * std::exp2 (s.pitch * rng.bi() / 1200.0f);
                double inc = (double) rate * d->sr / sr; const double span = inc * s.size * sr;
                double pos = (double) p * std::max (1.0, (double) d->len - span);
                if (rng.uni() < s.reverse) { pos += span; inc = -inc; }
                const float here = std::max (d->peaks[(size_t) clampf ((p + 0.01f) * 511.0f, 0, 511)], 0.02f), even = std::min (9.0f, std::pow (0.55f / here, 0.75f));     // lift quiet passages so decayed regions still speak
                const float pan = rng.bi() * s.width, og = gain * even * (oct > 1 ? (oct > 2 ? 0.35f : 0.55f) : 1.0f);
                x = { pos, inc, 0, 1.0f / (s.size * sr), og * std::sqrt (0.5f * (1 - pan)) * 1.414f, og * std::sqrt (0.5f * (1 + pan)) * 1.414f, d, true };
                notify (GrainEvent { pan, p, hzToMidi (f * oct), useB ? 1 : 0 });
                break;
            }
        }
        for (auto& x : g)
        {
            if (! x.on) continue;
            for (int i = 0; i < n; ++i)
            {
                if (x.ph >= 1) { x.on = false; break; }
                float w;
                switch (s.window)
                {
                    case 1: w = std::min (1.0f, x.ph * 40.0f) * (1 - x.ph) * (1 - x.ph) * (1 - x.ph) * 1.6f; break;       // Percussive
                    case 2: w = std::min (1.0f, (1 - x.ph) * 40.0f) * x.ph * x.ph * x.ph * 1.6f; break;                  // Swell
                    case 3: w = std::min (1.0f, std::min (x.ph, 1 - x.ph) * 12.0f) * 0.8f; break;                         // Flat
                    default: w = 4.0f * x.ph * (1 - x.ph); w *= 2.0f - w; break;
                }
                const float v = x.s->read (x.pos) * w;
                x.ph += x.dph; x.pos += x.inc; L[i] += v * x.gl; R[i] += v * x.gr;
            }
        }
        const float fc = clampf (90.0f * std::exp2 (s.colour * 7.9f), 60, sr * 0.45f); fL.set (fc, 0.71f, sr); fR.set (fc, 0.71f, sr);
        for (int i = 0; i < n; ++i) { L[i] = fL.lp (L[i]); R[i] = fR.lp (R[i]); }
    }
};
} // namespace prism
