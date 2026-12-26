#pragma once
#include "Harmony.h"

namespace prism::ui
{
struct Page : Component { Page() { setInterceptsMouseClicks (false, true); } virtual void refresh() {} };

// ---- Layers -----------------------------------------------------------------------------------------------------
struct LayersPage : Page
{
    Host& host; int sel = 0; OwnedArray<Header> heads; OwnedArray<Stepper> sounds; OwnedArray<Bar> bars; OwnedArray<Knob> knobs; OwnedArray<Click> picks; std::unique_ptr<Stepper> oct; Click drop; LockButton mixLock; DieButton mixDie; static constexpr int left = 58;
    LayersPage (Host& h) : host (h), drop (h, "Layer sample"), mixLock (h, MdStack, col::chord), mixDie (h, MdStack, col::chord)
    {
        addAndMakeVisible (mixLock); addAndMakeVisible (mixDie);
        for (int c = 0; c < kColumns; ++c)
        {
            auto* pk = picks.add (new Click (h, String (layerNames[c]) + ": edit below")); pk->onClick = [this, c] { if (c < kLayers) { sel = c; rebuild(); } else host.showDesign (2); }; pk->draw = [this, c] (Graphics& g, Rectangle<float> r, bool o) { if (c == sel || o) { g.setColour (col::layer[c].withAlpha (c == sel ? 0.22f : 0.10f)); g.fillRoundedRectangle (r, 8); } }; addAndMakeVisible (pk);
            addAndMakeVisible (heads.add (new Header (h, c < kLayers ? MdSynth + c : MdGrains, layerNames[c], col::layer[c]))); if (c < kLayers) addAndMakeVisible (sounds.add (new Stepper (h, layerP (c, LSound), {}, col::layer[c]))); for (int t = 0; t < kTones; ++t) for (int k = 0; k < 3; ++k) addAndMakeVisible (bars.add (new Bar (h, mixP (t, c, k), col::layer[c].withMultipliedAlpha (k == 0 ? 1.0f : 0.75f), false)));
        }
        drop.onClick = [this] { sampleMenu(); }; addAndMakeVisible (drop);
        drop.draw = [this] (Graphics& g, Rectangle<float> r, bool o)
        {
            const auto* s = host.proc().sample (2 + sel); g.setColour (Colours::white.withAlpha (o ? 0.95f : 0.65f)); g.fillRoundedRectangle (r.reduced (0.6f), 7); g.setColour (col::layer[sel]); g.drawRoundedRectangle (r.reduced (0.6f), 7, 1.2f);
            if (s != nullptr) { g.setColour (col::layer[sel].withAlpha (0.45f)); const auto w = r.reduced (8, 14); for (int i = 0; i < (int) w.getWidth(); i += 2) { const float a = s->peaks[(size_t) (i * 511 / (int) w.getWidth())] * w.getHeight() * 0.5f; g.fillRect (w.getX() + (float) i, w.getCentreY() - a, 1.3f, a * 2 + 1); } }
            g.setColour (col::ink); g.setFont (text (11.5f)); g.drawFittedText (s != nullptr ? String (s->name) : String (layerNames[sel]) + " sample: drop audio here or click", r.reduced (8, 4).toNearestInt(), s != nullptr ? Justification::topLeft : Justification::centred, 2, 0.8f); if (s != nullptr) { g.setColour (col::soft); g.drawText ("Root " + rootText (s->root), r.reduced (8, 4), Justification::bottomLeft, false); }
        };
        rebuild();
    }
    static String rootText (float hz) { const float m = hzToMidi (hz); const int n = roundToInt (m), c = roundToInt ((m - (float) n) * 100); return String (noteName (n % 12, false)) + String (n / 12 - 2) + (c == 0 ? "" : (c > 0 ? " +" : " ") + String (c) + " ct"); }
    void sampleMenu()
    {
        PopupMenu m; m.addItem (1, "Choose a file"); PopupMenu b; for (int i = 0; i < kFactorySamples; ++i) b.addItem (10 + i, factorySampleNames[i]); m.addSubMenu ("Built-in", b); if (host.proc().sample (2 + sel) != nullptr) m.addItem (2, "Remove sample"); Component::SafePointer<LayersPage> self (this); const int s = sel;
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (drop).withParentComponent (editorOf (this)), [self, s] (int c) { if (self == nullptr || c == 0) return; auto& p = self->host.proc(); if (c == 1) chooseFile (self->host, 2 + s); else if (c == 2) { p.useFactorySample (2 + s, -1); if ((int) p.value (layerP (s, LSound)) == 8) p.setValue (layerP (s, LSound), 0); } else p.useFactorySample (2 + s, c - 10); self->host.changed(); });
    }
    static void chooseFile (Host& h, int slot)
    {
        static std::unique_ptr<FileChooser> fc; fc = std::make_unique<FileChooser> ("Choose a sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.caf"); auto* top = dynamic_cast<Component*> (&h); Component::SafePointer<Component> safe (top);
        fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [&h, slot, safe] (const FileChooser& f) { if (safe == nullptr || ! f.getResult().existsAsFile()) return; String err; if (! h.proc().loadSample (slot, f.getResult(), err)) h.readout ("Sample not loaded", err); h.changed(); });
    }
    void rebuild()
    {
        knobs.clear(); static const char* const n[] = { "Level", "Attack", "Decay", "Sustain", "Release", "Colour", "Shape", "Width" }; oct = std::make_unique<Stepper> (host, layerP (sel, LOct), "Octave", col::layer[sel]); addAndMakeVisible (*oct); for (int k = LLevel; k < kLayerParams; ++k) addAndMakeVisible (knobs.add (new Knob (host, layerP (sel, k), n[k - LLevel], col::layer[sel]))); resized(); repaint();
    }
    void refresh() override { drop.repaint(); repaint(); }
    Rectangle<int> column (int c) const { const int w = (getWidth() - left) / kColumns; return { left + c * w, 0, w, 296 }; }
    void resized() override
    {
        for (int c = 0; c < kColumns; ++c) { auto r = column (c); picks[c]->setBounds (r.reduced (3, 0)); r = r.reduced (10, 0); heads[c]->setBounds (r.removeFromTop (30)); auto s = r.removeFromTop (28); if (c < kLayers) sounds[c]->setBounds (s.withTrimmedBottom (2)); r.removeFromTop (16); for (int t = 0; t < kTones; ++t) { auto q = r.removeFromTop (36); bars[(c * kTones + t) * 3]->setBounds (q.removeFromTop (15)); q.removeFromTop (3); auto l = q.removeFromTop (9); bars[(c * kTones + t) * 3 + 1]->setBounds (l.removeFromLeft (l.getWidth() / 2).withTrimmedRight (2)); bars[(c * kTones + t) * 3 + 2]->setBounds (l.withTrimmedLeft (2)); } }
        mixLock.setBounds (6, 28, 22, 24); mixDie.setBounds (30, 28, 22, 24);
        auto r = getLocalBounds().withTrimmedTop (304).withHeight (96).reduced (14, 0); r.removeFromLeft (96); drop.setBounds (r.removeFromRight (200).withSizeKeepingCentre (200, 72)); r.removeFromRight (10); if (oct) oct->setBounds (r.removeFromLeft (92).withSizeKeepingCentre (92, 42)); r.removeFromLeft (8); const int w = r.getWidth() / jmax (1, knobs.size()); for (auto* k : knobs) k->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 74), 80));
    }
    void paint (Graphics& g) override
    {
        auto e = Rectangle<int> (0, 304, getWidth(), 96).toFloat(); glass (g, e.reduced (1), 12, 0.1f); g.setColour (col::layer[sel]); g.fillRoundedRectangle (14, 326, 5, 52, 2.5f); g.setColour (col::ink); g.setFont (bold (17)); g.drawText (layerNames[sel], 26, 304, 90, 96, Justification::centredLeft, false);
        g.setFont (bold (11)); g.drawText ("Layer mix", 6, 8, 56, 16, Justification::centredLeft, false); g.setFont (text (11.5f)); for (int t = 0; t < kTones; ++t) { g.setColour (col::ink); g.drawText ("Note " + String (t + 1), 8, 74 + t * 36, 50, 15, Justification::centredLeft, false); }
        g.setFont (text (10)); g.setColour (col::soft); g.drawText ("Level", 8, 58, 50, 14, Justification::centredLeft, false); for (int c = 0; c < kColumns; ++c) { auto r = column (c).reduced (10, 0).withTrimmedTop (57).withHeight (16); g.drawText ("Detune", r, Justification::centredLeft, false); g.drawText ("Pan", r.withTrimmedLeft (r.getWidth() / 2 + 2), Justification::centredLeft, false); }
        g.setFont (text (12)); g.drawText ("Edit on Grains page", column (5).reduced (10, 0).withTrimmedTop (30).withHeight (26), Justification::centredLeft, false);
    }
};

