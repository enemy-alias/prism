#pragma once
#include "Widgets.h"

namespace prism::ui
{
// Live spectrum shared by every display: 72 log-spaced bands, plus brightness and level.
struct Spectrum
{
    static constexpr int N = 2048, Bands = 72; Fft fft; std::array<float, N> re {}, im {}, win {}, wave {}; std::array<float, Bands> band {}, peak {}; float bright = 0.3f, level = 0; uint32_t last = 0; int same = 0;
    static float hzAt (float t) { return 45.0f * std::exp2 (t * 8.6f); } static float posOf (float hz) { return std::log2 (hz / 45.0f) / 8.6f; }
    Spectrum() { fft.init (N); for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / N); }
    void update (Processor& p)
    {
        const uint32_t w = p.scopePos.load (std::memory_order_acquire); same = w == last ? same + 1 : 0; last = w; const bool stopped = same > 6; const float sr = (float) jmax (22050.0, p.getSampleRate());
        for (int i = 0; i < N; ++i) { const float s = stopped ? 0.0f : p.scope[(w - (uint32_t) N + (uint32_t) i) % Processor::kScope].load (std::memory_order_relaxed); wave[(size_t) i] = s; re[(size_t) i] = s * win[(size_t) i]; im[(size_t) i] = 0; }
        fft.run (re.data(), im.data(), false); float num = 0, den = 1.0e-9f, e = 0;
        for (int k = 2; k < N / 2; ++k) { const float m = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]); re[(size_t) k] = m; const float f = (float) k * sr / N; num += m * m * std::log2 (f / 100.0f); den += m * m; e += m * m; }
        for (int b = 0; b < Bands; ++b)
        {
            const float f0 = hzAt ((float) b / Bands), f1 = hzAt ((float) (b + 1) / Bands); const int k0 = jlimit (1, N / 2 - 1, (int) (f0 * N / sr)), k1 = jlimit (k0 + 1, N / 2, (int) std::ceil (f1 * N / sr)); float m = 0; for (int k = k0; k < k1; ++k) m = jmax (m, re[(size_t) k]);
            const float db = 20.0f * std::log10 (m / (N * 0.25f) + 1.0e-6f) + 3.0f * (float) b / 12.0f, v = jlimit (0.0f, 1.0f, (db + 66.0f) / 60.0f); auto& o = band[(size_t) b]; o += (v - o) * (v > o ? 0.75f : 0.21f); auto& q = peak[(size_t) b]; q = jmax (o, q - 0.012f);
        }
        const float lv = std::sqrt (e) / (N * 0.3f); level += (jlimit (0.0f, 1.0f, lv * 2.2f) - level) * (lv * 2.2f > level ? 0.64f : 0.135f); if (e > 1.0e-3f) bright += (jlimit (0.0f, 1.0f, num / den / 6.0f) - bright) * 0.15f;
    }
    float at (float t) const { const float x = jlimit (0.0f, (float) Bands - 1.01f, t * Bands - 0.5f); const int i = (int) x; const float a = x - (float) i, s = a * a * (3 - 2 * a); return lerp (band[(size_t) i], band[(size_t) i + 1], s); }
    Path path (Rectangle<float> a, float lift = 1) const { Path p; const int n = 144; for (int i = 0; i <= n; ++i) { const float t = (float) i / n; const Point<float> q (a.getX() + t * a.getWidth(), a.getBottom() - at (t) * a.getHeight() * lift); i ? p.lineTo (q) : p.startNewSubPath (q); } return p; }
};

