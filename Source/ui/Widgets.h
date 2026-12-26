#pragma once
#include "Style.h"

namespace prism::ui
{
struct ModTarget { virtual ~ModTarget() = default; virtual int modParam() const = 0; };

inline String fullName (int i) { return hostName (i); }
inline bool isSynced (Processor& p, int i) { for (int k = 0; k < kLfos; ++k) if (i == lfoP (k, 0)) return p.value (lfoP (k, 2)) > 0.5f; return i == pSdTime && p.value (pSdSync) > 0.5f; }
inline String shownValue (Processor& p, int i)
{
    if (i == pGrainDensity && p.value (pGrainSync) > 0.5f) return divNames[8 + (int) (jlimit (0.0f, 0.999f, std::log2 (p.value (pGrainDensity)) / 6.5f) * 6)]; return valueText (i, p.norm (i), isSynced (p, i));
}

// Base for a control bound to one parameter.
struct ParamControl : Component, Ticker, ModTarget
{
    Host& host; int index; Colour colour; float shownNorm = -1, shownMod = -1, shownDepth = -9, disp = -1; bool over = false, dragging = false, synced = false; int shownDrag = -1;
    ParamControl (Host& h, int i, Colour c) : host (h), index (i), colour (c) { host.addTicker (this); setRepaintsOnMouseActivity (false); setBufferedToImage (true); setTitle (fullName (i)); disp = h.proc().norm (i); }
    ~ParamControl() override { host.bubble (nullptr, {}); host.removeTicker (this); }
    Processor& p() const { return host.proc(); }
    int modParam() const override { return params()[(size_t) index].mod ? index : -1; }
    float depth() const { float d = 0; for (auto& r : p().meta.routes) if (r.src != 0 && r.dst == index) d += std::abs (r.amt); return d; }
    void tick() override
    {
        if (! isShowing()) return; const float n = p().norm (index), m = p().engine.shown[index].load (std::memory_order_relaxed), d = depth(); const bool s = isSynced (p(), index); const int ds = host.dragSource();
        const float old = disp; disp = dragging || host.calm() || std::abs (n - disp) < 0.002f ? n : disp + (n - disp) * 0.48f;      // presets and Dice move controls; they do not jump
        if (disp != old || std::abs (n - shownNorm) > 0.0005f || std::abs (m - shownMod) > 0.004f || d != shownDepth || s != synced || ds != shownDrag) { const bool same = std::abs (n - shownNorm) <= 0.0005f; shownNorm = n; shownMod = m; shownDepth = d; synced = s; shownDrag = ds; repaint(); if (over && ! same) report(); }
    }
    void report() { const auto v = shownValue (p(), index); host.readout (fullName (index), v); host.bubble (this, v); }
    void mouseEnter (const MouseEvent&) override { over = true; report(); repaint(); }
    void mouseExit (const MouseEvent&) override { over = false; host.readout ({}, {}); host.bubble (nullptr, {}); repaint(); }
    void begin() { if (! keepsOwnValue (index)) p().checkpoint(); p().param (index).beginChangeGesture(); dragging = true; }
    void end() { if (dragging) { p().param (index).endChangeGesture(); dragging = false; repaint(); } }
    void put (float n) { p().setNorm (index, jlimit (0.0f, 1.0f, n)); report(); }
    void mouseDoubleClick (const MouseEvent&) override { begin(); put (params()[(size_t) index].norm (params()[(size_t) index].def)); end(); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto& d = params()[(size_t) index]; if (d.curve == Curve::Step) { if (std::abs (w.deltaY) < 0.02f) return; const float st = 1.0f / jmax (1.0f, d.hi - d.lo); put (p().norm (index) + (w.deltaY > 0 ? st : -st)); return; }
        put (p().norm (index) + w.deltaY * (e.mods.isShiftDown() ? 0.03f : 0.2f));
    }
    void menu()
    {
        PopupMenu m; m.addSectionHeader (fullName (index)); m.addItem (1, "Reset to default"); m.addItem (2, "Type a value"); bool any = false;
        for (int r = 0; r < kRoutes; ++r) { const auto& q = p().meta.routes[(size_t) r]; if (q.src != 0 && q.dst == index) { if (! any) m.addSeparator(); any = true; m.addItem (100 + r, "Remove " + String (srcNames[q.src]) + " (" + String (roundToInt (q.amt * 100)) + "%)"); } }
        if (modParam() >= 0) { PopupMenu s; for (int k = 1; k < kSources; ++k) s.addItem (200 + k, srcNames[k]); m.addSeparator(); m.addSubMenu ("Modulate with", s); }
        Component::SafePointer<ParamControl> self (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (editorOf (this)), [self] (int c)
        {
            if (self == nullptr || c == 0) return; auto& pr = self->p();
            if (c == 1) { self->begin(); self->put (params()[(size_t) self->index].norm (params()[(size_t) self->index].def)); self->end(); }
            else if (c == 2) self->typeValue();
            else if (c >= 200) addRoute (self->host, c - 200, self->index);
            else if (c >= 100) { pr.checkpoint(); pr.meta.routes[(size_t) (c - 100)] = {}; pr.syncShared(); self->host.changed(); }
        });
    }
    static void addRoute (Host& h, int src, int dst)
    {
        auto& pr = h.proc(); for (auto& r : pr.meta.routes) if (r.src == src && r.dst == dst) { h.readout ("Already routed", String (srcNames[src]) + " to " + fullName (dst)); return; }
        for (auto& r : pr.meta.routes) if (r.src == 0) { pr.checkpoint(); r = { src, dst, 0.25f, 0 }; pr.syncShared(); h.changed(); h.readout (String (srcNames[src]) + " to " + fullName (dst), "25%"); return; }
        h.readout ("All " + String (kRoutes) + " routes are in use", "Remove one first");
    }
    void typeValue()
    {
        auto* ed = new TextEditor(); auto* top = editorOf (this); auto r = top->getLocalArea (this, getLocalBounds()).withSizeKeepingCentre (92, 26); top->addAndMakeVisible (ed); ed->setBounds (r); ed->setFont (text (13)); ed->setText (shownValue (p(), index), false); ed->selectAll(); ed->grabKeyboardFocus();
        Component::SafePointer<ParamControl> self (this); Component::SafePointer<TextEditor> e (ed); auto done = std::make_shared<bool> (false);
        auto finish = [self, e, done] (bool ok) { if (*done || e == nullptr) return; *done = true; if (ok && self != nullptr) { self->begin(); self->put (self->p().param (self->index).getValueForText (e->getText())); self->end(); } MessageManager::callAsync ([e] { delete e.getComponent(); }); };
        ed->onReturnKey = [finish] { finish (true); }; ed->onEscapeKey = [finish] { finish (false); }; ed->onFocusLost = [finish] { finish (true); };
    }
    bool isTarget() const { return host.dragSource() != 0 && modParam() >= 0; }
    bool bipolar() const { const auto& d = params()[(size_t) index]; return d.lo < 0 && d.hi > 0 && index != pLevel; }
};

// A moulded cap with its long, soft shadow. `flat` is the wide disc of the macro knobs.
inline void drawCap (Graphics& g, Point<float> c, float R, bool flat)
{
    const float box = R * 4.4f; drawSprite (g, flat ? "disc" : "cap", Rectangle<float> (std::round (box), std::round (box)).withCentre (c), [&] (Graphics& q)
    {
        const Point<float> o (std::round (box) * 0.5f, std::round (box) * 0.5f); auto e = [&] (float r, float dy = 0) { return Rectangle<float> (r * 2, r * 2).withCentre (o.translated (0, dy)); }; Path body; body.addEllipse (e (R * 0.96f));
        DropShadow (Colour (0xff5d7596).withAlpha (0.34f), roundToInt (R * 0.85f), { 0, roundToInt (R * 0.72f) }).drawForPath (q, body); DropShadow (Colour (0xff4a5f80).withAlpha (0.40f), jmax (2, roundToInt (R * 0.22f)), { 0, jmax (1, roundToInt (R * 0.14f)) }).drawForPath (q, body);
        if (flat)
        {
            q.setGradientFill (ColourGradient (Colours::white, o.x, o.y - R, Colour (0xffc4d2e6), o.x, o.y + R, false)); q.fillEllipse (e (R)); q.setGradientFill (ColourGradient (Colour (0xfff7fbff), o.x, o.y - R, Colour (0xffe3ecf9), o.x, o.y + R, false)); q.fillEllipse (e (R * 0.975f, -R * 0.012f));
            q.setGradientFill (ColourGradient (Colour (0xffe9f1fc), o.x, o.y - R * 0.8f, Colour (0xffeff5fe), o.x, o.y + R * 0.8f, false)); q.fillEllipse (e (R * 0.86f));
        }
        else
        {
            ColourGradient s (Colours::white, o.x, o.y - R, Colour (0xff93a5c1), o.x, o.y + R, false); s.addColour (0.42, Colour (0xffeef3fb)); s.addColour (0.75, Colour (0xffc3cfe2)); q.setGradientFill (s); q.fillEllipse (e (R)); q.setColour (Colours::white.withAlpha (0.8f)); q.drawEllipse (e (R - 0.5f), 0.8f);
            q.setGradientFill (ColourGradient (Colours::white, o.x, o.y - R * 0.7f, Colour (0xffdfe8f5), o.x, o.y + R * 0.72f, false)); q.fillEllipse (e (R * 0.71f)); q.setGradientFill (ColourGradient (Colour (0xffedf3fc), o.x, o.y - R * 0.6f, Colour (0xfff6faff), o.x, o.y + R * 0.6f, false)); q.fillEllipse (e (R * 0.65f));
        }
    });
}

enum class KnobStyle { Tile, Open, Large };
struct Knob : ParamControl
{
    String label; float start = 0; KnobStyle style;
    Knob (Host& h, int i, const String& l, Colour c = col::violet, KnobStyle s = KnobStyle::Tile) : ParamControl (h, i, c), label (l), style (s) { setMouseCursor (MouseCursor::UpDownResizeCursor); }
    static constexpr float a0 = -2.36f, a1 = 2.36f;
    static Path arc (Point<float> c, float r, float from, float to) { Path p; p.addCentredArc (c.x, c.y, r, r, 0, a0 + (a1 - a0) * from, a0 + (a1 - a0) * to, true); return p; }
    static Point<float> onRing (Point<float> c, float r, float n) { const float a = a0 + (a1 - a0) * n; return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }
    void paint (Graphics& g) override
    {
        if (style == KnobStyle::Large) { paintLarge (g); return; }
        const auto b = getLocalBounds().toFloat(); const float lh = label.isEmpty() ? 0.0f : 17.0f, sz = jmin (b.getWidth(), b.getHeight() - lh); const auto box = Rectangle<float> (sz, sz).withCentre ({ b.getCentreX(), (b.getHeight() - lh) * 0.5f }); const bool tile = style == KnobStyle::Tile; const Point<float> c = box.getCentre().translated (0, tile ? sz * 0.03f : 0);
        const float n = disp, m = p().engine.shown[index].load(), dp = depth(); const auto& d = params()[(size_t) index];
        if (tile) { g.setGradientFill (ColourGradient (Colour (0xffcfdaec), box.getX(), box.getY(), Colour (0xffdde6f3), box.getX(), box.getBottom(), false)); g.fillRoundedRectangle (box, 5); }
        if (isTarget()) { g.setColour (col::mod.withAlpha (isMouseOver() ? 0.65f : 0.35f)); g.fillRoundedRectangle (box, 5); }
        const float R = sz * (tile ? 0.355f : 0.44f), th = jmax (2.6f, R * 0.13f); drawCap (g, c, R - th * 1.35f, false); const auto cap = PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded), in = PathStrokeType (th * 0.52f, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour (col::rim); g.strokePath (arc (c, R, 0, 1), cap); const float from = bipolar() ? d.norm (0) : 0.0f; if (std::abs (n - from) > 0.004f) { g.setColour (colour.brighter (over ? 0.25f : 0.0f)); g.strokePath (arc (c, R, jmin (from, n), jmax (from, n)), in); }
        { Path t; const float y = c.y - R - th * 0.5f; t.addTriangle (c.x - 2.2f, y, c.x + 2.2f, y, c.x, y - 3.4f); g.setColour (col::rim); g.fillPath (t); }
        const auto q0 = onRing (c, R * 0.34f, n), q1 = onRing (c, R * 0.52f, n); Path dash; dash.startNewSubPath (q0); dash.lineTo (q1); const float dw = jmax (2.2f, R * 0.13f); g.setColour (colour); g.strokePath (dash, PathStrokeType (dw, PathStrokeType::curved, PathStrokeType::rounded)); g.setColour (Colour (0xffeef3ff)); g.strokePath (dash, PathStrokeType (dw * 0.38f, PathStrokeType::curved, PathStrokeType::rounded));
        if (dp > 0) { const float ro = R + th * 0.5f + 1.7f; g.setColour (col::mod.darker (0.35f)); g.strokePath (arc (c, ro, jlimit (0.0f, 1.0f, n - dp), jlimit (0.0f, 1.0f, n + dp)), PathStrokeType (1.3f)); const auto k = onRing (c, R, m); g.setColour (col::mod); g.fillEllipse (Rectangle<float> (th * 1.15f, th * 1.15f).withCentre (k)); if (tile) led (g, box.getTopRight().translated (-6.5f, 6.5f), col::mod, 0.35f + 0.65f * jlimit (0.0f, 1.0f, std::abs (m - n) / jmax (0.02f, dp)), 2.4f); }
        if (label.isNotEmpty()) { g.setColour (over ? col::ink : col::soft); g.setFont (text (12.2f)); g.drawFittedText (label, getLocalBounds().removeFromBottom ((int) lh).expanded (4, 0), Justification::centred, 1, 0.8f); }
    }
    // Macro knob: a flat white disc inside a dark channel of lit bars.
    void paintLarge (Graphics& g)
    {
        const auto b = getLocalBounds().toFloat(); const float sz = jmin (b.getWidth(), b.getHeight() - 26), n = disp; const Point<float> c (b.getCentreX(), sz * 0.5f + 1); const float R = sz * 0.455f, th = R * 0.145f, Rm = R - th * 0.5f;
        drawSprite (g, "halo", Rectangle<float> (std::round (sz), std::round (sz)).withCentre (c), [&] (Graphics& q) { const auto e = Rectangle<float> (0, 0, std::round (sz), std::round (sz)).reduced (1); q.setColour (Colours::white.withAlpha (0.9f)); q.fillEllipse (e.translated (0, 0.8f)); q.setGradientFill (ColourGradient (Colour (0xffc9d6e6), 0, 0, Colour (0xffdbe5f1), 0, sz, false)); q.fillEllipse (e.reduced (0.6f)); });
        if (isTarget()) { g.setColour (col::mod.withAlpha (isMouseOver() ? 0.6f : 0.3f)); g.fillEllipse (Rectangle<float> (sz, sz).withCentre (c)); }
        g.setColour (Colour (0xff232840)); g.strokePath (arc (c, Rm, 0, 1), PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded)); for (float k : { 0.0f, 0.5f, 1.0f }) { const auto a = onRing (c, R - 0.5f, k), e = onRing (c, R + R * 0.075f, k); g.drawLine ({ a, e }, 1.8f); }
        const int N = 76, lit = roundToInt (n * N); auto heat = [] (float t) { return t < 0.18f ? mix (col::amber, Colour (0xfff4ec7a), t / 0.18f) : t < 0.7f ? Colour (0xfff4ec7a) : mix (Colour (0xfff4ec7a), Colour (0xffff5a5a), (t - 0.7f) / 0.24f); };
        if (lit > 0) { const float s = 0.16f; for (int k = 0; k < 4; ++k) { const float u0 = n * (float) k / 4, u1 = n * (float) (k + 1) / 4; g.setColour (heat (u1).withAlpha (s)); g.strokePath (arc (c, Rm, u0, u1), PathStrokeType (th * 1.75f)); } }
        for (int i = 0; i < N; ++i) { const float t = ((float) i + 0.5f) / N; if (i >= lit) { if (i % 2) continue; g.setColour (Colours::white.withAlpha (0.06f)); } else g.setColour (heat (t)); g.drawLine ({ onRing (c, Rm - th * 0.27f, t), onRing (c, Rm + th * 0.27f, t) }, 1.5f); }
        drawCap (g, c, R - th * 1.65f, true); const auto k = onRing (c, R * 0.52f, n); const float dr = R * 0.085f; g.setGradientFill (ColourGradient (Colour (0xffa6b7d2), k.x, k.y - dr, Colour (0xffcad7ea), k.x, k.y + dr, false)); g.fillEllipse (Rectangle<float> (dr * 2, dr * 2).withCentre (k));
        const auto l = Rectangle<float> (jmin (108.0f, b.getWidth()), 21).withCentre ({ b.getCentreX(), b.getBottom() - 11 }); g.setColour (col::groove.withAlpha (over ? 1.0f : 0.8f)); g.fillRoundedRectangle (l, 10.5f); g.setColour (Colours::white.withAlpha (0.8f)); g.drawHorizontalLine ((int) l.getBottom(), l.getX() + 9, l.getRight() - 9); g.setColour (col::ink); g.setFont (text (13.5f)); g.drawText (label, l, Justification::centred, false);
    }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } start = p().norm (index); last = e.position; begin(); }
    void mouseDrag (const MouseEvent& e) override { if (! dragging) return; start = jlimit (0.0f, 1.0f, start + ((last.y - e.position.y) + (e.position.x - last.x) * 0.5f) * (e.mods.isShiftDown() ? 0.0008f : 0.005f)); last = e.position; put (start); }
    void mouseUp (const MouseEvent&) override { end(); }
    Point<float> last;
};

