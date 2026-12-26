#pragma once
#include "Style.h"

namespace prism::ui
{
struct ModTarget { virtual ~ModTarget() = default; virtual int modParam() const = 0; };

inline String fullName (int i) { return hostName (i); }
inline bool isSynced (Processor& p, int i)
{
    for (int k = 0; k < 3; ++k) if (i == pLfo0 + k * 4) return p.value (i + 2) > 0.5f; return i == pSdTime && p.value (pSdSync) > 0.5f;
}

// Base for a control bound to one parameter.
struct ParamControl : Component, Ticker, ModTarget
{
    Host& host; int index; Colour colour; float shownNorm = -1, shownMod = -1, shownDepth = -9; bool over = false, dragging = false, synced = false; int shownDrag = -1;
    ParamControl (Host& h, int i, Colour c) : host (h), index (i), colour (c) { host.addTicker (this); setRepaintsOnMouseActivity (false); setTitle (fullName (i)); }
    ~ParamControl() override { host.removeTicker (this); }
    Processor& p() const { return host.proc(); }
    int modParam() const override { return params()[(size_t) index].mod ? index : -1; }
    float depth() const { float d = 0; for (auto& r : p().meta.routes) if (r.src != 0 && r.dst == index) d += std::abs (r.amt); return d; }
    void tick() override
    {
        if (! isShowing()) return; const float n = p().norm (index), m = p().engine.shown[index].load (std::memory_order_relaxed), d = depth(); const bool s = isSynced (p(), index); const int ds = host.dragSource();
        if (std::abs (n - shownNorm) > 0.0005f || std::abs (m - shownMod) > 0.004f || d != shownDepth || s != synced || ds != shownDrag) { shownNorm = n; shownMod = m; shownDepth = d; synced = s; shownDrag = ds; repaint(); if (over && dragging) report(); }
    }
    void report() { host.readout (fullName (index), valueText (index, p().norm (index), isSynced (p(), index))); }
    void mouseEnter (const MouseEvent&) override { over = true; report(); repaint(); }
    void mouseExit (const MouseEvent&) override { over = false; host.readout ({}, {}); repaint(); }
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
        for (auto& r : pr.meta.routes) if (r.src == 0) { pr.checkpoint(); r = { src, dst, 0.25f }; pr.syncShared(); h.changed(); h.readout (String (srcNames[src]) + " to " + fullName (dst), "25%"); return; }
        h.readout ("All 16 routes are in use", "Remove one first");
    }
    void typeValue()
    {
        auto* ed = new TextEditor(); auto* top = editorOf (this); auto r = top->getLocalArea (this, getLocalBounds()).withSizeKeepingCentre (92, 26); top->addAndMakeVisible (ed); ed->setBounds (r); ed->setFont (text (13)); ed->setText (valueText (index, p().norm (index), isSynced (p(), index)), false); ed->selectAll(); ed->grabKeyboardFocus();
        Component::SafePointer<ParamControl> self (this); Component::SafePointer<TextEditor> e (ed); auto done = std::make_shared<bool> (false);
        auto finish = [self, e, done] (bool ok) { if (*done || e == nullptr) return; *done = true; if (ok && self != nullptr) { self->begin(); self->put (self->p().param (self->index).getValueForText (e->getText())); self->end(); } MessageManager::callAsync ([e] { delete e.getComponent(); }); };
        ed->onReturnKey = [finish] { finish (true); }; ed->onEscapeKey = [finish] { finish (false); }; ed->onFocusLost = [finish] { finish (true); };
    }
    bool isTarget() const { return host.dragSource() != 0 && modParam() >= 0; }
};

