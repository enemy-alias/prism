#pragma once
#include "Harmony.h"

namespace prism::ui
{
// An envelope drawn to its real shape; its corners are handles.
struct EnvGraph : Component, Ticker
{
    Host& host; int a, d, s, r; Colour c; int grab = -1, over = -1; float key[5] {}; float sx = 0, sy = 0; std::function<float()> live; float lv = 0, head = 0; String title; bool framed = true;
    EnvGraph (Host& h, int A, int D, int S, int R, Colour k, const String& t = {}) : host (h), a (A), d (D), s (S), r (R), c (k), title (t) { host.addTicker (this); setTitle ("Envelope"); setBufferedToImage (true); } ~EnvGraph() override { host.removeTicker (this); }
    Processor& p() const { return host.proc(); }
    void tick() override { if (! isShowing()) return; const float k[5] = { p().norm (a), p().norm (d), p().norm (s), p().norm (r), live ? live() : 0.0f }; bool ch = false; for (int i = 0; i < 5; ++i) if (std::abs (k[i] - key[i]) > 0.003f) { key[i] = k[i]; ch = true; } if (ch) repaint(); }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (12, 10).withTrimmedTop (title.isEmpty() ? 2.0f : 16.0f); }
    std::array<Point<float>, 4> nodes() const { const auto q = area(); const float u = q.getWidth() / 3.5f, x1 = q.getX() + 2 + p().norm (a) * u, x2 = x1 + 4 + p().norm (d) * u, x3 = x2 + u * 0.42f, x4 = x3 + 4 + p().norm (r) * u, y = q.getBottom() - p().value (s) * q.getHeight(); return { Point<float> (x1, q.getY()), { x2, y }, { x3, y }, { x4, q.getBottom() } }; }
    void paint (Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat(); if (framed) well (g, all.reduced (1)); const auto q = area(); const auto n = nodes(); g.setColour (Colours::white.withAlpha (0.07f)); for (int i = 0; i <= 8; ++i) g.fillRect (q.getX() + (float) i * q.getWidth() / 8, q.getY(), 0.8f, q.getHeight()); g.fillRect (q.getX(), q.getCentreY(), q.getWidth(), 0.8f);
        Path k; k.startNewSubPath (q.getX(), q.getBottom()); const float ax = n[0].x - q.getX(); k.cubicTo (q.getX() + ax * 0.15f, q.getY() + q.getHeight() * 0.35f, q.getX() + ax * 0.5f, q.getY() + 2, n[0].x, n[0].y); auto fall = [&] (Point<float> from, Point<float> to) { for (int i = 1; i <= 18; ++i) { const float t = (float) i / 18, e = (std::exp (-4.6f * t) - 0.01f) / 0.99f; k.lineTo (from.x + (to.x - from.x) * t, to.y + (from.y - to.y) * e); } }; fall (n[0], n[1]); k.lineTo (n[2]); fall (n[2], n[3]);
        { Path f = k; f.lineTo (n[3].x, q.getBottom()); f.closeSubPath(); fillUnder (g, f, c, q.getY(), q.getBottom(), 0.34f); } glow (g, k, c, 1.6f);
        if (live && key[4] > 0.01f) { const float y = q.getBottom() - jmin (1.0f, key[4]) * q.getHeight(); g.setColour (Colours::white.withAlpha (0.35f)); g.fillRect (q.getX(), y, q.getWidth(), 0.9f); g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (5, 5).withCentre ({ q.getX(), y })); }
        for (int i : { 0, 1, 3 }) { const auto e = Rectangle<float> (8, 8).withCentre (n[(size_t) i]); g.setColour (col::glass); g.fillEllipse (e); g.setColour (over == i || grab == i ? Colours::white : c.brighter (0.3f)); g.drawEllipse (e, 1.5f); }
        if (title.isNotEmpty()) { g.setColour (col::dim); g.setFont (text (12)); g.drawText (title, 12, 6, 200, 16, Justification::centredLeft, false); }
    }
    int at (Point<float> q) const { const auto n = nodes(); int b = -1; float bd = 18; for (int i : { 0, 1, 3 }) { const float dd = n[(size_t) i].getDistanceFrom (q); if (dd < bd) { bd = dd; b = i; } } return b; }
    void say (int i) { if (i == 0) host.readout (fullName (a), valueText (a, p().norm (a))); else if (i == 3) host.readout (fullName (r), valueText (r, p().norm (r))); else if (i == 1) host.readout ("Decay, Sustain", valueText (d, p().norm (d)) + "  " + valueText (s, p().norm (s))); }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.position); if (o != over) { over = o; repaint(); if (o < 0) host.readout ({}, {}); } say (o); } void mouseExit (const MouseEvent&) override { over = -1; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent& e) override { grab = at (e.position); if (grab < 0) return; p().checkpoint(); for (int i : { a, d, s, r }) p().param (i).beginChangeGesture(); sx = p().norm (grab == 0 ? a : grab == 1 ? d : r); sy = p().norm (s); }
    void mouseDrag (const MouseEvent& e) override { if (grab < 0) return; const auto q = area(); const float k = e.mods.isShiftDown() ? 0.2f : 1.0f, dx = (float) e.getDistanceFromDragStartX() / (q.getWidth() / 3.5f) * k, dy = -(float) e.getDistanceFromDragStartY() / q.getHeight() * k; p().setNorm (grab == 0 ? a : grab == 1 ? d : r, jlimit (0.0f, 1.0f, sx + dx)); if (grab == 1) p().setNorm (s, jlimit (0.0f, 1.0f, sy + dy)); say (grab); }
    void mouseUp (const MouseEvent&) override { if (grab >= 0) for (int i : { a, d, s, r }) p().param (i).endChangeGesture(); grab = -1; repaint(); }
};

