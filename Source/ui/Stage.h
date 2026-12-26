#pragma once
#include "Widgets.h"

namespace prism::ui
{
// Live spectrum shared by every visualiser: 72 log-spaced bands, plus brightness and level.
struct Spectrum
{
    static constexpr int N = 2048, Bands = 72; Fft fft; std::array<float, N> re {}, im {}, win {}; std::array<float, Bands> band {}; float bright = 0.3f, level = 0; uint32_t last = 0;
    Spectrum() { fft.init (N); for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / N); }
    void update (Processor& p)
    {
        const uint32_t w = p.scopePos.load (std::memory_order_acquire); const bool stopped = w == last; last = w; const float sr = (float) jmax (22050.0, p.getSampleRate());
        for (int i = 0; i < N; ++i) { re[(size_t) i] = stopped ? 0.0f : p.scope[(w - (uint32_t) N + (uint32_t) i) % Processor::kScope].load (std::memory_order_relaxed) * win[(size_t) i]; im[(size_t) i] = 0; }
        fft.run (re.data(), im.data(), false); float num = 0, den = 1.0e-9f, e = 0;
        for (int k = 2; k < N / 2; ++k) { const float m = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]); re[(size_t) k] = m; const float f = (float) k * sr / N; num += m * m * std::log2 (f / 100.0f); den += m * m; e += m * m; }
        for (int b = 0; b < Bands; ++b)
        {
            const float f0 = 45.0f * std::exp2 ((float) b / Bands * 8.6f), f1 = 45.0f * std::exp2 ((float) (b + 1) / Bands * 8.6f); const int k0 = jlimit (1, N / 2 - 1, (int) (f0 * N / sr)), k1 = jlimit (k0 + 1, N / 2, (int) std::ceil (f1 * N / sr)); float m = 0; for (int k = k0; k < k1; ++k) m = jmax (m, re[(size_t) k]);
            const float db = 20.0f * std::log10 (m / (N * 0.25f) + 1.0e-6f) + 3.0f * (float) b / 12.0f, v = jlimit (0.0f, 1.0f, (db + 66.0f) / 60.0f); auto& o = band[(size_t) b]; o += (v - o) * (v > o ? 0.6f : 0.16f);
        }
        const float lv = std::sqrt (e) / (N * 0.3f); level += (jlimit (0.0f, 1.0f, lv * 2.2f) - level) * (lv * 2.2f > level ? 0.5f : 0.1f); if (e > 1.0e-3f) bright += (jlimit (0.0f, 1.0f, num / den / 6.0f) - bright) * 0.12f;
    }
};

// The pad: a slab of glass seen in perspective. Its surface is the standing-wave pattern of the material under the bead,
// lit by thin-film interference, and it moves with the sound.
struct Stage : Component, Ticker, ModTarget
{
    static constexpr int G = 160;                                   // height-map size
    Host& host; Spectrum& spec; bool compact; Image slab; std::vector<float> hmap = std::vector<float> ((size_t) (G * G)), gx = std::vector<float> ((size_t) (G * G)), gy = std::vector<float> ((size_t) (G * G)); float time = 0, hue = 0, density = 0, flash = 0; int corner = -1; bool dragging = false, lifting = false, gesture = false;
    struct Bit { Point<float> p, v; float life, size, spin, hue; bool ring; }; std::vector<Bit> bits; Random rnd; double renderMs = 0; int lastVoices = 0; int quiet = 0;
    float cx = 0, cy = 0, S = 200; static constexpr float D = 4.2f, tilt = 0.93f; const float ct = std::cos (tilt), st = std::sin (tilt); Rectangle<int> slabBox; String chordText;

    Stage (Host& h, Spectrum& s, bool small) : host (h), spec (s), compact (small) { host.addTicker (this); setTitle ("Matter pad"); }
    ~Stage() override { host.removeTicker (this); }
    int modParam() const override { return pMatX; }
    Processor& p() const { return host.proc(); }
    void resized() override
    {
        cx = (float) getWidth() * 0.5f; cy = (float) getHeight() * (compact ? 0.48f : 0.515f); S = compact ? jmin ((float) getWidth() * 0.375f, (float) getHeight() * 0.5f) : jmin ((float) getWidth() * 0.24f, (float) getHeight() * 0.535f);
        const auto a = project (-1, 1, 0), b = project (-1, -1, 0), c = project (1, -1, -0.45f); slabBox = Rectangle<float>::leftTopRightBottom (b.x - 16, a.y - 6, project (1, -1, 0).x + 16, c.y + 14).getSmallestIntegerContainer().getIntersection (getLocalBounds()); slab = Image (Image::ARGB, jmax (1, slabBox.getWidth()), jmax (1, slabBox.getHeight()), true);
    }
    Point<float> project (float u, float v, float h) const { const float y = v * ct + h * st, z = v * st - h * ct, k = D / (D + z); return { cx + S * u * k, cy - S * y * k }; }
    Point<float> unproject (Point<float> s, float h = 0) const { const float a = (cy - s.y) / S, b = h * st, zc = -h * ct; const float v = (a * (D + zc) - b * D) / (D * ct - a * st), k = D / (D + v * st + zc); return { (s.x - cx) / (S * k), v }; }