struct Knob : ParamControl
{
    String label; float start = 0; bool big;
    Knob (Host& h, int i, const String& l, Colour c, bool large = false) : ParamControl (h, i, c), label (l), big (large) {}
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); const float lh = big ? 24.0f : 18.0f, s = jmin (r.getWidth(), r.getHeight() - lh) - 6.0f; const Point<float> c (r.getCentreX(), (r.getHeight() - lh) * 0.5f + 1); const float R = s * 0.5f, th = big ? 7.0f : 4.0f;
        const float a0 = -2.4f, a1 = 2.4f, n = p().norm (index), m = p().engine.shown[index].load(); const auto& d = params()[(size_t) index]; const bool bi = d.lo < 0 && d.hi > 0 && index != pLevel;
        if (isTarget()) { g.setColour (col::mod.withAlpha (isMouseOver() ? 0.28f : 0.13f)); g.fillEllipse (Rectangle<float> (s + 6, s + 6).withCentre (c)); }
        Path tr; tr.addCentredArc (c.x, c.y, R - th * 0.5f, R - th * 0.5f, 0, a0, a1, true); g.setColour (col::ink.withAlpha (0.10f)); g.strokePath (tr, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded));
        const float from = bi ? d.norm (0) : 0.0f; Path v; v.addCentredArc (c.x, c.y, R - th * 0.5f, R - th * 0.5f, 0, a0 + (a1 - a0) * jmin (from, n), a0 + (a1 - a0) * jmax (from, n) + 0.001f, true); g.setColour (colour); g.strokePath (v, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded));
        // glass cap
        const float cr = R - th - (big ? 5.0f : 3.0f); const Rectangle<float> cap = Rectangle<float> (cr * 2, cr * 2).withCentre (c);
        g.setGradientFill (ColourGradient (Colours::white, cap.getCentreX(), cap.getY(), Colours::white.interpolatedWith (colour, 0.22f), cap.getCentreX(), cap.getBottom(), false)); g.fillEllipse (cap);
        g.setGradientFill (iridescent (cap, 0.15f + 0.5f * n, 0.9f, 0.1f)); g.drawEllipse (cap.reduced (0.6f), big ? 2.0f : 1.2f);
        if (big) { Path hl; hl.addCentredArc (c.x, c.y, cr * 0.76f, cr * 0.76f, 0, -0.95f, 0.25f, true); g.setColour (Colours::white); g.strokePath (hl, PathStrokeType (cr * 0.13f, PathStrokeType::curved, PathStrokeType::rounded)); }
        const float ang = a0 + (a1 - a0) * n; const Point<float> o (c.x + std::sin (ang) * cr * 0.82f, c.y - std::cos (ang) * cr * 0.82f), q (c.x + std::sin (ang) * cr * 0.45f, c.y - std::cos (ang) * cr * 0.45f); g.setColour (col::ink); g.drawLine ({ q, o }, big ? 3.0f : 2.0f);
        const float dp = depth(); if (dp > 0 || (big ? false : std::abs (m - n) > 0.01f))
        {
            const float ro = R + 2.0f; const float ma = a0 + (a1 - a0) * m; if (dp > 0) { Path e; e.addCentredArc (c.x, c.y, ro, ro, 0, a0 + (a1 - a0) * jlimit (0.0f, 1.0f, n - dp), a0 + (a1 - a0) * jlimit (0.0f, 1.0f, n + dp), true); g.setColour (col::mod.withAlpha (0.45f)); g.strokePath (e, PathStrokeType (1.6f)); }
            g.setColour (dp > 0 ? col::mod : colour.darker (0.2f)); g.fillEllipse (Rectangle<float> (5, 5).withCentre ({ c.x + std::sin (ma) * ro, c.y - std::cos (ma) * ro }));
        }
        g.setColour (over ? col::ink : (big ? col::ink : col::soft)); g.setFont (big ? bold (16) : text (11.5f)); g.drawText (over || dragging ? valueText (index, n, isSynced (p(), index)) : label, getLocalBounds().removeFromBottom ((int) lh), Justification::centred, false);
    }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } start = p().norm (index); begin(); }
    void mouseDrag (const MouseEvent& e) override { if (! dragging) return; const float k = (e.mods.isShiftDown() ? 0.0008f : 0.005f); start += 0; put (jlimit (0.0f, 1.0f, start - (float) (e.getDistanceFromDragStartY() - e.getDistanceFromDragStartX() / 2) * k)); }
    void mouseUp (const MouseEvent&) override { end(); }
};