// Bar inside a dark display: the layer grid.
struct Bar : ParamControl
{
    float start = 0; Bar (Host& h, int i, Colour c) : ParamControl (h, i, c) {}
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f); const float n = disp, rad = jmin (2.5f, r.getHeight() * 0.5f); const bool bi = params()[(size_t) index].lo < 0;
        g.setColour (isTarget() ? col::mod.withAlpha (isMouseOver() ? 0.45f : 0.22f) : Colours::white.withAlpha (over ? 0.14f : 0.065f)); g.fillRoundedRectangle (r, rad);
        if (bi) { const float c = r.getCentreX(), x = r.getX() + r.getWidth() * n; g.setColour (colour.withAlpha (0.85f)); g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (c, x), r.getY() + 1, jmax (c, x), r.getBottom() - 1)); g.setColour (over ? col::lit : colour.brighter (0.3f)); g.fillRect (x - 0.8f, r.getY(), 1.6f, r.getHeight()); }
        else if (n > 0.003f) { const auto f = r.withWidth (jmax (rad * 2, r.getWidth() * n)); g.setGradientFill (ColourGradient (colour.withAlpha (0.35f), f.getX(), 0, colour, f.getRight(), 0, false)); g.fillRoundedRectangle (f, rad); g.setColour (colour.brighter (0.6f)); g.fillRect (f.getRight() - 1.6f, f.getY(), 1.6f, f.getHeight()); }
        if (depth() > 0) { const float m = p().engine.shown[index].load(); g.setColour (col::mod); g.fillRect (Rectangle<float> (2, r.getHeight() + 1).withCentre ({ r.getX() + r.getWidth() * m, r.getCentreY() })); }
    }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } start = p().norm (index); begin(); if (! e.mods.isShiftDown() && params()[(size_t) index].lo >= 0) { put ((float) e.x / (float) getWidth()); start = p().norm (index); } }
    void mouseDrag (const MouseEvent& e) override { if (dragging) put (start + (float) e.getDistanceFromDragStartX() / (float) getWidth() * (e.mods.isShiftDown() ? 0.2f : 1.0f)); }
    void mouseUp (const MouseEvent&) override { end(); }
};

