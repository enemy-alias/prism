#pragma once
#include "Light.h"

namespace prism::ui
{
// The pad, seen three ways. Every view is a display and a controller: the bead is Pad X and Pad Y, its height is Overtones.
//   Surface: strings of light stretched over the standing-wave pattern of the material under the bead.
//   Strings: a bundle of strings along the spectrum, opened by the energy at each frequency.
//   Aurora:  the spectrum as moving light, newest at the bottom.
struct Stage : Component, Ticker, ModTarget
{
    enum View { Surface, Strings, Aurora };
    Host& host; Spectrum& spec; bool compact; int view = Surface; Light light; Image im; float time = 0, density = 0, flash = 0, heat = 0.3f; int corner = -1, tabOver = -1; bool dragging = false, lifting = false, gesture = false; String chordText; double ms = 0; float dens = 1; int lastVoices = 0, quiet = 0, skip = 0;
    struct Bit { Point<float> p, v; float life, size; Colour c; }; std::vector<Bit> bits; struct Ring { float x, y, life; }; std::vector<Ring> rings; Random rnd; std::array<Point<float>, 20> trail {}; int trailAt = 0;
    static constexpr int FW = 176, FH = 92; std::vector<float> flow = std::vector<float> ((size_t) (FW * FH * 3), 0.0f), flow2 = flow; float lift0 = 0;
    float cx = 0, cy = 0, S = 200; static constexpr float D = 4.0f, tilt = 0.85f; const float ct = std::cos (tilt), st = std::sin (tilt); Rectangle<float> flat;

    Stage (Host& h, Spectrum& s, bool small) : host (h), spec (s), compact (small) { host.addTicker (this); setTitle ("Matter pad"); setOpaque (true); view = small ? Surface : h.proc().settings().getIntValue ("view", Surface); }
    ~Stage() override { host.removeTicker (this); }
    int modParam() const override { return pMatX; }
    Processor& p() const { return host.proc(); }
    void resized() override
    {
        const float w = (float) getWidth(), h = (float) getHeight(); cx = w * 0.5f; cy = h * (compact ? 0.49f : 0.515f); S = compact ? jmin (w * 0.295f, h * 0.6f) : jmin (w * 0.24f, h * 0.60f); flat = Rectangle<float> (w, h).withTrimmedTop (84).withTrimmedBottom (62).reduced (40, 0);
    }
    Point<float> project (float u, float v, float h) const { const float y = v * ct + h * st, z = v * st - h * ct, k = D / (D + z); return { cx + S * 1.28f * u * k, cy - S * y * k }; }
    Point<float> place (float u, float v, float z) const { return view == Surface ? project (u, v, z) : Point<float> (flat.getX() + (u + 1) * 0.5f * flat.getWidth(), flat.getBottom() - (v + 1) * 0.5f * flat.getHeight()); }
    Point<float> unplace (Point<float> s) const { if (view != Surface) return { (s.x - flat.getX()) / flat.getWidth() * 2 - 1, (flat.getBottom() - s.y) / flat.getHeight() * 2 - 1 }; const float a = (cy - s.y) / S, v = a * D / (D * ct - a * st), k = D / (D + v * st); return { (s.x - cx) / (S * 1.28f * k), v }; }