// Thin horizontal slider, used in the layer grid and for Deviance and Grain Morph.
struct Bar : ParamControl
{
    float start = 0; bool plain;
    Bar (Host& h, int i, Colour c, bool showText = false) : ParamControl (h, i, c), plain (! showText) {}
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f); const float n = p().norm (index), rad = jmin (4.0f, r.getHeight() * 0.5f); const auto& d = params()[(size_t) index]; const bool bi = d.lo < 0;
        g.setColour (isTarget() ? col::mod.withAlpha (isMouseOver() ? 0.35f : 0.18f) : col::ink.withAlpha (over ? 0.14f : 0.08f)); g.fillRoundedRectangle (r, rad);
        Rectangle<float> f = r; if (bi) { const float c = r.getX() + r.getWidth() * 0.5f, x = r.getX() + r.getWidth() * n; f = Rectangle<float>::leftTopRightBottom (jmin (c, x), r.getY(), jmax (c, x), r.getBottom()); if (f.getWidth() < 2) f = Rectangle<float> (2, r.getHeight()).withCentre ({ c, r.getCentreY() }); } else f.setWidth (r.getWidth() * n);
        g.setColour (colour); if (bi) g.fillRect (f); else if (n > 0.003f) g.fillRoundedRectangle (f.withWidth (jmax (f.getWidth(), rad * 2)), rad);
        if (depth() > 0) { const float m = p().engine.shown[index].load(); g.setColour (col::mod); g.fillRect (Rectangle<float> (2, r.getHeight()).withCentre ({ r.getX() + r.getWidth() * m, r.getCentreY() })); }
        if (! plain) { g.setColour (col::ink); g.setFont (text (11)); g.drawText (valueText (index, n), getLocalBounds().reduced (6, 0), Justification::centredLeft, false); }
    }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } start = p().norm (index); begin(); if (! e.mods.isShiftDown() && params()[(size_t) index].lo >= 0) { put ((float) e.x / (float) getWidth()); start = p().norm (index); } }
    void mouseDrag (const MouseEvent& e) override { if (dragging) put (start + (float) e.getDistanceFromDragStartX() / (float) getWidth() * (e.mods.isShiftDown() ? 0.2f : 1.0f)); }
    void mouseUp (const MouseEvent&) override { end(); }
};

// Stepped choice with arrows; a click on the name opens the full list.
struct Stepper : ParamControl
{
    String label; Stepper (Host& h, int i, const String& l, Colour c) : ParamControl (h, i, c), label (l) {}
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f); if (label.isNotEmpty()) { g.setColour (col::soft); g.setFont (text (11.5f)); g.drawText (label, r.removeFromTop (16), Justification::centredLeft, false); }
        g.setColour (Colours::white.withAlpha (over ? 0.95f : 0.7f)); g.fillRoundedRectangle (r, 6); g.setColour (colour.withAlpha (0.75f)); g.drawRoundedRectangle (r, 6, 1.2f);
        auto tri = [&] (float x, float dir) { Path t; t.addTriangle (x - dir * 3, r.getCentreY() - 4, x - dir * 3, r.getCentreY() + 4, x + dir * 3, r.getCentreY()); g.setColour (col::ink); g.fillPath (t); }; tri (r.getX() + 11, -1); tri (r.getRight() - 11, 1);
        g.setFont (text (12.5f)); g.setColour (col::ink); g.drawFittedText (valueText (index, p().norm (index)), r.reduced (19, 0).toNearestInt(), Justification::centred, 1, 0.8f);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const auto& d = params()[(size_t) index]; const int n = (int) (d.hi - d.lo) + 1, cur = (int) (p().value (index) - d.lo);
        if (e.x < 22 || e.x > getWidth() - 22) { begin(); p().setValue (index, d.lo + (float) ((cur + (e.x < 22 ? n - 1 : 1)) % n)); end(); report(); host.changed(); return; }
        if (index >= pMat0 && index <= pMat3) { host.pickMatter (index - pMat0); return; }
        PopupMenu m; for (int i = 0; i < n; ++i) m.addItem (i + 1, valueText (index, d.norm (d.lo + (float) i)), true, i == cur); Component::SafePointer<Stepper> self (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (editorOf (this)).withItemThatMustBeVisible (cur + 1), [self] (int c) { if (self != nullptr && c > 0) { self->begin(); self->p().setValue (self->index, params()[(size_t) self->index].lo + (float) (c - 1)); self->end(); self->host.changed(); } });
    }
    void mouseDoubleClick (const MouseEvent&) override {}
};

struct Toggle : ParamControl
{
    String label; Toggle (Host& h, int i, const String& l, Colour c) : ParamControl (h, i, c), label (l) {}
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); const bool on = p().value (index) > 0.5f; auto s = r.removeFromLeft (30).withSizeKeepingCentre (28, 16);
        g.setColour (on ? colour : col::ink.withAlpha (0.16f)); g.fillRoundedRectangle (s, 8); g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (12, 12).withCentre ({ on ? s.getRight() - 8 : s.getX() + 8, s.getCentreY() }));
        g.setColour (over ? col::ink : col::soft); g.setFont (text (12)); g.drawText (label.isEmpty() ? String (on ? "On" : "Off") : label, r.withTrimmedLeft (6), Justification::centredLeft, false);
    }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } begin(); put (p().value (index) > 0.5f ? 0.0f : 1.0f); end(); host.changed(); repaint(); }
    void mouseDoubleClick (const MouseEvent&) override {}
};