// ---- Chords -----------------------------------------------------------------------------------------------------
struct ChordMap : Component, Ticker
{
    Host& host; uint32 rev = 0; int dk = -1, dt = -1, start = 0, sounding = -1; ChordMap (Host& h) : host (h) { host.addTicker (this); setTitle ("Chord map"); } ~ChordMap() override { host.removeTicker (this); if (sounding >= 0) host.proc().uiNote (sounding, false); }
    void tick() override { const uint32 r = host.proc().revision.load(); if (r != rev && isShowing()) { rev = r; repaint(); } }
    Rectangle<float> cell (int k, int row) const { const float w = (float) getWidth() / 12, h = ((float) getHeight() - 34) / kTones; return row < 0 ? Rectangle<float> ((float) k * w, 0, w, 32) : Rectangle<float> ((float) k * w, 34 + (float) (kTones - 1 - row) * h, w, h); }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); const bool fl = keyUsesFlats (p.meta.key, p.meta.scale); for (int k = 0; k < 12; ++k)
        {
            bool in = false; for (int d = 0; d < 7; ++d) in |= (p.meta.key + scaleSteps[p.meta.scale][d]) % 12 == k; const auto h = cell (k, -1).reduced (2); g.setColour (in ? col::chord.withAlpha (0.26f) : Colours::white.withAlpha (0.45f)); g.fillRoundedRectangle (h, 6); g.setColour (col::ink); g.setFont (bold (12.5f)); g.drawFittedText (String (chordName (k, p.meta.chords[(size_t) k], fl)), h.reduced (2, 0).toNearestInt(), Justification::centred, 1, 0.6f);
            for (int t = 0; t < kTones; ++t) { const auto r = cell (k, t).reduced (2, 1.5f); const int v = p.meta.chords[(size_t) k][(size_t) t]; const bool on = v != kNoTone; g.setColour (dk == k && dt == t ? col::chord.withAlpha (0.5f) : on ? Colours::white.withAlpha (0.75f) : Colours::white.withAlpha (0.22f)); g.fillRoundedRectangle (r, 5); if (on) { g.setColour (col::ink); g.setFont (text (12.5f)); g.drawText (noteName (k + v + 48, fl), r.withTrimmedRight (r.getWidth() * 0.45f), Justification::centred, false); g.setColour (col::soft); g.setFont (text (10.5f)); g.drawText ((v > 0 ? "+" : "") + String (v), r.withTrimmedLeft (r.getWidth() * 0.45f), Justification::centred, false); } }
        }
    }
    bool find (Point<float> q, int& k, int& t) const { for (k = 0; k < 12; ++k) for (t = -1; t < kTones; ++t) if (cell (k, t).contains (q)) return true; return false; }
    void sound (int k) { auto& p = host.proc(); if (sounding >= 0) p.uiNote (sounding, false); sounding = k >= 0 ? 48 + k - (k > 7 ? 12 : 0) : -1; if (sounding >= 0) p.uiNote (sounding, true); }
    void mouseMove (const MouseEvent& e) override { int k, t; if (find (e.position, k, t)) host.readout (t < 0 ? "Chord on " + String (noteName (k, false)) : "Note " + String (t + 1), t < 0 ? "Click to hear" : "Drag to change, double-click to turn on or off"); }
    void mouseExit (const MouseEvent&) override { host.readout ({}, {}); }
    void mouseDown (const MouseEvent& e) override { int k, t; if (! find (e.position, k, t)) return; dk = k; dt = t; auto& p = host.proc(); if (t >= 0) { start = p.meta.chords[(size_t) k][(size_t) t]; if (start != kNoTone) p.checkpoint(); } sound (k); repaint(); }
    void mouseDrag (const MouseEvent& e) override { if (dk < 0 || dt < 0 || start == kNoTone) return; auto& p = host.proc(); const int v = jlimit (-12, 36, start - e.getDistanceFromDragStartY() / 7); auto& c = p.meta.chords[(size_t) dk][(size_t) dt]; if (c != v) { c = v; p.syncShared(); sound (dk); host.readout ("Note " + String (dt + 1), (v > 0 ? "+" : "") + String (v) + " st"); } }
    void mouseUp (const MouseEvent&) override { sound (-1); dk = dt = -1; repaint(); }
    void mouseDoubleClick (const MouseEvent& e) override { int k, t; if (! find (e.position, k, t) || t < 0) return; auto& p = host.proc(); p.checkpoint(); auto& c = p.meta.chords[(size_t) k][(size_t) t]; if (c == kNoTone) { int m = 0; for (int v : p.meta.chords[(size_t) k]) if (v != kNoTone) m = jmax (m, v); c = m + 3; } else c = kNoTone; p.syncShared(); }
};