// Filter response, as measured from the filter's own formula, over the live spectrum. The node is cutoff and resonance.
struct FilterGraph : Component, Ticker, ModTarget
{
    Host& host; Spectrum& spec; bool drag = false; FilterGraph (Host& h, Spectrum& s) : host (h), spec (s) { host.addTicker (this); setTitle ("Filter response"); } ~FilterGraph() override { host.removeTicker (this); }
    int modParam() const override { return pFlCutoff; } Processor& p() const { return host.proc(); } void tick() override { if (isShowing()) repaint(); }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (20, 14).withTrimmedBottom (16); } float yOf (float db) const { const auto a = area(); return a.getY() + jlimit (0.0f, 1.0f, (24 - db) / 72) * a.getHeight(); } float xOf (float hz) const { const auto a = area(); return a.getX() + Spectrum::posOf (hz) * a.getWidth(); }
    Path curve (float hz) const { const auto a = area(); Path q; const int n = 260, type = (int) p().value (pFlType); const float res = p().engine.shown[pFlRes].load(); for (int i = 0; i <= n; ++i) { const float t = (float) i / n, y = yOf (VoiceFilter::responseDb (type, hz, res, Spectrum::hzAt (t))), x = a.getX() + t * a.getWidth(); i ? q.lineTo (x, y) : q.startNewSubPath (x, y); } return q; }
    void paint (Graphics& g) override
    {
        well (g, getLocalBounds().toFloat().reduced (1), 8); const auto a = area(); const bool on = p().value (pFlOn) > 0.5f; g.setFont (text (11)); for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f }) { const float x = xOf (hz); g.setColour (Colours::white.withAlpha (0.07f)); g.fillRect (x, a.getY(), 0.8f, a.getHeight()); g.setColour (col::dim); g.drawText (hz < 1000 ? String ((int) hz) : String ((int) hz / 1000) + "k", Rectangle<float> (x - 20, a.getBottom() + 3, 40, 14), Justification::centred, false); } for (float db : { 12.0f, 0.0f, -12.0f, -24.0f, -36.0f }) { g.setColour (Colours::white.withAlpha (db == 0 ? 0.28f : 0.07f)); g.fillRect (a.getX(), yOf (db), a.getWidth(), 0.8f); g.setColour (col::dim); g.drawText (String ((int) db), Rectangle<float> (a.getRight() - 24, yOf (db) - 13, 24, 12), Justification::centredRight, false); }
        g.saveState(); g.reduceClipRegion (a.expanded (0, 2).toNearestInt()); { Path s = spec.path (a, 0.92f), f = s; f.lineTo (a.getBottomRight()); f.lineTo (a.getBottomLeft()); f.closeSubPath(); fillUnder (g, f, col::violet, a.getY(), a.getBottom(), 0.55f); g.setColour (col::violet.brighter (0.3f).withAlpha (0.75f)); g.strokePath (s, PathStrokeType (1)); }
        const float hz = p().value (pFlCutoff), sp = p().value (pFlSpread); const Colour c = on ? col::teal : col::dim; const auto k = curve (hz); { Path f = k; f.lineTo (a.getRight(), yOf (0)); f.lineTo (a.getX(), yOf (0)); f.closeSubPath(); g.setColour (c.withAlpha (0.13f)); g.fillPath (f); }
        const float now = p().engine.filterHz.load(); if (on && now > 20 && std::abs (std::log2 (now / hz)) > 0.02f) { g.setColour (col::lime.withAlpha (0.75f)); g.strokePath (curve (now), PathStrokeType (1.2f)); } if (on && std::abs (sp) > 0.02f) { g.setColour (c.withAlpha (0.3f)); g.strokePath (curve (hz * std::exp2 (sp)), PathStrokeType (1)); } glow (g, k, c, 1.8f, on ? 1.0f : 0.2f); g.restoreState();
        const Point<float> n (xOf (hz), yOf (jlimit (-46.0f, 23.0f, VoiceFilter::responseDb ((int) p().value (pFlType), hz, p().value (pFlRes), hz)))); g.setColour (host.dragSource() ? col::mod : Colours::white.withAlpha (0.45f)); g.fillRect (n.x - 0.4f, a.getY(), 0.9f, a.getHeight()); g.setColour (col::glass); g.fillEllipse (Rectangle<float> (12, 12).withCentre (n)); g.setColour (drag || isMouseOver() ? Colours::white : c); g.drawEllipse (Rectangle<float> (12, 12).withCentre (n), 1.8f);
        if (! on) { g.setColour (col::dim); g.setFont (text (13)); g.drawText ("Off. Press power to hear it.", a.withHeight (20), Justification::centredLeft, false); } else { g.setColour (col::lit); g.setFont (text (14)); g.drawText (filterNames[(int) p().value (pFlType)], a.withHeight (20), Justification::centredLeft, false); }
    }
    void say() { host.readout ("Cutoff, Resonance", valueText (pFlCutoff, p().norm (pFlCutoff)) + "  " + valueText (pFlRes, p().norm (pFlRes))); } void mouseMove (const MouseEvent&) override { say(); } void mouseExit (const MouseEvent&) override { host.readout ({}, {}); } float r0 = 0;
    void mouseDown (const MouseEvent& e) override { drag = true; r0 = p().norm (pFlRes); p().checkpoint(); for (int i : { pFlCutoff, pFlRes }) p().param (i).beginChangeGesture(); mouseDrag (e); }
    void mouseDrag (const MouseEvent& e) override { const auto a = area(); p().setValue (pFlCutoff, Spectrum::hzAt (jlimit (0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth()))); p().setNorm (pFlRes, jlimit (0.0f, 1.0f, r0 - (float) e.getDistanceFromDragStartY() / 220.0f)); say(); }
    void mouseUp (const MouseEvent&) override { for (int i : { pFlCutoff, pFlRes }) p().param (i).endChangeGesture(); drag = false; }
};