    void tick() override
    {
        if (! isShowing()) return; const float dt = 1.0f / 30.0f; auto& e = p().engine; GrainEvent ge; int got = 0; const bool calm = host.calm(); density += (jlimit (0.0f, 1.0f, e.grainRate.load() / 160.0f) - density) * 0.12f; heat += (spec.bright - heat) * 0.10f;
        const float px = e.shown[pMatX].load() * 2 - 1, py = e.shown[pMatY].load() * 2 - 1;
        while (e.grainEvents.pop (ge)) if (! calm && ++got < 10 && bits.size() < 260) { const auto q = place (jlimit (-1.0f, 1.0f, ge.pan * 0.95f), ge.pos * 1.8f - 0.9f, 0.03f); const float s = compact ? 0.7f : 1.0f; bits.push_back ({ q, { (rnd.nextFloat() - 0.5f) * 14 * s, (-18.0f - 46 * rnd.nextFloat() - jmax (0.0f, ge.pitch - 60) * 0.6f) * s }, 1, (1.3f + 2.1f * rnd.nextFloat()) * s, ge.slot ? col::teal : ramp (0.15f + 0.8f * spec.bright + 0.2f * rnd.nextFloat()) }); }
        const int voices = e.activeVoices.load(); if (voices > lastVoices) { flash = 1; rings.push_back ({ px, py, 1 }); if (rings.size() > 6) rings.erase (rings.begin()); } lastVoices = voices; flash *= 0.88f;
        for (auto& b : bits) { b.p += b.v * dt; b.v *= 0.986f; b.v.x += (rnd.nextFloat() - 0.5f) * 2.6f; b.life -= dt * 0.75f; } bits.erase (std::remove_if (bits.begin(), bits.end(), [] (const Bit& b) { return b.life <= 0; }), bits.end()); for (auto& r : rings) r.life -= dt * 1.1f; rings.erase (std::remove_if (rings.begin(), rings.end(), [] (const Ring& r) { return r.life <= 0; }), rings.end());
        trail[(size_t) trailAt] = { px, py }; trailAt = (trailAt + 1) % (int) trail.size();
        const bool active = spec.level > 0.002f || ! bits.empty() || dragging || flash > 0.02f || ! rings.empty(); quiet = active ? 0 : quiet + 1; const int every = calm ? 3 : quiet > 20 ? 4 : ms > 12 ? 2 : 1; time += dt * (0.45f + spec.level * 1.5f) * (calm ? 0.3f : 1.0f); if (++skip % every) return;
        const double t0 = Time::getMillisecondCounterHiRes(); render(); ms += (Time::getMillisecondCounterHiRes() - t0 - ms) * 0.08; repaint();
    }