struct MenuBox : Component      // stepper for values that are not host parameters
{
    String label; std::function<String()> show; std::function<void (int)> nudge; std::function<void()> open; Host& host; MenuBox (Host& h, const String& l) : label (l), host (h) { setTitle (l); }
    void paint (Graphics& g) override { auto r = getLocalBounds().toFloat().reduced (0.5f); g.setColour (col::soft); g.setFont (text (11.5f)); g.drawText (label, r.removeFromTop (16), Justification::centredLeft, false); g.setColour (Colours::white.withAlpha (isMouseOver() ? 0.95f : 0.7f)); g.fillRoundedRectangle (r, 6); g.setColour (col::chord.withAlpha (0.75f)); g.drawRoundedRectangle (r, 6, 1.2f); for (int d : { -1, 1 }) { const float x = d < 0 ? r.getX() + 11 : r.getRight() - 11; Path t; t.addTriangle (x - (float) d * 3, r.getCentreY() - 4, x - (float) d * 3, r.getCentreY() + 4, x + (float) d * 3, r.getCentreY()); g.setColour (col::ink); g.fillPath (t); } g.setFont (text (12.5f)); g.drawFittedText (show(), r.reduced (19, 0).toNearestInt(), Justification::centred, 1, 0.8f); }
    void mouseEnter (const MouseEvent&) override { repaint(); } void mouseExit (const MouseEvent&) override { repaint(); }
    void mouseDown (const MouseEvent& e) override { if (e.x < 22) nudge (-1); else if (e.x > getWidth() - 22) nudge (1); else open(); repaint(); }
};

struct ChordsPage : Page
{
    Host& host; Header head; ChordMap map; MenuBox key, scale, size; Stepper voicing, inv, order; Toggle on, lead; Knob strum, human, glide; Progression prog;
    ChordsPage (Host& h) : host (h), head (h, MdChords, "Chords", col::chord), map (h), key (h, "Key"), scale (h, "Scale"), size (h, "Chord size"), voicing (h, pSpread, "Voicing", col::chord), inv (h, pInversion, "Inversion", col::chord), order (h, pStrumDir, "Strum order", col::chord), on (h, pChordOn, "One-finger chords", col::chord), lead (h, pLeading, "Voice leading", col::chord), strum (h, pStrum, "Strum", col::chord), human (h, pHuman, "Humanise", col::chord), glide (h, pGlide, "Glide", col::chord), prog (h)
    {
        for (Component* c : std::initializer_list<Component*> { &head, &map, &key, &scale, &size, &voicing, &inv, &order, &on, &lead, &strum, &human, &glide, &prog }) addAndMakeVisible (c); auto& p = h.proc();
        auto set = [this] (int k, int s, int z) { host.proc().setChordSettings (k, s, z); host.changed(); };
        key.show = [&p] { return String (noteName (p.meta.key, keyUsesFlats (p.meta.key, p.meta.scale))); }; key.nudge = [&p, set] (int d) { set ((p.meta.key + d + 12) % 12, p.meta.scale, p.meta.size); }; key.open = [this, set] { list (key, 12, [] (int i) { return String (noteName (i, i != 6)); }, [this, set] (int i) { set (i, host.proc().meta.scale, host.proc().meta.size); }); };
        scale.show = [&p] { return String (scaleNames[p.meta.scale]); }; scale.nudge = [&p, set] (int d) { set (p.meta.key, (p.meta.scale + d + kScales) % kScales, p.meta.size); }; scale.open = [this, set] { list (scale, kScales, [] (int i) { return String (scaleNames[i]); }, [this, set] (int i) { set (host.proc().meta.key, i, host.proc().meta.size); }); };
        size.show = [&p] { return String (sizeNames[p.meta.size]); }; size.nudge = [&p, set] (int d) { set (p.meta.key, p.meta.scale, (p.meta.size + d + kSizes) % kSizes); }; size.open = [this, set] { list (size, kSizes, [] (int i) { return String (sizeNames[i]); }, [this, set] (int i) { set (host.proc().meta.key, host.proc().meta.scale, i); }); };
    }
    void list (Component& at, int n, std::function<String (int)> name, std::function<void (int)> done) { PopupMenu m; for (int i = 0; i < n; ++i) m.addItem (i + 1, name (i)); Component::SafePointer<ChordsPage> self (this); m.showMenuAsync (PopupMenu::Options().withTargetComponent (at).withParentComponent (editorOf (this)), [self, done] (int c) { if (self != nullptr && c > 0) done (c - 1); }); }
    void refresh() override { for (Component* c : std::initializer_list<Component*> { &key, &scale, &size, &map }) c->repaint(); }
    void paint (Graphics& g) override { glass (g, Rectangle<float> (0, 0, 206, 330).reduced (1), 12, 0.3f); }
    void resized() override
    {
        auto l = Rectangle<int> (0, 0, 206, 330).reduced (14, 8); head.setBounds (l.removeFromTop (28)); on.setBounds (l.removeFromTop (26)); lead.setBounds (l.removeFromTop (26)); l.removeFromTop (4); for (Component* c : std::initializer_list<Component*> { &key, &scale, &size, &voicing, &inv }) { c->setBounds (l.removeFromTop (42)); l.removeFromTop (3); }
        auto r = getLocalBounds().withTrimmedLeft (216); auto k = r.removeFromRight (96); strum.setBounds (k.removeFromTop (92).reduced (6, 2)); order.setBounds (k.removeFromTop (44)); k.removeFromTop (8); human.setBounds (k.removeFromTop (92).reduced (6, 2)); glide.setBounds (k.removeFromTop (92).reduced (6, 2)); r.removeFromRight (6); map.setBounds (r.withHeight (330)); prog.setBounds (0, 342, getWidth(), 56);
    }
};