// Long slot with a white slider: Deviance and Grain Morph.
struct Fader : ParamControl
{
    float start = 0; Fader (Host& h, int i, Colour c) : ParamControl (h, i, c) {}
    static constexpr float cw = 34;
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); const auto s = r.withSizeKeepingCentre (r.getWidth(), 10); const float x = s.getX() + cw * 0.5f + disp * (s.getWidth() - cw); g.setColour (Colours::white.withAlpha (0.9f)); g.fillRoundedRectangle (s.translated (0, 1), 5); g.setColour (isTarget() ? col::mod : col::rim); g.fillRoundedRectangle (s, 5);
        const int N = (int) (s.getWidth() - 16) / 4; for (int i = 0; i < N; ++i) { const float q = s.getX() + 8 + (float) i * 4, t = (float) i / (float) N; const bool on = q < x; g.setColour (on ? mix (colour, col::magenta, t * 0.7f) : Colours::white.withAlpha (0.07f)); g.fillRect (q, s.getY() + 3, 1.7f, 4.0f); }
        if (disp > 0.01f) { g.setGradientFill (ColourGradient (colour.withAlpha (0.0f), s.getX(), 0, colour.withAlpha (0.28f), x, 0, false)); g.fillRoundedRectangle (s.withRight (x), 5); }
        const auto h = Rectangle<float> (cw, r.getHeight() - 3).withCentre ({ x, r.getCentreY() - 0.5f }); drawSprite (g, "slide", h.expanded (12, 12).toNearestInt().toFloat(), [&] (Graphics& q) { const auto k = Rectangle<float> (12, 12, h.getWidth(), h.getHeight()); const auto o = rounded (k, k.getHeight() * 0.5f); DropShadow (Colour (0xff4a5f80).withAlpha (0.45f), 7, { 0, 4 }).drawForPath (q, o); q.setGradientFill (ColourGradient (Colours::white, 0, k.getY(), Colour (0xffd9e3f1), 0, k.getBottom(), false)); q.fillPath (o); });
        g.setColour (over ? colour : col::shade.darker (0.12f)); g.fillRoundedRectangle (Rectangle<float> (2, h.getHeight() * 0.5f).withCentre (h.getCentre()), 1);
    }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } begin(); const float x = cw * 0.5f + p().norm (index) * ((float) getWidth() - cw); if (std::abs (e.position.x - x) > cw * 0.6f) put ((e.position.x - cw * 0.5f) / ((float) getWidth() - cw)); start = p().norm (index); }
    void mouseDrag (const MouseEvent& e) override { if (dragging) put (start + (float) e.getDistanceFromDragStartX() / ((float) getWidth() - cw) * (e.mods.isShiftDown() ? 0.2f : 1.0f)); }
    void mouseUp (const MouseEvent&) override { end(); }
};