    void render()
    {
        const float want = ms > 14 ? 1.0f : jlimit (1.0f, 1.5f, dens); const int w = roundToInt ((float) getWidth() * want), h = roundToInt ((float) getHeight() * want); if (w < 8 || h < 8) return;
        light.size (w, h); if (im.getWidth() != w || im.getHeight() != h) im = Image (Image::RGB, w, h, true, NativeImageType()); light.clear(); const float q = (float) w / (float) getWidth();
        if (view == Surface) surface (q); else if (view == Strings) strings (q); else aurora (q);
        // sparks: one per grain
        for (const auto& b : bits) { const float a = jmin (1.0f, b.life * 2) * 1.6f; light.blob (b.p.x * q, b.p.y * q, b.size * q * 1.8f, b.c.getFloatRed() * a, b.c.getFloatGreen() * a, b.c.getFloatBlue() * a); }
        light.finish (im, 0.95f, Colour (0xff1c2340), Colour (0xff111424));
    }
    void surface (float q)
    {
        auto& e = p().engine; const float X = e.shown[pMatX].load(), Y = e.shown[pMatY].load(), Z = e.shown[pMatZ].load(), bx = X * 2 - 1, by = Y * 2 - 1; const int c4[4] = { (int) p().value (pMat0), (int) p().value (pMat1), (int) p().value (pMat2), (int) p().value (pMat3) }; MatterBlend mb; blendMatter (c4, X, Y, Z, p().value (pMatStretch), 1, mb);
        // six standing waves, taken from the partials that are sounding
        constexpr int K = 6, G = 192; float am[K]; int mm[K], nn[K]; const float drive = 0.055f + 0.60f * spec.level + 0.10f * flash; for (int k = 0; k < K; ++k) { const float r = mb.ratio[k * 2]; const int o = jlimit (1, 11, roundToInt (std::sqrt (r) * 2.1f)); mm[k] = o; nn[k] = jlimit (0, 11, (int) (r * 1.7f) % (o + 1)); am[k] = drive * std::pow (mb.gain[k * 2], 0.45f) * std::sin (time * (1.3f + 0.7f * (float) k) + (float) k * 1.7f) / (1.0f + 0.16f * (float) o); }
        float cu[K][G], cv[K][G]; for (int k = 0; k < K; ++k) for (int i = 0; i < G; ++i) { const float t = (float) i / (G - 1); cu[k][i] = fcos (0.5f * (float) mm[k] * t + 1); cv[k][i] = fcos (0.5f * (float) nn[k] * t + 1); }
        auto height = [&] (float u, const float* a, const float* b, float v) { const float x = (u + 1) * 0.5f * (G - 1.01f); const int i = (int) x; const float f = x - (float) i; float hh = 0; for (int k = 0; k < K; ++k) hh += a[k] * lerp (cu[k][i], cu[k][i + 1], f) + b[k] * lerp (cv[k][i], cv[k][i + 1], f); const float du = u - bx, dv = v - by, r2 = du * du + dv * dv; float d = 0; for (const auto& r : rings) { const float rr = std::sqrt (r2) - (1 - r.life) * 2.2f; d += std::exp (-rr * rr * 60) * r.life * 0.07f; } return hh * 0.42f - 0.15f * std::exp (-r2 * 16) + d; };
        // back light: the spectrum standing behind the surface
        const float horizon = project (0, 1, 0).y * q; for (int b = 0; b < Spectrum::Bands; b += 2) { const float t = (float) b / Spectrum::Bands, v = jmax (spec.band[(size_t) b], spec.band[(size_t) b + 1]); if (v < 0.02f) continue; const auto c = ramp (0.35f + 0.65f * t); const float x = (cx + (t - 0.5f) * S * 2.3f) * q, hh = v * v * horizon * 1.15f, a = v * v * 0.40f; light.haze (x, horizon - hh * 0.25f, 26 * q, hh + 8, c.getFloatRed() * a, c.getFloatGreen() * a, c.getFloatBlue() * a); }
        const int R = compact ? 26 : 34; const float shift = heat * 0.5f; auto tint = [&] (float hh, float depth) { return ramp (0.02f + shift * 0.5f + jmin (0.8f, std::abs (hh) * (2.6f + 1.5f * density)) + 0.16f * depth); };
        for (int j = 0; j < R; ++j)
        {
            const float v = 1 - 2 * (float) j / (float) (R - 1), depth = (v + 1) * 0.5f, k = D / (D + v * st), sx = S * 1.28f * k, near = 1 - depth; const float x = (v + 1) * 0.5f * (G - 1.01f); const int i = (int) x; const float f = x - (float) i; float a[K], b[K]; for (int m = 0; m < K; ++m) { a[m] = am[m] * lerp (cv[m][i], cv[m][i + 1], f); b[m] = am[m] * lerp (cu[m][i], cu[m][i + 1], f); }
            const int x0 = (int) std::ceil ((cx - sx) * q), x1 = (int) std::floor ((cx + sx) * q); float last = 0; bool first = true; const float wd = (0.95f + 0.75f * near) * q, base = 0.30f + 0.34f * near + 0.25f * spec.level;
            for (int xx = x0; xx <= x1; ++xx) { const float u = ((float) xx / q - cx) / sx, hh = height (jlimit (-1.0f, 1.0f, u), a, b, v), y = project (u, v, hh).y * q; const float s = first ? 0 : y - last; first = false; last = y; const auto c = tint (hh, depth); const float edge = jmin (1.0f, (1 - std::abs (u)) * 7), l = (base + jmin (0.9f, std::abs (hh) * 2.4f)) * edge; light.col (xx, y, wd, s, c.getFloatRed() * l, c.getFloatGreen() * l, c.getFloatBlue() * l); }
        }
        // a few strings run away from the player, so the plane reads as a plane
        for (int j = 0; j <= 12; ++j) { const float u = -1 + 2 * (float) j / 12; const float top = project (u, 1, 0).y * q, bot = project (u, -1, 0).y * q; for (int y = (int) top; y <= (int) bot; ++y) { const auto o = [&] { const float a = (cy - (float) y / q) / S, v = a * D / (D * ct - a * st); return v; }(); const float k = D / (D + o * st); light.row (y, (cx + S * 1.28f * u * k) * q, 0.8f * q, 0, 0.035f, 0.045f, 0.12f); } }
    }
    void strings (float q)
    {
        const int n = 17, w = light.w; const float mid = flat.getCentreY() * q, H2 = flat.getHeight() * 0.56f * q, x0 = flat.getX() * q, x1 = flat.getRight() * q; std::vector<float> env ((size_t) w, 0.0f); for (int x = 0; x < w; ++x) { const float t = ((float) x - x0) / (x1 - x0); const float in = jlimit (0.0f, 1.0f, jmin (t, 1 - t) * 14); float v = 0; for (int k = -7; k <= 7; ++k) v += spec.at (t + (float) k * 0.0055f) * (1 - std::abs ((float) k) / 8); env[(size_t) x] = std::pow (v / 8, 1.25f) * 1.15f * in * in * (3 - 2 * in); }
        for (int k = 0; k < n; ++k)
        {
            const float o = ((float) k - (n - 1) * 0.5f) / ((n - 1) * 0.5f), a = std::abs (o); float last = 0; bool first = true;
            for (int x = jmax (1, (int) x0); x < jmin (w, (int) x1); ++x)
            {
                const float t = ((float) x - x0) / (x1 - x0), v = env[(size_t) x], sway = std::sin (time * (2.1f + a) + t * (7 + 3 * a) + (float) k) * 0.05f + std::sin (t * 23 - time * 3.1f + (float) k * 1.3f) * 0.025f * density, y = mid + (std::pow (a, 1.15f) * (o < 0 ? -1.0f : 1.0f) + sway) * v * H2; const float s = first ? 0 : y - last; first = false; last = y; const auto c = ramp (0.03f + v * 1.15f + heat * 0.18f); const float l = lerp (0.13f, 0.72f + 0.8f * v, jmin (1.0f, v * 5)) * (1.15f - 0.5f * a); light.col (x, y, 1.15f * q, s, c.getFloatRed() * l, c.getFloatGreen() * l, c.getFloatBlue() * l);
            }
        }
        for (int x = jmax (0, (int) x0); x < jmin (w, (int) x1); ++x) { const float v = env[(size_t) x]; const auto c = ramp (0.03f + v * 1.1f + heat * 0.18f); light.col (x, mid, (1.8f + 30 * v) * q, 0, c.getFloatRed() * 0.6f, c.getFloatGreen() * 0.6f, c.getFloatBlue() * 0.6f); }
    }
    void aurora (float q)
    {
        auto at = [&] (const std::vector<float>& f, float x, float y, int c) { x = jlimit (0.0f, FW - 1.01f, x); y = jlimit (0.0f, FH - 1.01f, y); const int i = (int) x, j = (int) y; const float a = x - (float) i, b = y - (float) j; auto g = [&] (int u, int v) { return f[(size_t) ((v * FW + u) * 3 + c)]; }; return lerp (lerp (g (i, j), g (i + 1, j), a), lerp (g (i, j + 1), g (i + 1, j + 1), a), b); };
        for (int y = 0; y < FH; ++y) for (int x = 0; x < FW; ++x) { const float u = (float) x / FW, v = (float) y / FH, dx = 0.55f * std::sin (v * 5.2f + time * 0.8f + u * 2.4f) + 0.35f * std::sin (u * 9 - time * 0.6f), dy = 0.62f + 0.30f * std::sin (u * 6.5f + time * 0.5f + v * 2); for (int c = 0; c < 3; ++c) flow2[(size_t) ((y * FW + x) * 3 + c)] = at (flow, (float) x + dx, (float) y + dy, c) * (c == 2 ? 0.989f : c == 0 ? 0.978f : 0.966f); }
        flow.swap (flow2); for (int x = 0; x < FW; ++x) { const float t = (float) x / (FW - 1), v = spec.at (t), e = v * v * (0.55f + spec.level); if (e < 0.004f) continue; const auto c = ramp (1.05f - v * 0.75f - heat * 0.15f); const float base = FH - 7 - 4 * std::sin (t * 7 + time); for (int k = 0; k < 7; ++k) { const int y = jlimit (0, FH - 1, (int) base - 3 + k); const float d = 1 - std::abs ((float) k - 3) / 4; auto* f = &flow[(size_t) ((y * FW + x) * 3)]; const float hot = jmax (0.0f, v - 0.62f) * 0.8f; f[0] = jmin (2.2f, f[0] + (c.getFloatRed() * 0.17f + hot * 0.12f) * e * d); f[1] = jmin (2.0f, f[1] + (c.getFloatGreen() * 0.17f + hot * 0.12f) * e * d); f[2] = jmin (2.4f, f[2] + (c.getFloatBlue() * 0.17f + hot * 0.12f) * e * d); } }
        const float sx = (float) FW / (float) light.w, sy = (float) FH / (float) light.h; for (int y = 0; y < light.h; ++y) { const float fy = jmin ((float) FH - 1.01f, (float) y * sy); const int j = (int) fy; const float b = fy - (float) j; const float *r0 = &flow[(size_t) (j * FW * 3)], *r1 = r0 + FW * 3; float* o = &light.px[(size_t) (y * light.w * 3)]; for (int x = 0; x < light.w; ++x) { const float fx = jmin ((float) FW - 1.01f, (float) x * sx); const int i = (int) fx * 3; const float a = fx - (float) (i / 3); for (int c = 0; c < 3; ++c) o[x * 3 + c] = lerp (lerp (r0[i + c], r0[i + 3 + c], a), lerp (r1[i + c], r1[i + 3 + c], a), b); } } (void) q;
    }