// ---- Grains -----------------------------------------------------------------------------------------------------
struct Wave : Component, Ticker, FileDragAndDropTarget, ModTarget
{
    Host& host; int slot; uint32 rev = 0; float pos = -1; bool hover = false, dragging = false; Rectangle<int> name, root; struct Mark { float x, y, a; }; std::vector<Mark> marks; float rate = 0; Random rnd; float r0 = 0;
    Wave (Host& h, int s) : host (h), slot (s) { host.addTicker (this); setTitle (s ? "Sample B" : "Sample A"); } ~Wave() override { host.removeTicker (this); }
    int pp() const { return slot ? pGrainPosB : pGrainPosA; } int modParam() const override { return pp(); } Colour c() const { return slot ? Colour (0xff18bfd8) : col::layer[5]; }
    void tick() override
    {
        if (! isShowing()) return; auto& p = host.proc(); const float x = p.engine.shown[pp()].load(), m = p.engine.shown[pGrainMorph].load(), share = slot ? m : 1 - m; rate += p.engine.grainRate.load() / 30.0f * share; const float spray = p.engine.shown[pGrainSpray].load() * 0.5f; bool any = ! marks.empty();
        while (rate >= 1) { rate -= 1; if (marks.size() < 60) { float q = x + (rnd.nextFloat() * 2 - 1) * spray; q -= std::floor (q); marks.push_back ({ q, rnd.nextFloat(), 1 }); any = true; } } if (rate > 1) rate = 0; for (auto& k : marks) k.a -= 0.09f; marks.erase (std::remove_if (marks.begin(), marks.end(), [] (const Mark& k) { return k.a <= 0; }), marks.end());
        if (any || rev != p.revision.load() || std::abs (x - pos) > 0.001f || host.dragSource() != 0) { rev = p.revision.load(); pos = x; repaint(); }
    }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (12, 8).withTrimmedTop (28).withTrimmedBottom (4); }
    void paint (Graphics& g) override
    {
        glass (g, getLocalBounds().toFloat().reduced (1), 12, slot ? 0.55f : 0.05f, hover ? 0.85f : 0.56f); auto& p = host.proc(); const auto* s = p.sample (slot); const auto a = area(); g.setColour (c()); g.fillRoundedRectangle (12, 11, 20, 20, 5); g.setColour (Colours::white); g.setFont (bold (13)); g.drawText (slot ? "B" : "A", 12, 11, 20, 20, Justification::centred, false);
        g.setColour (col::ink); g.setFont (bold (13)); g.drawFittedText (s ? String (s->name) : String ("Drop audio here"), name, Justification::centredLeft, 1, 0.8f); Path t; t.addTriangle ((float) name.getRight() - 14, 18, (float) name.getRight() - 4, 18, (float) name.getRight() - 9, 24); g.fillPath (t); if (s) { g.setColour (Colours::white.withAlpha (0.7f)); g.fillRoundedRectangle (root.toFloat(), 5); g.setColour (col::ink); g.setFont (text (12)); g.drawText ("Root " + LayersPage::rootText (s->root), root, Justification::centred, false); }
        if (s) { const int n = (int) (a.getWidth() / 3); for (int i = 0; i < n; ++i) { const float h = jmax (1.0f, s->peaks[(size_t) (i * 511 / n)] * a.getHeight() * 0.48f), x = (float) i / (float) n, d = std::abs (x - pos); g.setColour (c().withAlpha (0.35f + 0.6f * std::exp (-d * d * 90))); g.fillRoundedRectangle (a.getX() + (float) i * 3, a.getCentreY() - h, 2.1f, h * 2, 1); } }
        for (const auto& m : marks) { const float w = p.value (pGrainSize) * 0.05f + 3; g.setColour (col::ink.withAlpha (m.a * 0.55f)); g.fillRoundedRectangle (a.getX() + m.x * a.getWidth() - w / 2, a.getY() + m.y * (a.getHeight() - 5), w, 4, 2); }
        g.setColour (host.dragSource() ? col::mod : col::ink); const float px = a.getX() + pos * a.getWidth(); g.drawLine (px, a.getY(), px, a.getBottom(), 2); g.fillEllipse (px - 5, a.getBottom() - 5, 10, 10); if (hover) { g.setColour (c()); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2), 12, 3); }
    }
    void resized() override { name = { 40, 9, getWidth() - 190, 24 }; root = { getWidth() - 142, 9, 130, 23 }; }
    void mouseMove (const MouseEvent& e) override { if (root.contains (e.getPosition())) host.readout ("Root note", "Drag to retune, double-click for the detected pitch"); else if (name.contains (e.getPosition())) host.readout ("Sample", "Click to change"); else host.readout (slot ? "Position B" : "Position A", valueText (pp(), host.proc().norm (pp()))); }
    void mouseExit (const MouseEvent&) override { host.readout ({}, {}); }
    void mouseDown (const MouseEvent& e) override { auto& p = host.proc(); if (name.contains (e.getPosition())) { menu(); return; } if (root.contains (e.getPosition())) { if (auto* s = p.sample (slot)) { p.checkpoint(); r0 = hzToMidi (s->root); } return; } r0 = 0; p.checkpoint(); p.param (pp()).beginChangeGesture(); dragging = true; mouseDrag (e); }
    void mouseDrag (const MouseEvent& e) override { auto& p = host.proc(); if (dragging) { const auto a = area(); p.setNorm (pp(), jlimit (0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth())); host.readout (slot ? "Position B" : "Position A", valueText (pp(), p.norm (pp()))); } else if (r0 > 0 && std::abs (e.getDistanceFromDragStartY()) > 2) { const float m = jlimit (12.0f, 120.0f, e.mods.isShiftDown() ? r0 - (float) e.getDistanceFromDragStartY() * 0.01f : std::round (r0 - (float) e.getDistanceFromDragStartY() / 8.0f)); p.retune (slot, midiToHz (m)); } }
    void mouseUp (const MouseEvent&) override { if (dragging) host.proc().param (pp()).endChangeGesture(); dragging = false; r0 = 0; }
    void mouseDoubleClick (const MouseEvent& e) override { if (root.contains (e.getPosition())) host.proc().retune (slot, 0); }
    void menu() { PopupMenu m; m.addItem (1, "Choose a file"); m.addSectionHeader ("Built-in"); for (int i = 0; i < kFactorySamples; ++i) m.addItem (10 + i, factorySampleNames[i], true, host.proc().meta.samples[(size_t) slot].factory == i); Component::SafePointer<Wave> self (this); m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (name)).withParentComponent (editorOf (this)), [self] (int c) { if (self == nullptr || c == 0) return; if (c == 1) LayersPage::chooseFile (self->host, self->slot); else self->host.proc().useFactorySample (self->slot, c - 10); self->host.changed(); }); }
    bool isInterestedInFileDrag (const StringArray& f) override { return f.size() == 1; } void fileDragEnter (const StringArray&, int, int) override { hover = true; repaint(); } void fileDragExit (const StringArray&) override { hover = false; repaint(); }
    void filesDropped (const StringArray& f, int, int) override { hover = false; String err; if (host.proc().loadSample (slot, File (f[0]), err)) { const auto* s = host.proc().sample (slot); host.readout ("Loaded", s->confidence < 0.25f ? "No clear pitch: plays from C3" : "Detected " + LayersPage::rootText (s->root)); } else host.readout ("Sample not loaded", err); host.changed(); repaint(); }
};

struct GrainsPage : Page
{
    Host& host; Header head; Wave a, b; Bar morph; OwnedArray<Knob> knobs;
    GrainsPage (Host& h) : host (h), head (h, MdGrains, "Grains", col::layer[5]), a (h, 0), b (h, 1), morph (h, pGrainMorph, col::layer[5]) { for (Component* c : std::initializer_list<Component*> { &head, &a, &b, &morph }) addAndMakeVisible (c); const std::pair<int, const char*> k[] = { { pGrainSize, "Size" }, { pGrainDensity, "Density" }, { pGrainSpray, "Spray" }, { pGrainScan, "Scan" }, { pGrainPitch, "Pitch spread" }, { pGrainOctave, "Octave grains" }, { pGrainReverse, "Reverse" }, { pGrainWidth, "Width" }, { pGrainColour, "Colour" }, { pGrainAttack, "Attack" }, { pGrainRelease, "Release" }, { pGrainLevel, "Level" } }; for (auto& q : k) addAndMakeVisible (knobs.add (new Knob (h, q.first, q.second, col::layer[5]))); }
    void refresh() override { a.repaint(); b.repaint(); }
    void resized() override { auto r = getLocalBounds(); head.setBounds (r.removeFromTop (28).withWidth (180)); auto w = r.removeFromTop (196); const int hw = w.getWidth() / 2 - 5; a.setBounds (w.removeFromLeft (hw)); b.setBounds (w.removeFromRight (hw)); r.removeFromTop (30); morph.setBounds (r.removeFromTop (22).reduced (120, 0)); r.removeFromTop (22); const int kw = r.getWidth() / knobs.size(); for (auto* k : knobs) k->setBounds (r.removeFromLeft (kw).withHeight (92).reduced (5, 0)); }
    void paint (Graphics& g) override { const auto m = morph.getBounds().toFloat(); g.setFont (bold (15)); g.setColour (col::ink); g.drawText ("Grain Morph", m.translated (0, -24), Justification::centred, false); g.setFont (bold (14)); g.drawText ("A", m.withX (m.getX() - 40).withWidth (30), Justification::centredRight, false); g.drawText ("B", m.withX (m.getRight() + 10).withWidth (30), Justification::centredLeft, false); }
};