// Stepped choice: pale tab with a cut corner, arrows at the right. A click on the name opens the full list.
inline void paintChoice (Graphics& g, Rectangle<float> r, const String& label, const String& v, bool over, bool dark = false)
{
    if (label.isNotEmpty()) { g.setColour (dark ? col::dim : col::soft); g.setFont (text (12)); g.drawText (label, r.removeFromTop (16), Justification::centredLeft, false); }
    r = r.reduced (0.5f); g.setColour (dark ? Colours::white.withAlpha (over ? 0.13f : 0.07f) : over ? Colour (0xffdde6f5) : col::tab); g.fillPath (rounded (r, 8, false, false, false, true)); const Colour k = dark ? col::lit : col::ink; chevron (g, { r.getRight() - 25, r.getCentreY() }, -1, 0, k, 3.6f); chevron (g, { r.getRight() - 11, r.getCentreY() }, 1, 0, k, 3.6f);
    g.setFont (text (12.8f)); g.setColour (k); g.drawFittedText (v, r.withTrimmedLeft (8).withTrimmedRight (34).toNearestInt(), Justification::centredLeft, 1, 0.78f);
}
struct Stepper : ParamControl
{
    String label; bool dark = false; Stepper (Host& h, int i, const String& l) : ParamControl (h, i, col::violet), label (l) {}
    void paint (Graphics& g) override { paintChoice (g, getLocalBounds().toFloat(), label, valueText (index, p().norm (index)), over, dark); }
    void mouseDown (const MouseEvent& e) override
    {
        const auto& d = params()[(size_t) index]; const int n = (int) (d.hi - d.lo) + 1, cur = (int) (p().value (index) - d.lo);
        if (e.x > getWidth() - 34) { begin(); p().setValue (index, d.lo + (float) ((cur + (e.x < getWidth() - 18 ? n - 1 : 1)) % n)); end(); report(); host.changed(); return; }
        if (index >= pMat0 && index <= pMat3) { host.pickMatter (index - pMat0); return; }
        PopupMenu m; for (int i = 0; i < n; ++i) m.addItem (i + 1, valueText (index, d.norm (d.lo + (float) i)), true, i == cur); Component::SafePointer<Stepper> self (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (editorOf (this)).withItemThatMustBeVisible (cur + 1), [self] (int c) { if (self != nullptr && c > 0) { self->begin(); self->p().setValue (self->index, params()[(size_t) self->index].lo + (float) (c - 1)); self->end(); self->host.changed(); } });
    }
    void mouseDoubleClick (const MouseEvent&) override {}
};
struct MenuBox : Component      // the same, for values that are not host parameters
{
    String label; std::function<String()> show; std::function<void (int)> nudge; std::function<void()> open; Host& host; bool dark = false; MenuBox (Host& h, const String& l) : label (l), host (h) { setTitle (l); setRepaintsOnMouseActivity (true); setBufferedToImage (true); }
    void paint (Graphics& g) override { paintChoice (g, getLocalBounds().toFloat(), label, show(), isMouseOver(), dark); }
    void mouseDown (const MouseEvent& e) override { if (e.x > getWidth() - 34) nudge (e.x < getWidth() - 18 ? -1 : 1); else open(); repaint(); }
};