    void tick() override
    {
        if (! isShowing()) return; const float dt = 1.0f / 30.0f; auto& e = p().engine; GrainEvent ge; int got = 0; density += (jlimit (0.0f, 1.0f, e.grainRate.load() / 160.0f) - density) * 0.1f;
        const float px = e.shown[pMatX].load() * 2 - 1, py = e.shown[pMatY].load() * 2 - 1;
        while (e.grainEvents.pop (ge)) if (++got < 10 && bits.size() < 220) { const float v = ge.pos * 1.8f - 0.9f; const auto q = project (jlimit (-1.0f, 1.0f, ge.pan * 0.95f), v, 0.02f); bits.push_back ({ q, { (rnd.nextFloat() - 0.5f) * 9, -16.0f - 34 * rnd.nextFloat() - jmax (0.0f, ge.pitch - 60) * 0.5f }, 1, (2.2f + 3.6f * rnd.nextFloat()) * (compact ? 0.7f : 1.0f), rnd.nextFloat() * 3.1f, (ge.slot ? 0.33f : 0.08f) + rnd.nextFloat() * 0.10f + spec.bright * 0.15f, false }); }
        const int voices = e.activeVoices.load(); if (voices > lastVoices) { flash = 1; const auto q = project (px, py, 0); bits.push_back ({ q, {}, 1, 10, 0, hue, true }); } lastVoices = voices; flash *= 0.90f;
        for (auto& b : bits) { b.p += b.v * dt; b.v *= 0.985f; b.v.x += (rnd.nextFloat() - 0.5f) * 2.4f; b.spin += dt * 2.2f; b.life -= dt * (b.ring ? 1.5f : 0.62f); if (b.ring) b.size += 190 * dt; } bits.erase (std::remove_if (bits.begin(), bits.end(), [] (const Bit& b) { return b.life <= 0; }), bits.end());
        hue += (0.15f + spec.bright * 0.85f - hue) * 0.06f; const bool active = spec.level > 0.002f || ! bits.empty() || dragging || flash > 0.02f; quiet = active ? 0 : quiet + 1; if (quiet > 20 && quiet % 5) return;     // slow down when silent
        time += dt * (0.5f + spec.level * 1.4f) * (quiet > 20 ? 5.0f : 1.0f); const double t0 = Time::getMillisecondCounterHiRes(); render(); renderMs += (Time::getMillisecondCounterHiRes() - t0 - renderMs) * 0.1; repaint();
    }