// ---- Matter -----------------------------------------------------------------------------------------------------
struct PartialPlot : Component, Ticker
{
    Host& host; std::array<float, 12> key {}; PartialPlot (Host& h) : host (h) { host.addTicker (this); setInterceptsMouseClicks (false, false); } ~PartialPlot() override { host.removeTicker (this); }
    void tick() override { if (! isShowing()) return; auto& e = host.proc().engine; std::array<float, 12> k {}; int n = 0; for (int i : { pMatX, pMatY, pMatZ, pMat0, pMat1, pMat2, pMat3, pMatStretch, pMatDecay }) k[(size_t) n++] = e.shown[i].load(); if (k != key) { key = k; repaint(); } }
    void paint (Graphics& g) override
    {
        glass (g, getLocalBounds().toFloat().reduced (1), 12, 0.7f); auto& p = host.proc(); auto& e = p.engine; const int c[4] = { (int) p.value (pMat0), (int) p.value (pMat1), (int) p.value (pMat2), (int) p.value (pMat3) }; MatterBlend m; const auto& d = params(); blendMatter (c, e.shown[pMatX].load(), e.shown[pMatY].load(), e.shown[pMatZ].load(), d[pMatStretch].denorm (e.shown[pMatStretch].load()), d[pMatDecay].denorm (e.shown[pMatDecay].load()), m);
        g.setColour (col::ink); g.setFont (bold (13)); g.drawText ("Partials", 14, 8, 100, 18, Justification::centredLeft, false); auto a = getLocalBounds().toFloat().reduced (16, 10).withTrimmedTop (22).withTrimmedBottom (16); g.setFont (text (10.5f));
        for (int o = 0; o <= 5; ++o) { const float x = a.getX() + (float) o / 5.4f * a.getWidth(); g.setColour (col::ink.withAlpha (0.12f)); g.drawVerticalLine ((int) x, a.getY(), a.getBottom()); g.setColour (col::soft); g.drawText (String (1 << o) + "x", Rectangle<float> (x - 20, a.getBottom() + 2, 40, 14), Justification::centred, false); }
        for (int k = 0; k < kModes; ++k) { const float x = std::log2 (m.ratio[k]) / 5.4f, h = jlimit (0.02f, 1.0f, (20 * std::log10 (m.gain[k] + 1.0e-5f) + 48) / 48), w = 2.5f + 3.0f * jlimit (0.0f, 1.0f, (std::log2 (m.t60[k]) + 4) / 7); if (x > 1 || x < -0.02f) continue; g.setColour (film().at (0.15f + x * 0.6f, 0.05f)); g.fillRoundedRectangle (a.getX() + x * a.getWidth() - w / 2, a.getBottom() - h * a.getHeight(), w, h * a.getHeight(), w / 2); }
    }
};
struct MatterPage : Page
{
    Host& host; Header head; Stage stage; OwnedArray<Stepper> corners; OwnedArray<Knob> knobs; PartialPlot plot;
    MatterPage (Host& h, Spectrum& s) : host (h), head (h, MdMatter, "Matter", col::matter), stage (h, s, true), plot (h)
    {
        addAndMakeVisible (stage); addAndMakeVisible (head); addAndMakeVisible (plot); static const char* const n[4] = { "Top left", "Top right", "Bottom left", "Bottom right" }; for (int c = 0; c < 4; ++c) addAndMakeVisible (corners.add (new Stepper (h, pMat0 + c, n[c], col::matter)));
        const std::pair<int, const char*> k[] = { { pMatX, "Pad X" }, { pMatY, "Pad Y" }, { pMatZ, "Overtones" }, { pMatStrike, "Hardness" }, { pMatFeed, "Layer feed" }, { pMatDecay, "Decay" }, { pMatStretch, "Stretch" }, { pMatWidth, "Width" }, { pMatLevel, "Level" } }; for (auto& q : k) addAndMakeVisible (knobs.add (new Knob (h, q.first, q.second, col::matter)));
    }
    void resized() override { auto r = getLocalBounds(); auto l = r.removeFromLeft (470); stage.setBounds (l); head.setBounds (0, 0, 170, 28); r.removeFromLeft (14); auto c = r.removeFromTop (46); const int cw = c.getWidth() / 4; for (auto* s : corners) s->setBounds (c.removeFromLeft (cw).reduced (4, 1)); r.removeFromTop (12); auto k = r.removeFromBottom (102); r.removeFromBottom (12); plot.setBounds (r); const int kw = k.getWidth() / knobs.size(); for (auto* q : knobs) q->setBounds (k.removeFromLeft (kw).withTrimmedTop (8).reduced (1, 0)); }
};