// Slide switch: the white cap uncovers violet when on.
struct Toggle : ParamControl
{
    String label; bool dark = false; float pos = -1; Toggle (Host& h, int i, const String& l, Colour c = col::violet) : ParamControl (h, i, c), label (l) {}
    void tick() override { ParamControl::tick(); if (! isShowing()) return; const float w = p().value (index) > 0.5f ? 1.0f : 0.0f; if (pos < 0) pos = w; if (pos != w) { pos = std::abs (w - pos) < 0.02f ? w : pos + (w - pos) * 0.64f; repaint(); } }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); const float t = jmax (0.0f, pos); auto s = r.removeFromLeft (36).withSizeKeepingCentre (33, 16); g.setColour (Colours::white.withAlpha (dark ? 0.08f : 0.95f)); g.fillRoundedRectangle (s.translated (0, 1), 8); g.setColour (mix (dark ? Colour (0xff343c5c) : Colour (0xffb4c3da), colour, t)); g.fillRoundedRectangle (s, 8);
        const auto k = Rectangle<float> (18, 14).withCentre ({ s.getX() + 10 + t * (s.getWidth() - 20), s.getCentreY() }); g.setColour (Colour (0xff3d4e6e).withAlpha (0.35f)); g.fillRoundedRectangle (k.translated (0, 1.6f), 7); g.setGradientFill (ColourGradient (Colours::white, 0, k.getY(), Colour (0xffdde6f3), 0, k.getBottom(), false)); g.fillRoundedRectangle (k, 7); g.setColour (mix (col::shade, colour, t)); g.fillRect (Rectangle<float> (1.4f, 6).withCentre (k.getCentre()));
        g.setColour (dark ? (over ? col::lit : col::dim) : over ? col::ink : col::soft); g.setFont (text (12.5f)); g.drawFittedText (label, r.withTrimmedLeft (6).toNearestInt(), Justification::centredLeft, 1, 0.8f);
    }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } begin(); put (p().value (index) > 0.5f ? 0.0f : 1.0f); end(); host.changed(); repaint(); }
    void mouseDoubleClick (const MouseEvent&) override {}
};