// What each effect is doing, drawn from its own settings and signal.
struct FxScope : Component, Ticker
{
    Host& host; Spectrum& spec; int fx; float t = 0, sm[3] { 1, 1, 1 }; int grab = -1; struct Slice { int s; }; std::array<int, 24> slices {}; int slot = 0, wait = 0;
    FxScope (Host& h, Spectrum& s, int f) : host (h), spec (s), fx (f) { host.addTicker (this); setTitle (String (moduleNames[fxModule[f]]) + " display"); if (f != 5) setInterceptsMouseClicks (false, false); } ~FxScope() override { host.removeTicker (this); }
    Processor& p() const { return host.proc(); } float v (int i) const { return params()[(size_t) i].denorm (p().engine.shown[i].load()); }
    void tick() override { if (! isShowing()) return; t += 1.0f / 30; for (int i = 0; i < 3; ++i) sm[i] += (p().engine.bandGain[i].load() - sm[i]) * 0.36f; if (fx == 6 && ++wait >= 3) { wait = 0; slot = (slot + 1) % 24; slices[(size_t) slot] = p().value (pGlOn) > 0.5f ? p().engine.glitchState.load() : 0; } repaint(); }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (9, 8); }
    Point<float> eqNode (int i) const { const auto a = area(); const int g = i == 0 ? pEqLow : i == 1 ? pEqMid : pEqHigh; return { a.getX() + Spectrum::posOf (p().value (g + 1)) * a.getWidth(), a.getCentreY() - p().value (g) / 15 * a.getHeight() * 0.46f }; }
    void paint (Graphics& g) override
    {
        well (g, getLocalBounds().toFloat().reduced (1), 5, 1.8f); const auto a = area(); const bool on = p().value (fxOnParam[fx]) > 0.5f; const float al = on ? 1.0f : 0.35f, w = a.getWidth(), h = a.getHeight(), lv = on ? spec.level : 0; g.saveState(); g.reduceClipRegion (a.expanded (2).toNearestInt()); auto line = [&] (int n, auto f) { Path q; for (int i = 0; i <= n; ++i) { const float x = (float) i / (float) n; const Point<float> k (a.getX() + x * w, f (x)); i ? q.lineTo (k) : q.startNewSubPath (k); } return q; };
        switch (fx)
        {
            case 0:     // decay over 6 s, with the pitched-up voice above it
            {
                const float dec = v (pShDecay), sh = v (pShShimmer), pre = v (pShPre) / 1000, mx = v (pShMix); const bool fz = p().value (pShFreeze) > 0.5f; for (int k = 1; k >= 0; --k) { const Colour c = k ? col::magenta : col::violet.brighter (0.15f); auto e = [&] (float x) { const float s = x * 6 - pre * 4; if (s < 0) return a.getBottom(); const float d = fz ? 0.85f : std::exp (-4.6f * s / jmax (0.3f, dec)), r = 0.72f + 0.28f * std::sin (x * 61 + t * (1.4f + lv * 4)) * std::sin (x * 23 - t); const float b = k ? d * sh * (1 - std::exp (-s * 1.6f)) * 1.25f : d; return a.getBottom() - h * 0.95f * b * r * (0.6f + 0.4f * std::sqrt (mx)); }; auto q = line (120, e); Path f = q; f.lineTo (a.getBottomRight()); f.lineTo (a.getBottomLeft()); f.closeSubPath(); fillUnder (g, f, c, a.getY(), a.getBottom(), (0.35f + 0.4f * lv) * al); g.setColour (c.withAlpha (al)); g.strokePath (q, PathStrokeType (1.3f)); } break;
            }
            case 1:     // gain of each band, up or down
            {
                static const char* const n[] = { "Low", "Mid", "High" }; g.setColour (Colours::white.withAlpha (0.2f)); g.fillRect (a.getX(), a.getCentreY(), w, 0.8f); for (int i = 0; i < 3; ++i) { const float cw = w / 3, x = a.getX() + (float) i * cw, db = jlimit (-18.0f, 18.0f, on ? gainToDb (sm[i]) : 0.0f), y = a.getCentreY() - db / 18 * h * 0.5f; const Colour c = db > 0 ? col::teal : col::coral; const auto r = Rectangle<float>::leftTopRightBottom (x + cw * 0.36f, jmin (y, a.getCentreY()), x + cw * 0.92f, jmax (y, a.getCentreY())); g.setGradientFill (ColourGradient (c.withAlpha (0.75f * al), 0, y, c.withAlpha (0.1f), 0, a.getCentreY(), false)); g.fillRect (r); g.setColour (c.withAlpha (al)); g.fillRect (r.getX(), y - 0.8f, r.getWidth(), 1.6f); g.setColour (col::dim); g.setFont (text (11)); g.drawText (n[i], Rectangle<float> (x, a.getY(), cw * 0.34f, h), Justification::centredLeft, false); } break;
            }
            case 2:     // echoes: later is to the right, treble is at the top, spread bends them
            {
                const bool sync = p().value (pSdSync) > 0.5f; const float nn = p().engine.shown[pSdTime].load(), sec = sync ? divBeats[divIndex (nn)] * 60 / (float) p().bpm.load() : delaySeconds (nn), fb = p().value (pSdFreeze) > 0.5f ? 1.0f : v (pSdFeedback), sp = v (pSdSpread), sm2 = v (pSdSmear); const float span = 2.4f; for (int k = 0; k < 16; ++k) { const float tt = sec * (float) (k + 1), l = std::pow (jmin (1.0f, fb * 1.02f), (float) k); if (tt > span * 1.4f || l < 0.03f) break; Path q; for (int i = 0; i <= 12; ++i) { const float y = (float) i / 12, x = a.getX() + tt * std::exp2 (sp * (y - 0.5f) * 1.2f) / span * w; const Point<float> pt (x, a.getBottom() - y * h); i ? q.lineTo (pt) : q.startNewSubPath (pt); } const Colour c = ramp (0.95f - 0.10f * (float) k); g.setColour (c.withAlpha (0.25f * l * al)); g.strokePath (q, PathStrokeType (3 + sm2 * 16)); g.setColour (c.brighter (0.2f).withAlpha (l * al)); g.strokePath (q, PathStrokeType (1.6f)); } break;
            }
            case 3:     // transfer curve
            {
                const float dr = std::exp2 (v (pStDrive) * 5.5f), bias = v (pStHarm) * 0.55f, mx = v (pStMix), comp = 0.95f / std::pow (dr, 0.62f), zero = std::tanh (bias); g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (a.getX(), a.getCentreY(), w, 0.8f); g.fillRect (a.getCentreX(), a.getY(), 0.8f, h); g.setColour (Colours::white.withAlpha (0.16f)); g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 0.8f); auto f = [&] (float x) { const float s = x * 2 - 1, y = lerp (s, (std::tanh (s * dr * 1.6f + bias) - zero) * comp * jmin (2.0f, std::pow (dr, 0.62f)), mx); return a.getCentreY() - jlimit (-1.1f, 1.1f, y) * h * 0.46f; }; const auto q = line (120, f); glow (g, q, col::orange.withAlpha (al), 1.5f, al); const float pk = jlimit (0.0f, 1.0f, jmax (p().peak[0].load(), p().peak[1].load())); if (on && pk > 0.01f) for (float s : { -1.0f, 1.0f }) { const float x = 0.5f + s * pk * 0.5f; g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (5, 5).withCentre ({ a.getX() + x * w, f (x) })); } break;
            }
            case 4:     // three voices and how far each has moved
            { const float rt = v (pChRate), dp = v (pChDepth), wd = v (pChWidth); for (int k = 0; k < 3; ++k) { const Colour c = k == 0 ? col::violet.brighter (0.2f) : k == 1 ? col::teal : col::magenta; const auto q = line (90, [&] (float x) { return a.getCentreY() + ((float) k - 1) * wd * h * 0.22f + std::sin ((x * (1 + rt * 0.8f) + (float) k / 3) * kTwoPi - t * rt * kTwoPi) * dp * h * 0.26f; }); g.setColour (c.withAlpha (0.18f * al)); g.strokePath (q, PathStrokeType (5)); g.setColour (c.withAlpha (al)); g.strokePath (q, PathStrokeType (1.4f)); } break; }
            case 5:
            {
                { Path s = spec.path (a, 0.8f); s.lineTo (a.getBottomRight()); s.lineTo (a.getBottomLeft()); s.closeSubPath(); fillUnder (g, s, col::violet, a.getY(), a.getBottom(), 0.4f * al); } g.setColour (Colours::white.withAlpha (0.14f)); g.fillRect (a.getX(), a.getCentreY(), w, 0.8f); const auto q = line (150, [&] (float x) { const float hz = Spectrum::hzAt (x); float db = 0; for (int i = 0; i < 3; ++i) { const int k = i == 0 ? pEqLow : i == 1 ? pEqMid : pEqHigh; db += Equaliser::responseDb (i, p().value (k + 1), p().value (k), hz); } return a.getCentreY() - db / 15 * h * 0.46f; }); glow (g, q, col::teal.withAlpha (al), 1.4f, al); for (int i = 0; i < 3; ++i) { const auto e = Rectangle<float> (8, 8).withCentre (eqNode (i)); g.setColour (col::glass); g.fillEllipse (e); g.setColour (grab == i ? Colours::white : i == 0 ? col::coral : i == 1 ? col::teal : col::lime); g.drawEllipse (e, 1.6f); } break;
            }
            case 6:     // the last 24 slices: straight, repeated, reversed, repitched
            { static const Colour c[4] = { Colour (0xff343c5e), col::teal, col::coral, col::magenta }; const float cw = w / 24; for (int i = 0; i < 24; ++i) { const int s = slices[(size_t) ((slot + 1 + i) % 24)]; const float hh = h * (s == 0 ? 0.24f : 0.85f) * (0.75f + 0.25f * std::sin ((float) (i * 7 + slot) * 1.7f)); g.setColour (c[s & 3].withAlpha ((s ? 0.9f : 1.0f) * al)); g.fillRoundedRectangle (Rectangle<float> (cw - 2.4f, hh).withCentre ({ a.getX() + ((float) i + 0.5f) * cw, a.getCentreY() }), 1.5f); } break; }
            default:    // one cycle at this word length and sample rate
            { const float q = std::exp2 (v (pCrBits) - 1), hold = jlimit (6.0f, 400.0f, v (pCrRate) / 220.0f), mx = v (pCrMix); g.setColour (Colours::white.withAlpha (0.18f)); g.strokePath (line (90, [&] (float x) { return a.getCentreY() - fsin (x) * h * 0.42f; }), PathStrokeType (1)); Path s; float py = 0; for (int i = 0; i <= (int) w; ++i) { const float x = (float) i / w, xh = std::floor (x * hold) / hold, y = a.getCentreY() - lerp (fsin (x), std::floor (fsin (xh) * q * 0.9f + 0.5f) / (q * 0.9f), mx) * h * 0.42f; if (i == 0) s.startNewSubPath (a.getX(), y); else { s.lineTo (a.getX() + (float) i, py); s.lineTo (a.getX() + (float) i, y); } py = y; } g.setColour (col::lime.withAlpha (0.2f * al)); g.strokePath (s, PathStrokeType (4)); g.setColour (col::lime.withAlpha (al)); g.strokePath (s, PathStrokeType (1.3f)); break; }
        }
        g.restoreState();
    }
    void mouseDown (const MouseEvent& e) override { grab = -1; float bd = 20; for (int i = 0; i < 3; ++i) { const float d = eqNode (i).getDistanceFrom (e.position); if (d < bd) { bd = d; grab = i; } } if (grab < 0) return; p().checkpoint(); const int k = grab == 0 ? pEqLow : grab == 1 ? pEqMid : pEqHigh; p().param (k).beginChangeGesture(); p().param (k + 1).beginChangeGesture(); if (p().value (pEqOn) < 0.5f) { p().setValue (pEqOn, 1); host.changed(); } }
    void mouseDrag (const MouseEvent& e) override { if (grab < 0) return; const auto a = area(); const int k = grab == 0 ? pEqLow : grab == 1 ? pEqMid : pEqHigh; p().setValue (k + 1, Spectrum::hzAt (jlimit (0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth()))); float db = (a.getCentreY() - e.position.y) / (a.getHeight() * 0.46f) * 15; if (std::abs (db) < 0.6f) db = 0; p().setValue (k, db); host.readout (grab == 0 ? "Low" : grab == 1 ? "Mid" : "High", valueText (k, p().norm (k)) + "  " + valueText (k + 1, p().norm (k + 1))); }
    void mouseUp (const MouseEvent&) override { if (grab >= 0) { const int k = grab == 0 ? pEqLow : grab == 1 ? pEqMid : pEqHigh; p().param (k).endChangeGesture(); p().param (k + 1).endChangeGesture(); } grab = -1; host.readout ({}, {}); }
};

