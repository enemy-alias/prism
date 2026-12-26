#pragma once
#include "DesignView.h"

namespace prism::ui
{
// Panels that open over the instrument. A click outside closes them.
struct Overlay : Component
{
    Host& host; int pw, ph; Overlay (Host& h, int w, int hh) : host (h), pw (w), ph (hh) { setWantsKeyboardFocus (false); }
    Rectangle<float> panel() const { return getLocalBounds().toFloat().withSizeKeepingCentre ((float) pw, (float) ph); }
    virtual void open() { setVisible (true); toFront (false); repaint(); } virtual void close() { setVisible (false); }
    PaintCache cache; void frame (Graphics& g0, const String& title) { cache.draw (g0, *this, [this] (Graphics& g) { back (g); }); auto& g = g0; const auto p = panel(); g.setColour (col::lit); g.setFont (text (18)); g.drawText (title, p.reduced (28, 20).withHeight (28), Justification::centredLeft, false); }
    void back (Graphics& g) { g.fillAll (Colour (0xff8fa3c0).withAlpha (0.45f)); const auto p = panel(); DropShadow (Colour (0xff202a44).withAlpha (0.45f), 40, { 0, 18 }).drawForPath (g, rounded (p, 16)); darkPlate (g, p, 16); { const auto q = p.reduced (9); g.setColour (col::rim); g.fillRoundedRectangle (q, 10); g.setGradientFill (ColourGradient (col::glassTop, q.getRight(), q.getY(), col::glass, q.getX() + 200, q.getBottom(), false)); g.fillRoundedRectangle (q.reduced (1.6f), 9); } }
    void mouseDown (const MouseEvent& e) override { if (! panel().contains (e.position)) close(); }
};

// All 48 materials, each drawn as its own partials.
struct MatterPicker : Overlay
{
    int corner = 0, over = -1; MatterPicker (Host& h) : Overlay (h, 1180, 520) {}
    Rectangle<float> cell (int i) const { const auto p = panel().reduced (24, 18).withTrimmedTop (70); const float w = p.getWidth() / 8, h = p.getHeight() / 6; return Rectangle<float> (p.getX() + (float) (i / 6) * w, p.getY() + (float) (i % 6) * h, w, h).reduced (3); }
    void paint (Graphics& g) override
    {
        static const char* const n[4] = { "top left", "top right", "bottom left", "bottom right" }; frame (g, "Material for the " + String (n[corner]) + " corner"); const int cur = (int) host.proc().value (pMat0 + corner);
        for (int c = 0; c < 8; ++c) { g.setColour (col::dim); g.setFont (text (13)); g.drawText (matterGroups[c], cell (c * 6).translated (4, -25).withHeight (20), Justification::centredLeft, false); }
        for (int i = 0; i < kMatters; ++i)
        {
            const auto r = cell (i); const bool on = i == cur; keycap (g, r, on ? Key::Violet : Key::Dark, i == over); g.setColour (on ? Colours::white : col::lit); g.setFont (text (13)); g.drawFittedText (matterDefs[i].name, r.reduced (9, 5).toNearestInt(), Justification::topLeft, 1, 0.8f); const int c[4] = { i, i, i, i }; MatterBlend m; blendMatter (c, 0, 0, 0.5f, 0, 1, m); const auto a = r.reduced (9, 7).withTrimmedTop (18);
            for (int k = 0; k < kModes; ++k) { const float x = std::log2 (m.ratio[k]) / 5.4f, h = jlimit (0.04f, 1.0f, (20 * std::log10 (m.gain[k] + 1.0e-5f) + 42) / 42); if (x > 1 || x < 0) continue; g.setColour (on ? Colours::white.withAlpha (0.9f) : ramp (0.05f + x * 0.95f).withAlpha (i == over ? 1.0f : 0.8f)); g.fillRect (a.getX() + x * a.getWidth(), a.getBottom() - h * a.getHeight(), 1.7f, h * a.getHeight()); }
        }
    }
    int at (Point<float> q) const { for (int i = 0; i < kMatters; ++i) if (cell (i).contains (q)) return i; return -1; }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.position); if (o != over) { over = o; repaint(); } }
    void mouseDown (const MouseEvent& e) override { const int i = at (e.position); if (i < 0) { Overlay::mouseDown (e); return; } host.proc().checkpoint(); host.proc().setValue (pMat0 + corner, (float) i); host.proc().uiNote (60, true); Timer::callAfterDelay (260, [s = Component::SafePointer<MatterPicker> (this)] { if (s != nullptr) s->host.proc().uiNote (60, false); }); host.changed(); repaint(); }
};