// Floating-point picture that light is added to, with bloom and a film-like shoulder.
struct Light
{
    int w = 0, h = 0, bw = 0, bh = 0; std::vector<float> px, b1, b2; std::array<uint8, 4096> tone {};
    Light() { for (int i = 0; i < 4096; ++i) tone[(size_t) i] = (uint8) (255.0f * std::pow (1.0f - std::exp (-(float) i / 512.0f), 0.92f)); }
    void size (int W0, int H0) { if (w == W0 && h == H0) return; w = W0; h = H0; bw = (w + 5) / 6; bh = (h + 5) / 6; px.assign ((size_t) (w * h * 3), 0.0f); b1.assign ((size_t) (bw * bh * 3), 0.0f); b2 = b1; }
    void clear() { std::fill (px.begin(), px.end(), 0.0f); std::fill (b1.begin(), b1.end(), 0.0f); }
    void add (int x, int y, float r, float g, float b) { if (x < 0 || y < 0 || x >= w || y >= h) return; float* q = &px[(size_t) ((y * w + x) * 3)]; q[0] += r; q[1] += g; q[2] += b; }
    // one pixel column of a line: y is its centre, s its slope
    void col (int x, float y, float width, float s, float r, float g, float b)
    {
        if (x < 0 || x >= w) return; const float R = width * std::sqrt (1 + jmin (s * s, 16.0f)), i = 1 / R; const int y0 = jmax (0, (int) std::ceil (y - R)), y1 = jmin (h - 1, (int) std::floor (y + R)); float* q = &px[(size_t) ((y0 * w + x) * 3)];
        for (int k = y0; k <= y1; ++k, q += w * 3) { float d = ((float) k - y) * i; d = 1 - d * d; d *= d; q[0] += r * d; q[1] += g * d; q[2] += b * d; }
    }
    void row (int y, float x, float width, float s, float r, float g, float b)
    {
        if (y < 0 || y >= h) return; const float R = width * std::sqrt (1 + jmin (s * s, 16.0f)), i = 1 / R; const int x0 = jmax (0, (int) std::ceil (x - R)), x1 = jmin (w - 1, (int) std::floor (x + R)); float* q = &px[(size_t) ((y * w + x0) * 3)];
        for (int k = x0; k <= x1; ++k, q += 3) { float d = ((float) k - x) * i; d = 1 - d * d; d *= d; q[0] += r * d; q[1] += g * d; q[2] += b * d; }
    }
    void blob (float x, float y, float R, float r, float g, float b) { const float i = 1 / R; for (int k = jmax (0, (int) (y - R)); k <= jmin (h - 1, (int) (y + R)); ++k) for (int j = jmax (0, (int) (x - R)); j <= jmin (w - 1, (int) (x + R)); ++j) { const float dx = ((float) j - x) * i, dy = ((float) k - y) * i; float d = 1 - dx * dx - dy * dy; if (d <= 0) continue; d *= d * d; add (j, k, r * d, g * d, b * d); } }
    // soft light drawn straight into the bloom plane, in full-size coordinates
    void haze (float x, float y, float rx, float ry, float r, float g, float b)
    { x /= 6; y /= 6; rx = jmax (1.0f, rx / 6); ry = jmax (1.0f, ry / 6); for (int k = jmax (0, (int) (y - ry)); k <= jmin (bh - 1, (int) (y + ry)); ++k) for (int j = jmax (0, (int) (x - rx)); j <= jmin (bw - 1, (int) (x + rx)); ++j) { const float dx = ((float) j - x) / rx, dy = ((float) k - y) / ry; float d = 1 - dx * dx - dy * dy; if (d <= 0) continue; d *= d; float* q = &b1[(size_t) ((k * bw + j) * 3)]; q[0] += r * d; q[1] += g * d; q[2] += b * d; } }
    void blur (int rad)
    {
        const float n = 1.0f / (float) (rad * 2 + 1);
        for (int y = 0; y < bh; ++y) for (int c = 0; c < 3; ++c) { const float* s = &b1[(size_t) (y * bw * 3 + c)]; float* d = &b2[(size_t) (y * bw * 3 + c)]; float a = 0; for (int x = -rad; x <= rad; ++x) a += s[jlimit (0, bw - 1, x) * 3]; for (int x = 0; x < bw; ++x) { d[x * 3] = a * n; a += s[jmin (bw - 1, x + rad + 1) * 3] - s[jmax (0, x - rad) * 3]; } }
        std::vector<float> acc ((size_t) (bw * 3), 0.0f); auto line = [&] (int y) { return &b2[(size_t) (jlimit (0, bh - 1, y) * bw * 3)]; }; for (int y = -rad; y <= rad; ++y) { const float* s = line (y); for (int x = 0; x < bw * 3; ++x) acc[(size_t) x] += s[x]; }
        for (int y = 0; y < bh; ++y) { float* d = &b1[(size_t) (y * bw * 3)]; const float *in = line (y + rad + 1), *out = line (y - rad); for (int x = 0; x < bw * 3; ++x) { d[x] = acc[(size_t) x] * n; acc[(size_t) x] += in[x] - out[x]; } }
    }
    void finish (Image& im, float bloom, Colour top, Colour bottom)
    {
        for (int y = 0; y < bh; ++y) for (int x = 0; x < bw; ++x) { float s[3] = { 0, 0, 0 }; int n = 0; for (int j = 0; j < 6; j += 2) { const int yy = y * 6 + j; if (yy >= h) break; for (int i = 0; i < 6; i += 2) { const int xx = x * 6 + i; if (xx >= w) break; const float* q = &px[(size_t) ((yy * w + xx) * 3)]; s[0] += q[0]; s[1] += q[1]; s[2] += q[2]; ++n; } } const float k = bloom / (float) jmax (1, n); float* d = &b1[(size_t) ((y * bw + x) * 3)]; d[0] += s[0] * k; d[1] += s[1] * k; d[2] += s[2] * k; }
        blur (2); blur (4);
        Image::BitmapData bd (im, Image::BitmapData::writeOnly); std::vector<float> ln ((size_t) (w * 3));
        for (int y = 0; y < h; ++y)
        {
            const float fy = jlimit (0.0f, (float) bh - 1.001f, ((float) y - 2.5f) / 6), v = (float) y / (float) h; const int j = (int) fy; const float ay = fy - (float) j; const float *r0 = &b1[(size_t) (j * bw * 3)], *r1 = &b1[(size_t) (jmin (bh - 1, j + 1) * bw * 3)]; const float base[3] = { lerp (top.getFloatRed(), bottom.getFloatRed(), v), lerp (top.getFloatGreen(), bottom.getFloatGreen(), v), lerp (top.getFloatBlue(), bottom.getFloatBlue(), v) };
            const float* s = &px[(size_t) (y * w * 3)]; float* o = ln.data(); for (int bx = 0; bx < bw; ++bx) { const int q = jmin (bw - 1, bx + 1); for (int c = 0; c < 3; ++c) { const float a = lerp (r0[bx * 3 + c], r1[bx * 3 + c], ay), b = lerp (r0[q * 3 + c], r1[q * 3 + c], ay), d = (b - a) / 6; float t = a - d * 2.5f + (float) 0; const int x0 = bx * 6, x1 = jmin (w, x0 + 6); for (int x = x0; x < x1; ++x) { o[x * 3 + c] = t + d * 2.5f + s[x * 3 + c]; t += d; } } }
            uint8* out = bd.getLinePointer (y);
            for (int x = 0; x < w; ++x, out += bd.pixelStride) { const float r = o[x * 3], g = o[x * 3 + 1], b = o[x * 3 + 2], hot = jmax (0.0f, (r + g + b) * 0.333f - 0.75f) * 0.55f; uint8 c[3]; const float in[3] = { r + hot, g + hot, b + hot }; for (int k = 0; k < 3; ++k) { const float t = (float) tone[(size_t) jlimit (0, 4095, (int) (in[k] * 512.0f))] * (1.0f / 255.0f); c[k] = (uint8) ((base[k] + (1 - base[k]) * t) * 255.0f); } auto* q = reinterpret_cast<PixelRGB*> (out); q->setARGB (255, c[0], c[1], c[2]); }
        }
    }
};
} // namespace prism::ui