struct Click : Component
{
    std::function<void()> onClick, onRight; std::function<void (Graphics&, Rectangle<float>, bool)> draw; String tip, tipValue; Host& host;
    Click (Host& h, const String& t = {}, const String& v = {}) : tip (t), tipValue (v), host (h) { setTitle (t); setRepaintsOnMouseActivity (true); setBufferedToImage (true); }
    void paint (Graphics& g) override { if (draw) draw (g, getLocalBounds().toFloat(), isMouseOver()); }
    void mouseEnter (const MouseEvent& e) override { Component::mouseEnter (e); if (tip.isNotEmpty()) host.readout (tip, tipValue); repaint(); }
    void mouseExit (const MouseEvent& e) override { Component::mouseExit (e); host.readout ({}, {}); repaint(); }
    void mouseUp (const MouseEvent& e) override { if (! getLocalBounds().contains (e.getPosition())) return; if (e.mods.isPopupMenu() && onRight) { onRight(); return; } if (onClick) onClick(); }
};
// Dark or violet key with a word on it.
inline std::function<void (Graphics&, Rectangle<float>, bool)> wordKey (const String& s, std::function<Key()> k, float size = 13) { return [s, k, size] (Graphics& g, Rectangle<float> r, bool o) { const Key q = k ? k() : Key::Dark; keycap (g, r.reduced (0.8f), q, o); g.setColour (keyText (q)); g.setFont (text (size)); g.drawText (s, r, Justification::centred, false); }; }