struct Browser : Overlay
{
    std::vector<Processor::PresetInfo> all; std::vector<int> shown; StringArray cats; int cat = 0, over = -1, scroll = 0, sounding = -1; TextEditor search; static constexpr int cols = 4, rh = 31;
    Browser (Host& h) : Overlay (h, 1080, 620) { addAndMakeVisible (search); search.setFont (text (14)); search.setTextToShowWhenEmpty ("Search", col::dim); search.setIndents (10, 6); search.onTextChange = [this] { filter(); }; search.onEscapeKey = [this] { close(); }; }
    void open() override { all = host.proc().presetList(); cats = { "All", "Favourites" }; for (auto& p : all) cats.addIfNotAlreadyThere (p.category); cat = jmin (cat, cats.size() - 1); search.setText ({}, false); filter(); Overlay::open(); }
    void close() override { note (-1); Overlay::close(); }
    void filter() { shown.clear(); const String s = search.getText().trim(); for (int i = 0; i < (int) all.size(); ++i) { const auto& p = all[(size_t) i]; if (s.isNotEmpty() ? (p.name.containsIgnoreCase (s) || p.category.containsIgnoreCase (s)) : cat == 0 || (cat == 1 ? host.proc().isFavourite (p.name) : p.category == cats[cat])) shown.push_back (i); } scroll = 0; repaint(); }
    void resized() override { search.setBounds (panel().toNearestInt().reduced (28, 20).removeFromRight (260).withHeight (30)); }
    Rectangle<float> list() const { return panel().reduced (24, 20).withTrimmedTop (48).withTrimmedLeft (172); }
    Rectangle<float> catBox (int i) const { const auto p = panel(); return { p.getX() + 24, p.getY() + 68 + (float) i * 33, 156, 30 }; }
    Rectangle<float> cell (int i) const { const auto a = list(); const float w = a.getWidth() / cols; return Rectangle<float> (a.getX() + (float) (i % cols) * w, a.getY() + (float) ((i / cols) * rh - scroll), w, rh).reduced (2.5f, 1.5f); }
    Rectangle<float> star (int i) const { return cell (i).removeFromRight (28); }
    void paint (Graphics& g) override
    {
        frame (g, "Presets"); const String now = String::fromUTF8 (host.proc().meta.name.c_str()); for (int i = 0; i < cats.size(); ++i) { const bool on = search.isEmpty() && cat == i; const auto r = catBox (i); if (on) keycap (g, r, Key::Violet); else if (over == 1000 + i) { g.setColour (Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (r, 5); } int n = 0; for (auto& p : all) n += i == 0 || (i == 1 ? host.proc().isFavourite (p.name) : p.category == cats[i]); g.setColour (on ? Colours::white : col::lit); g.setFont (text (14)); g.drawText (cats[i], r.reduced (12, 0), Justification::centredLeft, false); g.setColour (on ? Colours::white.withAlpha (0.8f) : col::dim); g.setFont (text (12.5f)); g.drawText (String (n), r.reduced (12, 0), Justification::centredRight, false); }
        g.reduceClipRegion (list().toNearestInt()); if (shown.empty()) { g.setColour (col::dim); g.setFont (text (14)); g.drawText (search.isEmpty() ? (cat == 1 ? "Click a star to keep a preset here" : "Nothing saved yet") : String ("No preset matches"), list().withHeight (60), Justification::centred, false); }
        for (int i = 0; i < (int) shown.size(); ++i) { const auto r = cell (i); if (r.getBottom() < list().getY() || r.getY() > list().getBottom()) continue; const auto& p = all[(size_t) shown[(size_t) i]]; const bool on = p.name == now; keycap (g, r, on ? Key::Active : Key::Dark, over == i); g.setColour (on ? Colours::white : col::lit); g.setFont (text (13.5f)); g.drawFittedText (p.name, r.withTrimmedLeft (12).withTrimmedRight (30).toNearestInt(), Justification::centredLeft, 1, 0.8f); const bool f = host.proc().isFavourite (p.name); Path s; s.addStar (star (i).getCentre(), 5, 2.6f, 5.8f); g.setColour (f ? col::amber : col::dim.withAlpha (over == i ? 0.9f : 0.35f)); if (f) g.fillPath (s); else g.strokePath (s, PathStrokeType (1)); }
    }
    int at (Point<float> q) const { for (int i = 0; i < cats.size(); ++i) if (catBox (i).contains (q)) return 1000 + i; if (list().contains (q)) for (int i = 0; i < (int) shown.size(); ++i) if (cell (i).contains (q)) return i; return -1; }
    void note (int k) { auto& p = host.proc(); if (sounding >= 0) p.uiNote (sounding, false); sounding = k; if (k >= 0) p.uiNote (k, true); }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.position); if (o != over) { over = o; repaint(); } }
    void mouseDown (const MouseEvent& e) override
    {
        const int i = at (e.position); if (i < 0) { Overlay::mouseDown (e); return; } if (i >= 1000) { cat = i - 1000; search.setText ({}, false); filter(); return; } const auto p = all[(size_t) shown[(size_t) i]]; if (star (i).contains (e.position)) { host.proc().toggleFavourite (p.name); repaint(); return; }
        if (e.mods.isPopupMenu() && p.user) { PopupMenu m; m.addItem (1, "Delete " + p.name); Component::SafePointer<Browser> self (this); const int idx = shown[(size_t) i]; m.showMenuAsync (PopupMenu::Options().withMousePosition().withParentComponent (editorOf (this)), [self, idx] (int c) { if (self == nullptr || c != 1) return; self->host.proc().deleteUserPreset (idx); self->all = self->host.proc().presetList(); self->filter(); self->host.changed(); }); return; }
        note (-1); host.proc().loadPreset (shown[(size_t) i]); host.changed(); note (chordMode (host.proc()) ? 48 : 60); repaint();
    }
    void mouseUp (const MouseEvent&) override { note (-1); } void mouseDoubleClick (const MouseEvent& e) override { const int i = at (e.position); if (i >= 0 && i < 1000 && ! star (i).contains (e.position)) close(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { const int rows = ((int) shown.size() + cols - 1) / cols; scroll = jlimit (0, jmax (0, rows * rh - (int) list().getHeight()), scroll - roundToInt (w.deltaY * 160)); repaint(); }
};

struct Settings : Overlay
{
    Stepper mode, tuning, bend; Knob fine, vel, width; Toggle mpe; MenuBox glide, size; Click calm, audition; std::function<void (float)> resize; std::function<float()> scale;
    Settings (Host& h) : Overlay (h, 720, 430), mode (h, pVoiceMode, "Note mode"), tuning (h, pTuning, "Tuning"), bend (h, pBend, "Bend range"), fine (h, pTuneRef, "Fine tune", col::violet, KnobStyle::Open), vel (h, pVelCurve, "Velocity curve", col::violet, KnobStyle::Open), width (h, pStereo, "Stereo width", col::violet, KnobStyle::Open), mpe (h, pMpe, "MPE"), glide (h, "Snapshot glide"), size (h, "Window size"), calm (h, "Reduced motion"), audition (h, "Play a note after Dice")
    {
        for (Component* c : std::initializer_list<Component*> { &mode, &tuning, &bend, &fine, &vel, &width, &mpe, &glide, &size, &calm, &audition }) addAndMakeVisible (c); mode.dark = tuning.dark = bend.dark = mpe.dark = glide.dark = size.dark = true;
        static const float gl[] = { 0, 0.25f, 0.5f, 1, 2, 4, 8 }; auto gi = [&h] { int b = 0; for (int i = 0; i < 7; ++i) if (std::abs (gl[i] - h.proc().morphSeconds) < 0.01f) b = i; return b; }; auto gn = [] (int i) { return i == 0 ? String ("Off") : String (gl[i], i < 3 ? 2 : 0) + " s"; }; glide.show = [gi, gn] { return gn (gi()); }; glide.nudge = [&h, gi] (int d) { h.proc().morphSeconds = gl[(gi() + d + 7) % 7]; }; glide.open = [this, &h, gn, gi] { PopupMenu m; for (int i = 0; i < 7; ++i) m.addItem (i + 1, gn (i), true, i == gi()); m.showMenuAsync (PopupMenu::Options().withTargetComponent (glide).withParentComponent (editorOf (this)), [&h, s = Component::SafePointer<Settings> (this)] (int c) { if (s != nullptr && c > 0) { h.proc().morphSeconds = gl[c - 1]; s->repaint(); } }); };
        static const int sz[] = { 60, 70, 80, 90, 100, 110, 125, 150, 175, 200 }; auto si = [this] { int b = 0; float bd = 99; for (int i = 0; i < 10; ++i) { const float d = std::abs ((float) sz[i] / 100 - scale()); if (d < bd) { bd = d; b = i; } } return b; }; size.show = [this] { return String (roundToInt (scale() * 100)) + "%"; }; size.nudge = [this, si] (int d) { resize ((float) sz[jlimit (0, 9, si() + d)] / 100); }; size.open = [this, si] { PopupMenu m; for (int i = 0; i < 10; ++i) m.addItem (i + 1, String (sz[i]) + "%", true, i == si()); m.showMenuAsync (PopupMenu::Options().withTargetComponent (size).withParentComponent (editorOf (this)), [s = Component::SafePointer<Settings> (this)] (int c) { if (s != nullptr && c > 0) s->resize ((float) sz[c - 1] / 100); }); };
        auto sw = [&h] (const char* k, bool def, const char* label) { return [&h, k, def, label] (Graphics& g, Rectangle<float> r, bool o) { const bool on = h.proc().settings().getBoolValue (k, def); auto s = r.removeFromLeft (36).withSizeKeepingCentre (33, 16); g.setColour (on ? col::violet : Colour (0xff343c5c)); g.fillRoundedRectangle (s, 8); g.setGradientFill (ColourGradient (Colours::white, 0, s.getY(), Colour (0xffdde6f3), 0, s.getBottom(), false)); g.fillRoundedRectangle (Rectangle<float> (18, 14).withCentre ({ on ? s.getRight() - 10 : s.getX() + 10, s.getCentreY() }), 7); g.setColour (o ? col::lit : col::dim); g.setFont (text (12.5f)); g.drawText (label, r.withTrimmedLeft (6), Justification::centredLeft, false); }; }; auto flip = [&h] (const char* k, bool def) { auto& s = h.proc().settings(); s.setValue (k, ! s.getBoolValue (k, def)); s.saveIfNeeded(); }; calm.draw = sw ("calm", false, "Reduced motion"); calm.onClick = [flip] { flip ("calm", false); }; audition.draw = sw ("audition", true, "Play a note after Dice"); audition.onClick = [flip] { flip ("audition", true); };
    }
    void resized() override { auto r = panel().toNearestInt().reduced (32, 24); r.removeFromTop (60); auto l = r.removeFromLeft (300); r.removeFromLeft (34); for (Component* c : std::initializer_list<Component*> { &mode, &tuning, &bend, &glide, &size }) { c->setBounds (l.removeFromTop (45)); l.removeFromTop (10); } auto k = r.removeFromTop (112); for (Component* c : std::initializer_list<Component*> { &fine, &vel, &width }) c->setBounds (k.removeFromLeft (104).reduced (10, 0)); r.removeFromTop (28); for (Component* c : std::initializer_list<Component*> { &mpe, &calm, &audition }) { c->setBounds (r.removeFromTop (28)); r.removeFromTop (6); } }
    void paint (Graphics& g) override { frame (g, "Settings"); const auto k = fine.getBounds().getUnion (width.getBounds()).toFloat(); g.setColour (Colour (0xffe3ebf7)); g.fillRoundedRectangle (k.expanded (12, 10), 9); g.setColour (col::dim); g.setFont (text (12.5f)); auto p = panel().reduced (32, 26); g.drawText ("PRISM " + String (JucePlugin_VersionString), p.removeFromBottom (18), Justification::centredRight, false); }
};

struct DragLayer : Component { Point<float> a, b; int src = 0; DragLayer() { setInterceptsMouseClicks (false, false); } void paint (Graphics& g) override { if (src == 0) return; Path p; p.startNewSubPath (a); const float dip = 40 + std::abs (a.x - b.x) * 0.12f; p.cubicTo (a.x, a.y + dip, b.x, b.y + dip, b.x, b.y); g.setColour (Colour (0xff10131f).withAlpha (0.35f)); g.strokePath (p, PathStrokeType (6, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (2, 6)); g.setColour (Colour (0xff232842)); g.strokePath (p, PathStrokeType (6, PathStrokeType::curved, PathStrokeType::rounded)); g.setColour (col::mod); g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded)); g.fillEllipse (Rectangle<float> (11, 11).withCentre (b)); g.setFont (text (13)); const String n (srcNames[src]); const auto r = Rectangle<float> (b.x + 14, b.y - 28, textWidth (g.getCurrentFont(), n) + 18, 22); g.setColour (col::darker); g.fillRoundedRectangle (r, 5); g.setColour (col::lit); g.drawText (n, r, Justification::centred, false); } };
struct Bubble : Component { String s; Bubble() { setInterceptsMouseClicks (false, false); } void paint (Graphics& g) override { const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (col::rim.withAlpha (0.95f)); g.fillRoundedRectangle (r, 5); g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1); g.setColour (Colours::white); g.setFont (text (13)); g.drawText (s, r, Justification::centred, false); } };
} // namespace prism::ui