struct Click : Component
{
    std::function<void()> onClick; std::function<void (Graphics&, Rectangle<float>, bool)> draw; String tip, tipValue; Host& host;
    Click (Host& h, const String& t = {}) : tip (t), host (h) { setTitle (t); }
    void paint (Graphics& g) override { if (draw) draw (g, getLocalBounds().toFloat(), isMouseOver()); }
    void mouseEnter (const MouseEvent&) override { if (tip.isNotEmpty()) host.readout (tip, tipValue); repaint(); }
    void mouseExit (const MouseEvent&) override { host.readout ({}, {}); repaint(); }
    void mouseUp (const MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); }
};

inline void drawLock (Graphics& g, Rectangle<float> r, bool locked, Colour c)
{
    const auto b = Rectangle<float> (11, 8).withCentre ({ r.getCentreX(), r.getCentreY() + 3 }); Path s; s.addCentredArc (b.getCentreX() + (locked ? 0 : 4.5f), b.getY(), 3.4f, 4.6f, 0, -1.571f, 1.571f, true); g.setColour (locked ? c : col::faint.darker (0.15f)); g.strokePath (s, PathStrokeType (1.7f)); g.fillRoundedRectangle (b, 1.8f);
}
inline void drawDie (Graphics& g, Rectangle<float> r, Colour face, Colour pip, int value)
{
    g.setColour (face); g.fillRoundedRectangle (r, r.getWidth() * 0.2f); const float u = r.getWidth() * 0.26f, s = r.getWidth() * 0.17f; auto dot = [&] (int x, int y) { g.fillEllipse (Rectangle<float> (s, s).withCentre ({ r.getCentreX() + (float) x * u, r.getCentreY() + (float) y * u })); }; g.setColour (pip);
    if (value & 1) dot (0, 0); if (value > 1) { dot (-1, -1); dot (1, 1); } if (value > 3) { dot (1, -1); dot (-1, 1); } if (value == 6) { dot (-1, 0); dot (1, 0); }
}

struct LockButton : Click, Ticker
{
    int module; Colour colour; bool was = false;
    LockButton (Host& h, int m, Colour c) : Click (h, String (moduleNames[m]) + " lock"), module (m), colour (c)
    {
        tipValue = "Dice skips a locked module"; draw = [this] (Graphics& g, Rectangle<float> r, bool o) { if (o) { g.setColour (Colours::white.withAlpha (0.7f)); g.fillRoundedRectangle (r, 5); } drawLock (g, r, host.proc().locks[(size_t) module], colour.darker (0.1f)); };
        onClick = [this] { auto& l = host.proc().locks[(size_t) module]; l = ! l; repaint(); }; host.addTicker (this);
    }
    ~LockButton() override { host.removeTicker (this); }
    void tick() override { const bool l = host.proc().locks[(size_t) module]; if (l != was) { was = l; repaint(); } }
};
struct DieButton : Click
{
    int module, face = 5; DieButton (Host& h, int m, Colour c) : Click (h, "Dice: " + String (moduleNames[m]) + " only"), module (m)
    {
        draw = [this, c] (Graphics& g, Rectangle<float> r, bool o) { drawDie (g, r.withSizeKeepingCentre (16, 16), o ? c : c.withAlpha (0.75f), Colours::white, face); };
        onClick = [this] { face = 1 + Random::getSystemRandom().nextInt (6); if (host.proc().locks[(size_t) module]) { host.readout (String (moduleNames[module]) + " is locked", "Unlock it to roll"); return; } host.proc().dice (module); host.changed(); repaint(); };
    }
};

// Module title with its own lock and die.
struct Header : Component
{
    String title; Colour colour; LockButton lock; DieButton die;
    Header (Host& h, int module, const String& t, Colour c) : title (t), colour (c), lock (h, module, c), die (h, module, c) { addAndMakeVisible (lock); addAndMakeVisible (die); setInterceptsMouseClicks (false, true); }
    void resized() override { auto r = getLocalBounds(); die.setBounds (r.removeFromRight (22)); lock.setBounds (r.removeFromRight (22)); }
    void paint (Graphics& g) override { g.setColour (colour); g.fillRoundedRectangle (0, (float) getHeight() * 0.5f - 6, 4, 12, 2); g.setColour (col::ink); g.setFont (bold (13.5f)); g.drawText (title, 10, 0, getWidth() - 56, getHeight(), Justification::centredLeft, true); }
};
} // namespace prism::ui