inline void drawLock (Graphics& g, Point<float> c, bool locked, Colour k)
{ const auto b = Rectangle<float> (9, 6.6f).withCentre ({ c.x, c.y + 2.4f }); Path s; s.addCentredArc (b.getCentreX() + (locked ? 0 : 3.6f), b.getY(), 2.7f, 3.8f, 0, -1.571f, 1.571f, true); g.setColour (k); g.strokePath (s, PathStrokeType (1.4f)); g.fillRoundedRectangle (b, 1.4f); }
inline void drawDie (Graphics& g, Rectangle<float> r, Colour face, Colour pip, int value)
{
    g.setColour (face); g.fillRoundedRectangle (r, r.getWidth() * 0.2f); const float u = r.getWidth() * 0.26f, s = r.getWidth() * 0.18f; auto dot = [&] (int x, int y) { g.fillEllipse (Rectangle<float> (s, s).withCentre ({ r.getCentreX() + (float) x * u, r.getCentreY() + (float) y * u })); }; g.setColour (pip);
    if (value & 1) dot (0, 0); if (value > 1) { dot (-1, -1); dot (1, 1); } if (value > 3) { dot (1, -1); dot (-1, 1); } if (value == 6) { dot (-1, 0); dot (1, 0); }
}

struct LockButton : Click, Ticker
{
    int module; bool was = false; LockButton (Host& h, int m) : Click (h, String (moduleNames[m]) + " lock", "Dice skips a locked module"), module (m)
    {
        draw = [this] (Graphics& g, Rectangle<float> r, bool o) { const bool l = host.proc().locks[(size_t) module]; if (o || l) { g.setColour (l ? col::violet : Colours::white.withAlpha (0.55f)); g.fillRoundedRectangle (r.withSizeKeepingCentre (19, 19), 4.5f); } drawLock (g, r.getCentre().translated (0, -0.5f), l, l ? Colours::white : col::soft); };
        onClick = [this] { auto& l = host.proc().locks[(size_t) module]; l = ! l; repaint(); }; host.addTicker (this);
    }
    ~LockButton() override { host.removeTicker (this); }
    void tick() override { const bool l = host.proc().locks[(size_t) module]; if (l != was) { was = l; repaint(); } }
};
struct DieButton : Click
{
    int module, face = 5; DieButton (Host& h, int m) : Click (h, "Dice: " + String (moduleNames[m]) + " only"), module (m)
    {
        draw = [this] (Graphics& g, Rectangle<float> r, bool o) { drawDie (g, r.withSizeKeepingCentre (15, 15), o ? col::violet : col::dark, Colours::white, face); };
        onClick = [this] { face = 1 + Random::getSystemRandom().nextInt (6); if (host.proc().locks[(size_t) module]) { host.readout (String (moduleNames[module]) + " is locked", "Unlock it to roll"); return; } host.proc().dice (module); host.changed(); repaint(); };
    }
};