    void render()
    {
        if (slab.getWidth() < 4) return; auto& e = p().engine; const float X = e.shown[pMatX].load(), Y = e.shown[pMatY].load(), Z = e.shown[pMatZ].load();
        const int c4[4] = { (int) p().value (pMat0), (int) p().value (pMat1), (int) p().value (pMat2), (int) p().value (pMat3) }; MatterBlend mb; blendMatter (c4, X, Y, Z, p().value (pMatStretch), 1, mb);
        // six standing waves, taken from the partials that are actually sounding
        constexpr int K = 6; float am[K]; int mm[K], nn[K]; const float drive = 0.10f + 0.42f * spec.level + 0.10f * flash;
        for (int k = 0; k < K; ++k) { const float r = mb.ratio[k * 2]; const int q = jlimit (1, 11, roundToInt (std::sqrt (r) * 2.1f)); mm[k] = q; nn[k] = jlimit (0, 11, (int) (r * 1.7f) % (q + 1)); am[k] = drive * std::pow (mb.gain[k * 2], 0.45f) * std::sin (time * (1.1f + 0.63f * (float) k) + (float) k * 1.7f) / (1.0f + 0.22f * (float) q); }
        float cu[K][G], cv[K][G], su[K][G], sv[K][G]; for (int k = 0; k < K; ++k) for (int i = 0; i < G; ++i) { const float t = (float) i / (G - 1); cu[k][i] = fcos (0.5f * (float) mm[k] * t + 1); cv[k][i] = fcos (0.5f * (float) nn[k] * t + 1); su[k][i] = fcos (0.5f * (float) nn[k] * t + 1); sv[k][i] = fcos (0.5f * (float) mm[k] * t + 1); }
        const float bx = X * 2 - 1, by = Y * 2 - 1, sag = 0.10f;
        for (int j = 0; j < G; ++j) for (int i = 0; i < G; ++i)
        {
            float h = 0; for (int k = 0; k < K; ++k) h += am[k] * (cu[k][i] * cv[k][j] + su[k][i] * sv[k][j]); const float u = (float) i * 2 / (G - 1) - 1 - bx, v = (float) j * 2 / (G - 1) - 1 - by, r2 = u * u + v * v; h = 0.36f * h - sag * std::exp (-r2 * 14.0f) + 0.028f * std::exp (-r2 * 4.0f);
            hmap[(size_t) (j * G + i)] = h;
        }
        for (int j = 0; j < G; ++j) for (int i = 0; i < G; ++i) { const int a = jmax (0, i - 1), b = jmin (G - 1, i + 1), c = jmax (0, j - 1), d = jmin (G - 1, j + 1); gx[(size_t) (j * G + i)] = (hmap[(size_t) (j * G + b)] - hmap[(size_t) (j * G + a)]) / (float) (b - a); gy[(size_t) (j * G + i)] = (hmap[(size_t) (d * G + i)] - hmap[(size_t) (c * G + i)]) / (float) (d - c); }
        Image::BitmapData bd (slab, Image::BitmapData::writeOnly); const int w = slab.getWidth(), hh = slab.getHeight(); const auto& f = film(); const float thick = 0.17f, tanT = st / ct, sat = 0.50f + 0.35f * density + 0.15f * spec.level, d0 = hue * 0.9f + time * 0.012f; const float* H = hmap.data();
        auto sample = [&] (float u, float v, float& dx, float& dy) { const float x = jlimit (1.0f, G - 2.01f, (u + 1) * 0.5f * (G - 1)), y = jlimit (1.0f, G - 2.01f, (v + 1) * 0.5f * (G - 1)); const int i = (int) x, j = (int) y; const float a = x - (float) i, b = y - (float) j; const int o = j * G + i; auto bl = [&] (const float* q) { return lerp (lerp (q[o], q[o + 1], a), lerp (q[o + G], q[o + G + 1], a), b); }; dx = bl (gx.data()); dy = bl (gy.data()); return bl (H); };
        const float px = 1.0f / S;
        for (int y = 0; y < hh; ++y)
        {
            auto* row = reinterpret_cast<PixelARGB*> (bd.getLinePointer (y));
            for (int x = 0; x < w; ++x)
            {
                const Point<float> s { (float) (x + slabBox.getX()) + 0.5f, (float) (y + slabBox.getY()) + 0.5f }; const auto q = unproject (s); float u = q.x, v = q.y, r = 0, g = 0, b = 0, A = 0; const float edge = jmin (1 - std::abs (u), 1 - std::abs (v)), cov = jlimit (0.0f, 1.0f, edge / (px * 1.6f) + 0.5f);
                if (cov < 1)
                {
                    // front face, then the pool of light the slab casts below it
                    const float fa = (cy - s.y) / S, fh = (fa * (D - st) + D * ct) / (D * st + fa * ct), fk = D / (D - st - fh * ct), fu = (s.x - cx) / (S * fk); const float c2 = jlimit (0.0f, 1.0f, jmin (1 - std::abs (fu), (fh + thick) * 1.2f) / (px * 1.6f) + 0.5f) * (fh < 0.03f ? 1.0f : 0.0f); u = c2 > 0 && v < 0 ? fu : u;
                    if (c2 > 0 && v < 0) { const float t = jlimit (0.0f, 1.0f, -fh / thick); float dx, dy; const float hv = sample (jlimit (-1.0f, 1.0f, u), -0.98f, dx, dy); const int id = ((int) ((d0 + 0.35f + u * 0.16f + t * 0.22f + hv * 1.2f + dx * 5) * 1023) & 1023) * 3; const float m = 0.38f + 0.30f * t; r = lerp (1, f.c[(size_t) id] / 255.0f, 1 - m); g = lerp (1, f.c[(size_t) id + 1] / 255.0f, 1 - m); b = lerp (1, f.c[(size_t) id + 2] / 255.0f, 1 - m); if (t < 0.10f || t > 0.93f) { r = lerp (r, 1, 0.75f); g = lerp (g, 1, 0.75f); b = lerp (b, 1, 0.75f); } A = 0.90f * c2; }
                    else { const auto fl = unproject (s, -0.45f); const float rr = std::pow (std::abs (fl.x), 4.0f) + std::pow (std::abs (fl.y), 4.0f); if (rr < 1.6f) { float dx, dy, ex, ey; const float su2 = jlimit (-1.0f, 1.0f, fl.x), sv2 = jlimit (-1.0f, 1.0f, fl.y); sample (su2, sv2, dx, dy); const float h1 = sample (jmin (1.0f, su2 + 0.04f), sv2, ex, ey), h2 = sample (jmax (-1.0f, su2 - 0.04f), sv2, ex, ey), h0 = sample (su2, sv2, ex, ey); const float focus = jlimit (0.0f, 1.0f, 0.45f + 9 * (2 * h0 - h1 - h2)); const int id = ((int) ((d0 + 0.2f + su2 * 0.3f + sv2 * 0.2f + dx * 9) * 1023) & 1023) * 3; r = f.c[(size_t) id] / 255.0f; g = f.c[(size_t) id + 1] / 255.0f; b = f.c[(size_t) id + 2] / 255.0f; A = 0.42f * focus * jlimit (0.0f, 1.0f, (1.6f - rr) * 0.9f); } }
                }
                if (cov > 0)
                {
                    float dx = 0, dy = 0, hh2 = 0; float uu = jlimit (-1.0f, 1.0f, u), vv = jlimit (-1.0f, 1.0f, v); for (int k = 0; k < 2; ++k) { hh2 = sample (uu, jlimit (-1.0f, 1.0f, v - hh2 * tanT * 0.8f), dx, dy); vv = jlimit (-1.0f, 1.0f, v - hh2 * tanT * 0.8f); }
                    const float nx = -dx * G * 0.42f, ny = -dy * G * 0.42f, inv = 1.0f / std::sqrt (nx * nx + ny * ny + 1), nz = inv, NX = nx * inv, NY = ny * inv; const float cosv = jlimit (0.05f, 1.0f, -NY * st + nz * ct);     // angle to the eye
                    const float order = d0 + 0.10f * uu + 0.13f * vv + hh2 * 1.5f + (1 - cosv) * 0.42f; const int id = ((int) ((order - std::floor (order)) * 1023) & 1023) * 3;
                    const float k = sat * (0.62f + 0.38f * (1 - cosv)); float cr = lerp (1, f.c[(size_t) id] / 255.0f, k), cg = lerp (1, f.c[(size_t) id + 1] / 255.0f, k), cb = lerp (1, f.c[(size_t) id + 2] / 255.0f, k);
                    // two soft windows reflected in the surface
                    const float ry = 2 * cosv * NY + st, rx = 2 * cosv * NX; const auto soft = [] (float q) { q = jlimit (0.0f, 1.0f, 1.0f - std::abs (q)); return q * q * (3 - 2 * q); }; const float w1 = soft ((ry - 0.52f - 0.22f * rx + vv * 0.16f) * 4.6f), w2 = soft ((ry - 1.22f + 0.2f * rx) * 7.0f); const float spc = jlimit (0.0f, 1.0f, w1 * 0.9f + w2 * 0.6f), shade = jlimit (0.0f, 1.0f, 1.0f + 0.30f * jmin (0.0f, NX * -0.45f + NY * 0.6f));
                    const float rim = jlimit (0.0f, 1.0f, 1 - (edge - 0.012f) / 0.018f); cr = lerp (cr * shade, 1, spc); cg = lerp (cg * shade, 1, spc); cb = lerp (cb * shade, 1, spc); cr = lerp (cr, 1, rim * 0.8f); cg = lerp (cg, 1, rim * 0.8f); cb = lerp (cb, 1, rim * 0.8f);
                    const float al = 0.86f + 0.14f * jmax (spc, rim); r = lerp (r, cr, cov); g = lerp (g, cg, cov); b = lerp (b, cb, cov); A = lerp (A, al, cov);
                }
                const auto q8 = [&] (float c) { return (uint8) (jlimit (0.0f, 1.0f, c) * A * 255.0f); }; row[x] = PixelARGB ((uint8) (A * 255.0f), q8 (r), q8 (g), q8 (b));
            }
        }
    }