// ---- Effects ----------------------------------------------------------------------------------------------------
struct FxUnit : Component
{
    Host& host; int fx; Header head; Toggle on; OwnedArray<Component> items; static constexpr int mods[kFx] = { MdShimmer, MdOtt, MdDelay, MdSaturation, MdChorus }; static constexpr int ons[kFx] = { pShOn, pOtOn, pSdOn, pStOn, pChOn }; std::function<void (FxUnit*, const MouseEvent&, int)> move;
    FxUnit (Host& h, int f) : host (h), fx (f), head (h, mods[f], moduleNames[mods[f]], col::fx), on (h, ons[f], {}, col::fx)
    {
        addAndMakeVisible (head); addAndMakeVisible (on); auto K = [&] (int i, const char* n) { items.add (new Knob (h, i, n, col::fx)); }; auto T = [&] (int i, const char* n) { items.add (new Toggle (h, i, n, col::fx)); }; auto S = [&] (int i, const char* n) { items.add (new Stepper (h, i, n, col::fx)); };
        switch (f) { case 0: K (pShSize, "Size"); K (pShDecay, "Decay"); K (pShShimmer, "Shimmer"); K (pShTone, "Tone"); K (pShMix, "Mix"); S (pShInterval, "Interval"); break; case 1: K (pOtDepth, "Depth"); K (pOtTime, "Time"); K (pOtLow, "Low"); K (pOtHigh, "High"); K (pOtGain, "Output"); break; case 2: K (pSdTime, "Time"); K (pSdFeedback, "Feedback"); K (pSdSpread, "Spread"); K (pSdSmear, "Smear"); K (pSdMix, "Mix"); T (pSdSync, "Sync"); break; case 3: K (pStDrive, "Drive"); K (pStHarm, "Even harmonics"); K (pStTone, "Tone"); K (pStMix, "Mix"); break; default: K (pChRate, "Rate"); K (pChDepth, "Depth"); K (pChWidth, "Width"); K (pChMix, "Mix"); } for (auto* c : items) addAndMakeVisible (c);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }
    void resized() override { auto r = getLocalBounds().reduced (12, 10); head.setBounds (r.removeFromTop (26)); on.setBounds (r.removeFromTop (28)); r.removeFromTop (4); const int w = r.getWidth() / 2; int i = 0; for (auto* c : items) { auto q = Rectangle<int> (r.getX() + (i % 2) * w, r.getY() + (i / 2) * 104, w, 100); c->setBounds (dynamic_cast<Knob*> (c) ? q.reduced (3, 2) : dynamic_cast<Toggle*> (c) ? q.withSizeKeepingCentre (72, 24) : q.withSizeKeepingCentre (w - 10, 42)); ++i; } }
    void paint (Graphics& g) override { const bool o = host.proc().value (ons[fx]) > 0.5f; glass (g, getLocalBounds().toFloat().reduced (1), 14, 0.15f * (float) fx, o ? 0.62f : 0.34f); }
    void mouseEnter (const MouseEvent&) override { host.readout (moduleNames[mods[fx]], "Drag the panel to reorder"); } void mouseExit (const MouseEvent&) override { host.readout ({}, {}); }
    void mouseDown (const MouseEvent& e) override { if (move) move (this, e, 0); } void mouseDrag (const MouseEvent& e) override { if (move) move (this, e, 1); } void mouseUp (const MouseEvent& e) override { if (move) move (this, e, 2); }
};
struct FxPage : Page
{
    Host& host; OwnedArray<FxUnit> units; int grabX = 0; FxUnit* held = nullptr;
    FxPage (Host& h) : host (h)
    {
        for (int f = 0; f < kFx; ++f) { auto* u = units.add (new FxUnit (h, f)); addAndMakeVisible (u); u->move = [this] (FxUnit* q, const MouseEvent& e, int phase) { const auto pt = e.getEventRelativeTo (this).getPosition(); auto& o = host.proc().meta.fxOrder; if (phase == 0) { held = q; grabX = e.x; q->toFront (false); } else if (phase == 1 && held && e.getDistanceFromDragStart() > 4) { q->setTopLeftPosition (pt.x - grabX, 0); const int w = getWidth() / kFx, slot = jlimit (0, kFx - 1, q->getBounds().getCentreX() / w); int cur = 0; for (int i = 0; i < kFx; ++i) if (o[(size_t) i] == q->fx) cur = i; if (slot != cur) { host.proc().checkpoint(); int v = o[(size_t) cur]; const int st = slot > cur ? 1 : -1; for (int i = cur; i != slot; i += st) o[(size_t) i] = o[(size_t) (i + st)]; o[(size_t) slot] = v; host.proc().syncShared(); place (true); } } else if (phase == 2) { held = nullptr; place (true); } }; }
    }
    void place (bool animate) { const int w = getWidth() / kFx; for (int i = 0; i < kFx; ++i) { auto* u = units[host.proc().meta.fxOrder[(size_t) i]]; if (u == held) continue; const Rectangle<int> r (i * w + 3, 0, w - 6, getHeight()); if (animate) Desktop::getInstance().getAnimator().animateComponent (u, r, 1, 140, false, 1, 1); else u->setBounds (r); } }
    void resized() override { place (false); } void refresh() override { place (false); repaint(); for (auto* u : units) u->repaint(); }
};

// ---- Modulation dock --------------------------------------------------------------------------------------------
struct SourceChip : Component
{
    Host& host; int src; bool drag = false, over = false; std::function<bool()> selected; std::function<void()> pick; SourceChip (Host& h, int s) : host (h), src (s) { setTitle (srcNames[s]); setMouseCursor (MouseCursor::DraggingHandCursor); }
    void paint (Graphics& g) override { auto r = getLocalBounds().toFloat().reduced (1); const bool s = selected && selected(); g.setColour (s ? col::mod : Colours::white.withAlpha (over ? 0.95f : 0.65f)); g.fillRoundedRectangle (r, 6); g.setColour (s ? Colours::white : col::mod); for (int y = 0; y < 3; ++y) for (int x = 0; x < 2; ++x) g.fillEllipse (r.getX() + 6 + (float) x * 4.5f, r.getCentreY() - 6 + (float) y * 4.8f, 2.4f, 2.4f); g.setColour (s ? Colours::white : col::ink); g.setFont (text (12)); g.drawFittedText (srcNames[src], r.withTrimmedLeft (19).toNearestInt(), Justification::centredLeft, 1, 0.8f); }
    void mouseEnter (const MouseEvent&) override { over = true; host.readout (srcNames[src], "Drag onto a control to modulate it"); repaint(); } void mouseExit (const MouseEvent&) override { over = false; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent&) override { drag = false; if (pick) pick(); }
    void mouseDrag (const MouseEvent& e) override { if (! drag && e.getDistanceFromDragStart() > 4) { drag = true; host.beginModDrag (src, this); } if (drag) host.moveModDrag (e.getScreenPosition()); }
    void mouseUp (const MouseEvent& e) override { if (drag) host.endModDrag (e.getScreenPosition()); drag = false; }
};