// Module strip: a dark tab with power and name, then a pale tab with the module's lock and die.
struct Header : Component
{
    String title; int onParam; float darkW; LockButton lock; DieButton die; Click power; Host& host; Colour accent;
    Header (Host& h, int module, const String& t, int on = -1, float dw = 0, Colour c = col::violet) : title (t), onParam (on), darkW (dw), lock (h, module), die (h, module), power (h, t + " on or off"), host (h), accent (c)
    {
        addAndMakeVisible (lock); addAndMakeVisible (die); if (on >= 0) addAndMakeVisible (power); setInterceptsMouseClicks (false, true);
        power.draw = [this] (Graphics& g, Rectangle<float> r, bool o) { const bool k = isOn(); const auto q = r.withSizeKeepingCentre (19, 19); keycap (g, q, k ? Key::Active : Key::Dark, o, false, accent, 4); powerIcon (g, q.getCentre(), 4.2f, k ? col::lit : col::dim); };
        power.onClick = [this] { auto& q = host.proc(); q.checkpoint(); q.param (onParam).beginChangeGesture(); q.setValue (onParam, isOn() ? 0.0f : 1.0f); q.param (onParam).endChangeGesture(); host.changed(); if (auto* p = getParentComponent()) p->repaint(); };
    }
    bool isOn() const { return onParam < 0 || host.proc().value (onParam) > 0.5f; }
    float dark() const { return darkW > 0 ? darkW : jmin ((float) getWidth() - 52, textWidth (text (13.5f), title) + (onParam >= 0 ? 46.0f : 26.0f)); }
    void resized() override { auto r = getLocalBounds(); r.removeFromRight (4); die.setBounds (r.removeFromRight (22)); lock.setBounds (r.removeFromRight (22)); power.setBounds (3, 0, 24, getHeight()); }
    void paint (Graphics& g) override { strip (g, getLocalBounds().toFloat(), dark(), isOn()); g.setColour (col::lit); g.setFont (text (13.5f)); g.drawText (title, onParam >= 0 ? 32 : 12, 0, (int) dark(), getHeight(), Justification::centredLeft, false); }
};
} // namespace prism::ui