    void paint (Graphics& g) override
    {
        dens = g.getInternalContext().getPhysicalPixelScaleFactor(); const auto r = getLocalBounds().toFloat(); g.fillAll (col::rim); { Graphics::ScopedSaveState s (g); g.reduceClipRegion (rounded (r, compact ? 5.0f : 14.0f)); if (im.isValid()) g.drawImage (im, r); else g.fillAll (col::glass); }
        auto& e = p().engine; const float X = e.shown[pMatX].load() * 2 - 1, Y = e.shown[pMatY].load() * 2 - 1, Z = e.shown[pMatZ].load(); const Colour hair = Colours::white.withAlpha (0.20f); const bool dropping = host.dragSource() != 0;
        // frequency marks for the two spectrum views
        if (view != Surface) for (float hz : { 100.0f, 1000.0f, 10000.0f }) { const float x = flat.getX() + Spectrum::posOf (hz) * flat.getWidth(); if (x > flat.getRight()) continue; g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.0f), 0, flat.getY() - 10, Colours::white.withAlpha (0.22f), 0, flat.getCentreY(), false)); g.fillRect (x, flat.getY(), 0.8f, flat.getHeight()); g.setColour (col::dim); g.setFont (text (11)); g.drawText (hz < 1000 ? "100 Hz" : String ((int) hz / 1000) + " kHz", Rectangle<float> (x - 30, flat.getBottom() + 4, 60, 14), Justification::centred, false); }
        // crosshair through the bead, with ticks along the frame
        { const auto a = place (-1, Y, 0), b = place (1, Y, 0), c = place (X, -1, 0), d = place (X, 1, 0); g.setColour (dropping ? col::mod.withAlpha (0.9f) : hair); g.drawLine ({ a, b }, 0.9f); g.drawLine ({ c, d }, 0.9f); g.setColour (Colours::white.withAlpha (0.13f)); Path f; f.startNewSubPath (place (-1, -1, 0)); f.lineTo (place (1, -1, 0)); f.lineTo (place (1, 1, 0)); f.lineTo (place (-1, 1, 0)); f.closeSubPath(); g.strokePath (f, PathStrokeType (0.9f)); for (int i = 0; i <= 20; ++i) { const float t = -1 + (float) i * 0.1f, l = i % 5 ? 0.02f : 0.045f; g.drawLine ({ place (t, -1, 0), place (t, -1 - l, 0) }, 0.9f); g.drawLine ({ place (-1, t, 0), place (-1 - l * 0.6f, t, 0) }, 0.9f); } }
        // where the bead has been
        { Path t; bool f = true; for (size_t i = 0; i < trail.size(); ++i) { const auto& k = trail[(i + (size_t) trailAt) % trail.size()]; const auto s = place (k.x, k.y, 0); f ? t.startNewSubPath (s) : t.lineTo (s); f = false; } if (t.getLength() > 3) glow (g, t, col::teal.withAlpha (0.8f), 1.2f, 0.8f); }
        const auto foot = place (X, Y, 0), top = view == Surface ? project (X, Y, 0.06f + Z * 0.42f) : foot; const float R = compact ? 5.5f : 7.5f; if (view == Surface) { g.setColour (Colours::white.withAlpha (0.7f)); g.drawLine ({ foot, top }, 1.1f); g.fillEllipse (Rectangle<float> (6, 3).withCentre (foot)); } else { g.setColour (col::teal.withAlpha (0.6f)); g.drawEllipse (Rectangle<float> (2, 2).withCentre (foot).expanded (R + 4 + Z * 22), 1.1f); }
        g.setGradientFill (ColourGradient (col::teal.withAlpha (0.6f), top.x, top.y, col::teal.withAlpha (0.0f), top.x + R * 3.4f, top.y, true)); g.fillEllipse (Rectangle<float> (R * 6.8f, R * 6.8f).withCentre (top)); g.setColour (dropping ? Colours::white : col::teal); g.fillEllipse (Rectangle<float> (R * 2, R * 2).withCentre (top)); g.setColour (Colours::white.withAlpha (dragging ? 1.0f : 0.75f)); g.drawEllipse (Rectangle<float> (R * 2 + 6, R * 2 + 6).withCentre (top), 1.1f);
        for (int c = 0; c < 4; ++c)
        {
            const auto b = cornerBox (c); const bool o = corner == c, left = (c & 1) == 0; const String n = matterDefs[(int) p().value (pMat0 + c)].name; g.setColour (o ? Colours::white : col::lit.withAlpha (0.85f)); g.setFont (text (compact ? 12.5f : 14.5f)); g.drawText (n, b, left ? Justification::centredLeft : Justification::centredRight, false); const float tw = textWidth (g.getCurrentFont(), n), yy = b.getBottom() - 1, xa = left ? b.getX() : b.getRight(), xb = left ? xa + tw : xa - tw; const auto k = place (left ? -1.0f : 1.0f, c < 2 ? 1.0f : -1.0f, 0);
            g.setColour (Colours::white.withAlpha (o ? 0.8f : 0.32f)); g.drawLine (xa, yy, xb, yy, 0.9f); if (view == Surface) g.drawLine (xb, yy, k.x, k.y, 0.9f); g.fillEllipse (Rectangle<float> (4, 4).withCentre (k));
        }
        if (! compact)
        {
            for (int i = 0; i < 3; ++i) { static const char* const n[] = { "Surface", "Strings", "Aurora" }; const auto t = tabBox (i); g.setColour (i == view ? col::lit : tabOver == i ? col::lit.withAlpha (0.8f) : col::dim); g.setFont (text (13)); g.drawText (n[i], t, Justification::centred, false); if (i == view) { g.setColour (col::violet.brighter (0.2f)); g.fillRoundedRectangle (t.getX() + 8, t.getBottom() - 2, t.getWidth() - 16, 2, 1); } }
            if (chordText.isNotEmpty()) { g.setColour (Colours::white); g.setFont (text (30)); g.drawText (chordText, Rectangle<float> (r.getCentreX() - 260, 14, 520, 40), Justification::centred, false); }
        }
    }
    Rectangle<float> tabBox (int i) const { return { (float) getWidth() - 236 + (float) i * 74, 12, 72, 24 }; }
    Rectangle<float> cornerBox (int c) const
    {
        const float bw = compact ? 116.0f : 150.0f, bh = compact ? 20.0f : 24.0f, m = compact ? 12.0f : 24.0f, w = (float) getWidth(), h = (float) getHeight(); return { (c & 1) ? w - m - bw : m, c < 2 ? (compact ? 8.0f : 46.0f) : h - bh - (compact ? 8.0f : 18.0f), bw, bh };
    }
    void mouseMove (const MouseEvent& e) override { int c = -1, t = -1; for (int i = 0; i < 4; ++i) if (cornerBox (i).contains (e.position)) c = i; if (! compact) for (int i = 0; i < 3; ++i) if (tabBox (i).contains (e.position)) t = i; tabOver = t; if (c != corner) { corner = c; repaint(); if (c >= 0) host.readout ("Corner material", matterDefs[(int) p().value (pMat0 + c)].name); else host.readout ({}, {}); } if (t >= 0) host.readout ("Display", t == 0 ? "The material's standing waves" : t == 1 ? "Energy along the spectrum" : "The spectrum over time"); else if (c < 0) say(); }
    void mouseExit (const MouseEvent&) override { corner = tabOver = -1; host.readout ({}, {}); repaint(); }
    void say() { host.readout ("Pad X, Y, Overtones", valueText (pMatX, p().norm (pMatX)) + "  " + valueText (pMatY, p().norm (pMatY)) + "  " + valueText (pMatZ, p().norm (pMatZ))); }
    void mouseDown (const MouseEvent& e) override { if (! compact) for (int i = 0; i < 3; ++i) if (tabBox (i).contains (e.position)) { view = i; bits.clear(); p().settings().setValue ("view", i); render(); repaint(); return; } for (int i = 0; i < 4; ++i) if (cornerBox (i).contains (e.position)) { host.pickMatter (i); return; } const auto q = unplace (e.position); if (std::abs (q.x) > 1.10f || std::abs (q.y) > 1.12f) return; dragging = gesture = true; lifting = e.mods.isShiftDown() || e.mods.isPopupMenu(); lift0 = p().norm (pMatZ); p().checkpoint(); for (int i : { pMatX, pMatY, pMatZ }) p().param (i).beginChangeGesture(); mouseDrag (e); }
    void mouseDrag (const MouseEvent& e) override { if (! dragging) return; if (lifting) p().setNorm (pMatZ, jlimit (0.0f, 1.0f, lift0 - (float) e.getDistanceFromDragStartY() * 0.006f)); else { const auto q = unplace (e.position); p().setNorm (pMatX, jlimit (0.0f, 1.0f, (q.x + 1) * 0.5f)); p().setNorm (pMatY, jlimit (0.0f, 1.0f, (q.y + 1) * 0.5f)); } say(); }
    void mouseUp (const MouseEvent&) override { if (gesture) for (int i : { pMatX, pMatY, pMatZ }) p().param (i).endChangeGesture(); dragging = gesture = false; }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { p().setNorm (pMatZ, jlimit (0.0f, 1.0f, p().norm (pMatZ) + w.deltaY * 0.25f)); say(); }
};
} // namespace prism::ui