struct SourceScope : Component, Ticker      // draws and edits the selected source
{
    Host& host; int src = SLfo1; float phase = 0; SourceScope (Host& h) : host (h) { host.addTicker (this); } ~SourceScope() override { host.removeTicker (this); }
    void tick() override { if (isShowing()) repaint(); }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (Colours::white.withAlpha (0.6f)); g.fillRoundedRectangle (r, 8); const auto a = r.reduced (10, 10); g.setColour (col::ink.withAlpha (0.12f)); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
        if (src >= SLfo1 && src <= SLfo3) { const int sh = (int) p.value (pLfo0 + (src - SLfo1) * 4 + 1); Path q; for (int i = 0; i <= 160; ++i) { const float t = (float) i / 160 * 2, ph = t - std::floor (t); float v = 0; auto hs = [] (int c) { return fsin ((float) c * 0.377f + 0.2f) * 0.9f; }; const float tt = t * 3, fr = tt - std::floor (tt); switch (sh) { case 0: v = fsin (ph); break; case 1: v = 1 - 4 * std::abs ((ph < 0.75f ? ph + 0.25f : ph - 0.75f) - 0.5f); break; case 2: v = 1 - 2 * ph; break; case 3: v = ph < 0.5f ? 1.0f : -1.0f; break; case 4: v = hs ((int) tt); break; default: { const float s = fr * fr * (3 - 2 * fr); v = lerp (hs ((int) tt), hs ((int) tt + 1), s); } } const Point<float> k (a.getX() + (float) i / 160 * a.getWidth(), a.getCentreY() - v * a.getHeight() * 0.46f); i ? q.lineTo (k) : q.startNewSubPath (k); } g.setColour (col::mod); g.strokePath (q, PathStrokeType (2.4f, PathStrokeType::curved)); }
        else if (src == SEnv1 || src == SEnv2) { const int b = pEnv0 + (src - SEnv1) * 4; const float at = p.norm (b), d = p.norm (b + 1), s = p.value (b + 2), rl = p.norm (b + 3), u = a.getWidth() / 3.6f; float x = a.getX(); Path q; q.startNewSubPath (x, a.getBottom()); x += 3 + at * u; q.lineTo (x, a.getY()); const float x2 = x + 3 + d * u; q.quadraticTo (x + (x2 - x) * 0.25f, a.getY() + (1 - s) * a.getHeight() * 0.85f, x2, a.getBottom() - s * a.getHeight()); const float x3 = x2 + u * 0.5f; q.lineTo (x3, a.getBottom() - s * a.getHeight()); q.quadraticTo (x3 + rl * u * 0.25f, a.getBottom() - s * a.getHeight() * 0.15f, x3 + 3 + rl * u, a.getBottom()); g.setColour (col::mod); g.strokePath (q, PathStrokeType (2.4f, PathStrokeType::curved)); q.closeSubPath(); g.setColour (col::mod.withAlpha (0.14f)); g.fillPath (q); }
        else if (src == SSeq1 || src == SSeq2) { const int s = src - SSeq1, n = (int) p.value (pSeq0 + s * 3); const float w = a.getWidth() / kSeqSteps; for (int i = 0; i < kSeqSteps; ++i) { const float v = p.meta.seq[(size_t) s][(size_t) i], x = a.getX() + (float) i * w, h = v * a.getHeight() * 0.5f; g.setColour (i < n ? col::ink.withAlpha (0.06f) : col::ink.withAlpha (0.02f)); g.fillRoundedRectangle (x + 1.5f, a.getY(), w - 3, a.getHeight(), 3); g.setColour (i < n ? col::mod : col::faint.withAlpha (0.5f)); g.fillRoundedRectangle (Rectangle<float>::leftTopRightBottom (x + 1.5f, a.getCentreY() - jmax (h, 1.2f), x + w - 1.5f, a.getCentreY() - jmin (h, -1.2f)), 2.5f); } }
        else { static const char* const d[] = { "How hard the key is played, 0 to 100%.", "Distance from C3: low notes negative, high notes positive.", "MIDI controller 1.", "Channel or polyphonic pressure.", "A new random value for every note." }; g.setColour (col::soft); g.setFont (text (13)); g.drawFittedText (src >= SVelocity && src <= SRandom ? d[src - SVelocity] : "The macro knob's position, 0 to 100%.", a.toNearestInt(), Justification::centred, 2, 0.9f); }
    }
    void edit (const MouseEvent& e) { if (src != SSeq1 && src != SSeq2) return; const auto a = getLocalBounds().toFloat().reduced (11); auto& p = host.proc(); const int i = jlimit (0, kSeqSteps - 1, (int) ((e.position.x - a.getX()) / a.getWidth() * kSeqSteps)); float v = jlimit (-1.0f, 1.0f, (a.getCentreY() - e.position.y) / (a.getHeight() * 0.5f)); if (std::abs (v) < 0.06f || e.mods.isPopupMenu()) v = 0; p.meta.seq[(size_t) (src - SSeq1)][(size_t) i] = v; p.syncShared(); host.readout ("Step " + String (i + 1), String (roundToInt (v * 100)) + "%"); }
    void mouseDown (const MouseEvent& e) override { if (src == SSeq1 || src == SSeq2) { host.proc().checkpoint(); edit (e); } } void mouseDrag (const MouseEvent& e) override { edit (e); } void mouseUp (const MouseEvent&) override { host.readout ({}, {}); }
};

struct RouteList : Component, Ticker
{
    Host& host; uint32 rev = 0; int row = -1; float start = 0; int scroll = 0, over = -1; RouteList (Host& h) : host (h) { host.addTicker (this); setTitle ("Modulation routes"); } ~RouteList() override { host.removeTicker (this); }
    void tick() override { const uint32 r = host.proc().revision.load(); if (r != rev && isShowing()) { rev = r; repaint(); } }
    std::vector<int> used() const { std::vector<int> v; for (int i = 0; i < kRoutes; ++i) if (host.proc().meta.routes[(size_t) i].src != 0) v.push_back (i); return v; }
    static constexpr int rh = 24; Rectangle<float> amountBox (float y) const { return { (float) getWidth() - 132, y + 5, 104, rh - 10 }; }
    void paint (Graphics& g) override
    {
        const auto u = used(); if (u.empty()) { g.setColour (col::soft); g.setFont (text (13)); g.drawFittedText ("Drag a source onto any knob, slider, waveform, or the pad.", getLocalBounds().reduced (30, 10), Justification::centred, 3, 1); return; }
        scroll = jlimit (0, jmax (0, (int) u.size() * rh - getHeight()), scroll); for (size_t i = 0; i < u.size(); ++i)
        {
            const auto& r = host.proc().meta.routes[(size_t) u[i]]; const float y = (float) ((int) i * rh - scroll); if ((int) i == over) { g.setColour (Colours::white.withAlpha (0.6f)); g.fillRoundedRectangle (0, y + 1, (float) getWidth(), rh - 2, 5); } g.setColour (col::mod); g.setFont (bold (12)); g.drawText (srcNames[r.src], Rectangle<float> (8, y, 84, rh), Justification::centredLeft, false); g.setColour (col::ink); g.setFont (text (12)); g.drawFittedText (fullName (r.dst), Rectangle<float> (94, y, (float) getWidth() - 276, rh).toNearestInt(), Justification::centredLeft, 1, 0.75f);
            const auto b = amountBox (y); g.setColour (col::ink.withAlpha (0.09f)); g.fillRoundedRectangle (b, 4); const float c = b.getCentreX(), w = r.amt * b.getWidth() * 0.5f; g.setColour (col::mod); g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (c, c + w), b.getY(), jmax (c, c + w), b.getBottom())); g.setColour (col::ink); g.setFont (text (10.5f)); g.drawText (String (roundToInt (r.amt * 100)) + "%", b.withX (b.getX() - 46).withWidth (40), Justification::centredRight, false); const float x = (float) getWidth() - 14, cy = y + rh * 0.5f; g.setColour (col::soft); g.drawLine (x - 4, cy - 4, x + 4, cy + 4, 1.8f); g.drawLine (x - 4, cy + 4, x + 4, cy - 4, 1.8f);
        }
    }
    int at (int y) const { const int i = (y + scroll) / rh; return i >= 0 && i < (int) used().size() ? i : -1; }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.y); if (o != over) { over = o; repaint(); } } void mouseExit (const MouseEvent&) override { over = -1; repaint(); }
    void mouseDown (const MouseEvent& e) override { const int i = at (e.y); row = -1; if (i < 0) return; const int r = used()[(size_t) i]; auto& p = host.proc(); if (e.x > getWidth() - 26) { p.checkpoint(); p.meta.routes[(size_t) r] = {}; p.syncShared(); host.changed(); return; } if (e.x > getWidth() - 136) { p.checkpoint(); row = r; start = p.meta.routes[(size_t) r].amt; } }
    void mouseDrag (const MouseEvent& e) override { if (row < 0) return; auto& p = host.proc(); float v = jlimit (-1.0f, 1.0f, start + (float) e.getDistanceFromDragStartX() / 52.0f * (e.mods.isShiftDown() ? 0.2f : 1.0f)); if (std::abs (v) < 0.012f) v = 0; p.meta.routes[(size_t) row].amt = v; p.syncShared(); }
    void mouseDoubleClick (const MouseEvent&) override { if (row >= 0) { host.proc().meta.routes[(size_t) row].amt = 0.25f; host.proc().syncShared(); } } void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { scroll -= roundToInt (w.deltaY * 90); repaint(); }
};