// The layer's own oscillator, rendered at C3 by the same code that plays it.
struct OscScope : Component, Ticker
{
    Host& host; int layer; std::array<float, 4> key { -1, 0, 0, 0 }; const SampleData* was = nullptr; std::vector<float> w; float lv = 0; std::unique_ptr<LayerVoice> voice = std::make_unique<LayerVoice>();
    OscScope (Host& h, int l) : host (h), layer (l) { setBufferedToImage (true); host.addTicker (this); setInterceptsMouseClicks (false, false); } ~OscScope() override { host.removeTicker (this); }
    void tick() override
    {
        if (! isShowing()) return; auto& p = host.proc(); const std::array<float, 4> k { p.value (layerP (layer, LSound)), std::round (p.engine.shown[layerP (layer, LColour)].load() * 60) / 60, std::round (p.engine.shown[layerP (layer, LShape)].load() * 60) / 60, p.norm (layerP (layer, LDecay)) }; const auto* s = p.sample (2 + layer); const float l = jmin (1.0f, std::sqrt (p.engine.layerLevel[layer].load()) * 1.3f), o = lv; lv = l > lv ? l : lv * 0.865f; bool ch = std::abs (o - lv) > 0.004f;
        if (k != key || s != was) { key = k; was = s; const float sr = 48000, f = 130.81f; const LayerSettings ls { (int) k[0], k[1], k[2], 0, p.value (layerP (layer, LDecay)) }; *voice = LayerVoice(); voice->start (layer, ls, 0.8f, f, sr, 7, s); float L[32], R[32]; std::vector<float> x; const int per = (int) (sr / f); for (int i = 0; i < 60 + per * 3 / 32; ++i) { voice->render (L, R, 32, f, f, ls, sr); if (i >= 57) for (float v : L) x.push_back (v); } size_t z = 0; for (size_t i = 1; i < (size_t) per && i < x.size(); ++i) if (x[i - 1] <= 0 && x[i] > 0) { z = i; break; } w.assign (x.begin() + (long) z, x.begin() + (long) jmin (x.size(), z + (size_t) (per * 2))); float pk = 1.0e-4f; for (float v : w) pk = jmax (pk, std::abs (v)); for (float& v : w) v = finiteBits (v) ? v / pk : 0.0f; ch = true; }
        if (ch) repaint();
    }
    void paint (Graphics& g) override
    {
        well (g, getLocalBounds().toFloat().reduced (1), 5, 1.8f); const auto a = getLocalBounds().toFloat().reduced (9, 8); const Colour c = col::layer[layer]; g.setColour (Colours::white.withAlpha (0.09f)); g.fillRect (a.getX(), a.getCentreY(), a.getWidth(), 0.8f); if (w.size() < 8) return; Path q; const int n = (int) a.getWidth(); for (int i = 0; i <= n; ++i) { const float x = (float) i / (float) n * (float) (w.size() - 2); const int k = (int) x; const float y = lerp (w[(size_t) k], w[(size_t) k + 1], x - (float) k); const Point<float> pt (a.getX() + (float) i, a.getCentreY() - y * a.getHeight() * 0.45f); i ? q.lineTo (pt) : q.startNewSubPath (pt); } glow (g, q, c.withMultipliedBrightness (0.72f + 0.28f * lv), 1.4f, 0.5f + 1.3f * lv); g.setColour (c.withAlpha (0.8f)); g.fillRect (a.getX(), a.getBottom() + 2.5f, a.getWidth() * lv, 1.6f);
    }
};
} // namespace prism::ui