    void paint (Graphics& g) override
    {
        // spectrum: glass rods standing behind the slab
        if (! compact)
        {
            const int B = Spectrum::Bands; const float zone = (float) getWidth(); for (int b = 0; b < B; ++b)
            {
                const float t = (float) b / (B - 1), v = spec.band[(size_t) b], x = zone * 0.16f + t * zone * 0.68f, base = project (0, 1.05f, 0).y + 6, h = 5 + v * (base - 12); const Rectangle<float> r (x - zone * 0.0034f, base - h, zone * 0.0068f, h); const Colour c = film().at (hue * 0.9f + 0.05f + t * 0.24f, 0.08f);
                g.setGradientFill (ColourGradient (c.withAlpha (0.35f + 0.6f * v), r.getX(), r.getY(), c.withAlpha (0.05f), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, 2.5f); g.setColour (Colours::white.withAlpha (0.35f + 0.6f * v)); g.fillRoundedRectangle (r.withWidth (1.4f), 0.7f);
            }
        }
        g.setColour (Colours::black); g.drawImageAt (slab, slabBox.getX(), slabBox.getY());
        auto& e = p().engine; const float X = e.shown[pMatX].load() * 2 - 1, Y = e.shown[pMatY].load() * 2 - 1, Z = e.shown[pMatZ].load(); const auto foot = project (X, Y, 0), top = project (X, Y, 0.08f + Z * 0.42f); const float R = (compact ? 8.0f : 12.0f) * (1.0f - 0.13f * Y);
        if (host.dragSource() != 0) { for (int a = 0; a < 2; ++a) { const auto q0 = project (a ? X : -1, a ? -1 : Y, 0), q1 = project (a ? X : 1, a ? 1 : Y, 0); g.setColour (col::mod.withAlpha (0.5f)); g.drawLine ({ q0, q1 }, 1.5f); } }
        for (const auto& b : bits)
        {
            if (b.ring) { Path c; const float k = b.size / S; for (int i = 0; i <= 48; ++i) { const float a = kTwoPi * (float) i / 48; const auto q = project (jlimit (-1.0f, 1.0f, X + k * std::cos (a)), jlimit (-1.0f, 1.0f, Y + k * std::sin (a)), 0.01f); i ? c.lineTo (q) : c.startNewSubPath (q); } g.setColour (Colours::white.withAlpha (b.life * 0.85f)); g.strokePath (c, PathStrokeType (2)); continue; }
            Path q; const float a = b.size, k = 0.35f + 0.65f * std::abs (std::cos (b.spin)); q.addQuadrilateral (b.p.x, b.p.y - a, b.p.x + a * k, b.p.y, b.p.x, b.p.y + a, b.p.x - a * k, b.p.y); const float al = jmin (1.0f, b.life * 1.6f); g.setColour (film().at (b.hue, 0.05f).withAlpha (al * 0.85f)); g.fillPath (q); Path t; t.addTriangle (b.p.x, b.p.y - a, b.p.x - a * k, b.p.y, b.p.x, b.p.y); g.setColour (Colours::white.withAlpha (al * 0.8f)); g.fillPath (t);
        }
        // bead: height above the slab is Overtones
        g.setColour (col::ink.withAlpha (0.55f)); g.drawLine ({ foot, top }, 1.4f); g.fillEllipse (Rectangle<float> (7, 3.4f).withCentre (foot)); const auto br = Rectangle<float> (R * 2, R * 2).withCentre (top);
        g.setGradientFill (ColourGradient (Colours::white, top.x - R * 0.35f, top.y - R * 0.5f, film().at (hue + 0.4f, 0.0f), top.x + R * 0.5f, top.y + R, true)); g.fillEllipse (br); g.setColour (col::ink); g.drawEllipse (br, dragging ? 2.4f : 1.6f); g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (R * 0.62f, R * 0.44f).withCentre ({ top.x - R * 0.34f, top.y - R * 0.42f }));
        for (int c = 0; c < 4; ++c)
        {
            const auto r = cornerBox (c); const bool o = corner == c; const String n = matterDefs[(int) p().value (pMat0 + c)].name; g.setFont (bold (compact ? 12.0f : 13.5f)); const float tw = GlyphArrangement::getStringWidth (g.getCurrentFont(), n); const bool right = (c & 1) == 0; auto tr = Rectangle<float> (tw + 18, r.getHeight()).withY (r.getY()); tr.setX (compact ? r.getCentreX() - tr.getWidth() / 2 : right ? r.getRight() - tr.getWidth() : r.getX());
            g.setColour (Colours::white.withAlpha (o ? 0.95f : 0.55f)); g.fillRoundedRectangle (tr, 7); g.setColour (col::ink); g.drawText (n, tr, Justification::centred, false);
        }
        if (! compact && chordText.isNotEmpty()) { g.setColour (col::ink); g.setFont (display (30)); g.drawText (chordText, 4, 2, 330, 40, Justification::centredLeft, false); }
    }
    Rectangle<float> cornerBox (int c) const
    {
        const float u = (c & 1) ? 1.0f : -1.0f, v = c < 2 ? 1.0f : -1.0f; const auto q = project (u, v, 0); const float bw = 130, bh = 25;
        if (compact) return Rectangle<float> (bw, 22).withCentre ({ jlimit (bw / 2, (float) getWidth() - bw / 2, q.x + u * 8), c < 2 ? q.y - 24 : jmin ((float) getHeight() - 13, project (0, -1, -0.17f).y + 20) });
        return { u < 0 ? q.x - bw - 8 : q.x + 8, c < 2 ? q.y - 8 : q.y - 16, bw, bh };
    }
    void mouseMove (const MouseEvent& e) override { int c = -1; for (int i = 0; i < 4; ++i) if (cornerBox (i).contains (e.position)) c = i; if (c != corner) { corner = c; repaint(); if (c >= 0) host.readout ("Corner material", matterDefs[(int) p().value (pMat0 + c)].name); else host.readout ({}, {}); } if (c < 0) say(); }
    void mouseExit (const MouseEvent&) override { corner = -1; host.readout ({}, {}); repaint(); }
    void say() { host.readout ("Pad", "X " + valueText (pMatX, p().norm (pMatX)) + "   Y " + valueText (pMatY, p().norm (pMatY)) + "   Overtones " + valueText (pMatZ, p().norm (pMatZ))); }
    void mouseDown (const MouseEvent& e) override { for (int i = 0; i < 4; ++i) if (cornerBox (i).contains (e.position)) { host.pickMatter (i); return; } const auto q = unproject (e.position); if (std::abs (q.x) > 1.08f || std::abs (q.y) > 1.08f) return; dragging = gesture = true; lifting = e.mods.isShiftDown() || e.mods.isPopupMenu(); lift0 = p().norm (pMatZ); p().checkpoint(); for (int i : { pMatX, pMatY, pMatZ }) p().param (i).beginChangeGesture(); mouseDrag (e); }
    void mouseDrag (const MouseEvent& e) override { if (! dragging) return; if (lifting) p().setNorm (pMatZ, jlimit (0.0f, 1.0f, lift0 - (float) e.getDistanceFromDragStartY() * 0.006f)); else { const auto q = unproject (e.position); p().setNorm (pMatX, jlimit (0.0f, 1.0f, (q.x + 1) * 0.5f)); p().setNorm (pMatY, jlimit (0.0f, 1.0f, (q.y + 1) * 0.5f)); } say(); }
    void mouseUp (const MouseEvent&) override { if (gesture) for (int i : { pMatX, pMatY, pMatZ }) p().param (i).endChangeGesture(); dragging = gesture = false; }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { p().setNorm (pMatZ, jlimit (0.0f, 1.0f, p().norm (pMatZ) + w.deltaY * 0.25f)); say(); }
    void mouseDoubleClick (const MouseEvent&) override {}
    float lift0 = 0;
};

// Small spectrum strip for Design view.
struct Strip : Component, Ticker
{
    Host& host; Spectrum& spec; Strip (Host& h, Spectrum& s) : host (h), spec (s) { host.addTicker (this); setInterceptsMouseClicks (false, false); } ~Strip() override { host.removeTicker (this); }
    void tick() override { if (isShowing()) repaint(); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); const int B = Spectrum::Bands; const float w = r.getWidth() / B; for (int b = 0; b < B; ++b) { const float v = spec.band[(size_t) b], h = 2 + v * (r.getHeight() - 3); g.setColour (film().at (0.15f + spec.bright * 0.85f + (float) b / B * 0.24f, 0.08f).withAlpha (0.45f + 0.55f * v)); g.fillRoundedRectangle (r.getX() + (float) b * w + 0.8f, r.getBottom() - h, w - 1.6f, h, 1.5f); }
    }
};
} // namespace prism::ui