struct ModDock : Component
{
    Host& host; Header head; OwnedArray<SourceChip> chips; SourceScope scope; OwnedArray<Component> edits; RouteList routes; int sel = SLfo1;
    ModDock (Host& h) : host (h), head (h, MdModulation, "Modulation", col::mod), scope (h), routes (h) { addAndMakeVisible (head); addAndMakeVisible (scope); addAndMakeVisible (routes); for (int s = 1; s < kSources; ++s) { auto* c = chips.add (new SourceChip (h, s)); c->selected = [this, s] { return sel == s; }; c->pick = [this, s] { select (s); }; addAndMakeVisible (c); } select (SLfo1); }
    void select (int s)
    {
        sel = scope.src = s; edits.clear(); auto K = [&] (int i, const char* n) { edits.add (new Knob (host, i, n, col::mod)); }; auto S = [&] (int i, const char* n) { edits.add (new Stepper (host, i, n, col::mod)); }; auto T = [&] (int i, const char* n) { edits.add (new Toggle (host, i, n, col::mod)); };
        if (s >= SLfo1 && s <= SLfo3) { const int b = pLfo0 + (s - SLfo1) * 4; K (b, "Rate"); S (b + 1, "Shape"); T (b + 2, "Sync"); T (b + 3, "Retrigger"); } else if (s == SEnv1 || s == SEnv2) { const int b = pEnv0 + (s - SEnv1) * 4; K (b, "Attack"); K (b + 1, "Decay"); K (b + 2, "Sustain"); K (b + 3, "Release"); } else if (s == SSeq1 || s == SSeq2) { const int b = pSeq0 + (s - SSeq1) * 3; S (b, "Length"); S (b + 1, "Rate"); K (b + 2, "Glide"); }
        for (auto* c : edits) addAndMakeVisible (c); for (auto* c : chips) c->repaint(); resized(); scope.repaint();
    }
    void paint (Graphics& g) override { glass (g, getLocalBounds().toFloat().reduced (1), 14, 0.4f); g.setColour (col::ink.withAlpha (0.12f)); g.fillRect (getWidth() - 418, 14, 1, getHeight() - 28); g.setColour (col::ink); g.setFont (bold (13.5f)); g.drawText ("Routes", getWidth() - 402, 10, 100, 24, Justification::centredLeft, false); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 10); auto rt = r.removeFromRight (400); rt.removeFromTop (26); routes.setBounds (rt.withTrimmedLeft (4)); r.removeFromRight (18); auto l = r.removeFromLeft (318); head.setBounds (l.removeFromTop (26)); l.removeFromTop (4); const int ch = l.getHeight() / 6; for (int i = 0; i < chips.size(); ++i) chips[i]->setBounds (l.getX() + (i % 3) * 106, l.getY() + (i / 3) * ch, 104, jmin (26, ch - 2)); r.removeFromLeft (14);
        auto e = r.removeFromBottom (82); r.removeFromBottom (6); scope.setBounds (r); int x = e.getX(); for (auto* c : edits) { const bool k = dynamic_cast<Knob*> (c) != nullptr, s = dynamic_cast<Stepper*> (c) != nullptr; const int w = k ? 70 : s ? 98 : 80; const bool rt = c == edits.getLast() && sel <= SLfo3; c->setBounds (k ? Rectangle<int> (x, e.getY(), w, 82) : Rectangle<int> (x, e.getCentreY() - (s ? 24 : 12), rt ? 106 : w, s ? 42 : 24)); x += w + 6; }
    }
};

struct DesignView : Component
{
    Host& host; OwnedArray<Click> tabs; OwnedArray<Page> pages; Strip strip; DicePanel dice; ModDock dock; int page = 0; static constexpr int n = 5;
    DesignView (Host& h, Spectrum& s) : host (h), strip (h, s), dice (h, true), dock (h)
    {
        pages.add (new LayersPage (h)); pages.add (new ChordsPage (h)); pages.add (new GrainsPage (h)); pages.add (new MatterPage (h, s)); pages.add (new FxPage (h)); static const char* const names[n] = { "Layers", "Chords", "Grains", "Matter", "Effects" };
        for (int i = 0; i < n; ++i) { auto* t = tabs.add (new Click (h)); t->setTitle (names[i]); t->onClick = [this, i] { show (i); }; t->draw = [this, i] (Graphics& g, Rectangle<float> r, bool o) { const bool s2 = page == i; g.setColour (s2 ? col::ink : Colours::white.withAlpha (o ? 0.9f : 0.5f)); g.fillRoundedRectangle (r.reduced (1), 8); g.setColour (s2 ? Colours::white : col::ink); g.setFont (bold (13.5f)); g.drawText (names[i], r, Justification::centred, false); }; addAndMakeVisible (t); addChildComponent (pages[i]); }
        addAndMakeVisible (strip); addAndMakeVisible (dice); addAndMakeVisible (dock); show (0); setInterceptsMouseClicks (false, true);
    }
    void show (int i) { page = i; for (int k = 0; k < n; ++k) pages[k]->setVisible (k == i); for (auto* t : tabs) t->repaint(); }
    void refresh() { for (auto* p : pages) p->refresh(); dock.routes.repaint(); repaint(); }
    void resized() override { auto r = getLocalBounds().reduced (24, 0); r.removeFromTop (6); auto t = r.removeFromTop (34); for (auto* q : tabs) { q->setBounds (t.removeFromLeft (84)); t.removeFromLeft (4); } dice.setBounds (t.removeFromRight (330)); t.removeFromRight (20); t.removeFromLeft (20); strip.setBounds (t.reduced (0, 3)); r.removeFromTop (12); auto d = r.removeFromBottom (228); r.removeFromBottom (8); dock.setBounds (d.withTrimmedBottom (12)); for (auto* p : pages) p->setBounds (r); }
};
} // namespace prism::ui
