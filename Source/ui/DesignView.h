#pragma once
#include "Graphs.h"

namespace prism::ui
{
struct Page : Component { Page() { setInterceptsMouseClicks (false, true); } virtual void refresh() {} };
inline String rootText (float hz) { const float m = hzToMidi (hz); const int n = roundToInt (m), c = roundToInt ((m - (float) n) * 100); return String (noteName (n % 12, false)) + String (n / 12 - 2) + (c == 0 ? "" : (c > 0 ? " +" : " ") + String (c) + " ct"); }
inline void chooseFile (Host& h, int slot)
{
    static std::unique_ptr<FileChooser> fc; fc = std::make_unique<FileChooser> ("Choose a sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.caf"); Component::SafePointer<Component> safe (dynamic_cast<Component*> (&h));
    fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [&h, slot, safe] (const FileChooser& f) { if (safe == nullptr || ! f.getResult().existsAsFile()) return; String err; if (! h.proc().loadSample (slot, f.getResult(), err)) h.readout ("Sample not loaded", err); h.changed(); });
}
// Mute and solo keys for a layer or for Grains.
struct MuteSolo : Component
{
    Click m, s; MuteSolo (Host& h, int c) : m (h, String (layerNames[c]) + " mute"), s (h, String (layerNames[c]) + " solo")
    {
        m.draw = wordKey ("M", [&h, c] { return h.proc().mute[(size_t) c] ? Key::Violet : Key::Dark; }, 12); s.draw = wordKey ("S", [&h, c] { return h.proc().solo[(size_t) c] ? Key::Active : Key::Dark; }, 12);
        m.onClick = [&h, c] { auto& q = h.proc().mute[(size_t) c]; q = ! q; h.proc().syncGates(); h.changed(); }; s.onClick = [&h, c] { auto& q = h.proc().solo[(size_t) c]; q = ! q; h.proc().syncGates(); h.changed(); }; addAndMakeVisible (m); addAndMakeVisible (s);
    }
    void resized() override { auto r = getLocalBounds(); m.setBounds (r.removeFromLeft (getWidth() / 2 - 1)); s.setBounds (r.removeFromRight (getWidth() / 2 - 1)); }
};

// ---- Layers -----------------------------------------------------------------------------------------------------
struct LayersPage : Page
{
    Host& host; int sel = 0; static constexpr int sh = 92, lw = 524, mx = 540;
    struct Row { std::unique_ptr<Click> tab; std::unique_ptr<Stepper> sound; std::unique_ptr<MuteSolo> ms; std::unique_ptr<LockButton> lock; std::unique_ptr<DieButton> die; OwnedArray<Knob> knobs; std::unique_ptr<OscScope> scope; }; std::array<Row, kLayers> rows; OwnedArray<Bar> bars; Header mix; std::unique_ptr<EnvGraph> env; OwnedArray<Knob> adsr; std::unique_ptr<Stepper> oct; Click drop;
    LayersPage (Host& h) : host (h), mix (h, MdStack, "Layer mix"), drop (h, "Layer sample")
    {
        for (int l = 0; l < kLayers; ++l)
        {
            auto& r = rows[(size_t) l]; r.tab = std::make_unique<Click> (h, String (layerNames[l]), "Click to edit its envelope and sample"); r.tab->onClick = [this, l] { select (l); }; r.tab->draw = [this, l] (Graphics& g, Rectangle<float> q, bool o) { const bool s = sel == l; g.setGradientFill (ColourGradient (Colour (o ? 0xff414a70 : 0xff353c5e), 0, 0, Colour (0xff2a3050), 0, q.getBottom(), false)); g.fillPath (rounded (q, 4, true, false, true, false)); if (s) { g.setColour (col::violet); g.fillRect (0.0f, q.getBottom() - 2, q.getWidth(), 2.0f); } led (g, { 15, q.getCentreY() }, col::layer[l], s ? 1.0f : 0.55f, 3.4f); g.setColour (col::lit); g.setFont (text (14)); g.drawText (layerNames[l], q.withTrimmedLeft (28), Justification::centredLeft, false); chevron (g, { q.getRight() - 14, q.getCentreY() }, 1, 0, s ? col::lit : col::dim, 3.6f); };
            r.sound = std::make_unique<Stepper> (h, layerP (l, LSound), String()); r.ms = std::make_unique<MuteSolo> (h, l); r.lock = std::make_unique<LockButton> (h, MdSynth + l); r.die = std::make_unique<DieButton> (h, MdSynth + l); r.scope = std::make_unique<OscScope> (h, l); for (Component* c : std::initializer_list<Component*> { r.tab.get(), r.sound.get(), r.ms.get(), r.lock.get(), r.die.get(), r.scope.get() }) addAndMakeVisible (c);
            const std::pair<int, const char*> k[] = { { LLevel, "Level" }, { LColour, "Colour" }, { LShape, "Shape" }, { LWidth, "Width" } }; for (auto& q : k) addAndMakeVisible (r.knobs.add (new Knob (h, layerP (l, q.first), q.second)));
        }
        for (int c = 0; c < kColumns; ++c) for (int t = 0; t < kTones; ++t) for (int k = 0; k < 3; ++k) addAndMakeVisible (bars.add (new Bar (h, mixP (t, c, k), col::layer[c].withMultipliedAlpha (k == 0 ? 1.0f : 0.8f)))); addAndMakeVisible (mix); addAndMakeVisible (drop); drop.onClick = [this] { sampleMenu(); };
        drop.draw = [this] (Graphics& g, Rectangle<float> r, bool o)
        {
            const auto* s = host.proc().sample (2 + sel); well (g, r.reduced (1)); if (o) { g.setColour (col::violet); g.drawRoundedRectangle (r.reduced (2), 5, 1.3f); } const Colour c = col::layer[sel];
            if (s != nullptr) { const auto w = r.reduced (10, 26).translated (0, 4); g.setColour (c); for (int i = 0; i < (int) w.getWidth(); i += 2) { const float a = s->peaks[(size_t) (i * 511 / (int) w.getWidth())] * w.getHeight() * 0.5f; g.fillRect (w.getX() + (float) i, w.getCentreY() - a, 1.2f, a * 2 + 0.8f); } g.setColour (col::lit); g.setFont (text (12.5f)); g.drawFittedText (String (s->name), r.reduced (10, 6).toNearestInt(), Justification::topLeft, 1, 0.8f); g.setColour (col::dim); g.setFont (text (11.5f)); g.drawText ("Root " + rootText (s->root), r.reduced (10, 6), Justification::bottomLeft, false); }
            else { g.setColour (col::dim); g.setFont (text (12.5f)); g.drawFittedText (String (layerNames[sel]) + " sample: drop audio here or click", r.reduced (14, 8).toNearestInt(), Justification::centred, 3, 0.9f); }
        };
        select (0);
    }
    void sampleMenu()
    {
        PopupMenu m; m.addItem (1, "Choose a file"); PopupMenu b; for (int i = 0; i < kFactorySamples; ++i) b.addItem (10 + i, factorySampleNames[i]); m.addSubMenu ("Built-in", b); if (host.proc().sample (2 + sel) != nullptr) m.addItem (2, "Remove sample"); Component::SafePointer<LayersPage> self (this); const int s = sel;
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (drop).withParentComponent (editorOf (this)), [self, s] (int c) { if (self == nullptr || c == 0) return; auto& p = self->host.proc(); if (c == 1) chooseFile (self->host, 2 + s); else if (c == 2) { p.useFactorySample (2 + s, -1); if ((int) p.value (layerP (s, LSound)) == kSample) p.setValue (layerP (s, LSound), 0); } else p.useFactorySample (2 + s, c - 10); self->host.changed(); });
    }
    void select (int l)
    {
        sel = l; env = std::make_unique<EnvGraph> (host, layerP (l, LAttack), layerP (l, LDecay), layerP (l, LSustain), layerP (l, LRelease), col::layer[l], String (layerNames[l]) + " envelope"); addAndMakeVisible (*env); adsr.clear(); const std::pair<int, const char*> k[] = { { LAttack, "Attack" }, { LDecay, "Decay" }, { LSustain, "Sustain" }, { LRelease, "Release" } }; for (auto& q : k) addAndMakeVisible (adsr.add (new Knob (host, layerP (l, q.first), q.second))); oct = std::make_unique<Stepper> (host, layerP (l, LOct), "Octave"); addAndMakeVisible (*oct); resized(); repaint(); for (auto& r : rows) if (r.tab) r.tab->repaint(); drop.repaint();
    }
    void refresh() override { drop.repaint(); for (auto& r : rows) r.ms->repaint(); cache.reset(); repaint(); }
    static constexpr int mh = 262; Rectangle<int> column (int c) const { const int x = mx + 58, w = (getWidth() - x - 10) / kColumns; return { x + c * w, 32, w, mh - 34 }; }
    void resized() override
    {
        for (int l = 0; l < kLayers; ++l)
        {
            auto& r = rows[(size_t) l]; if (! r.tab) continue; const int y = l * (sh + 2); r.tab->setBounds (0, y, 124, 26); r.sound->setBounds (124, y, 236, 26); r.lock->setBounds (366, y + 2, 22, 22); r.die->setBounds (390, y + 2, 22, 22); r.ms->setBounds (lw - 66, y, 64, 26); for (int k = 0; k < r.knobs.size(); ++k) r.knobs[k]->setBounds (6 + k * 78, y + 29, 74, 62); r.scope->setBounds (326, y + 31, lw - 328, 57);
        }
        mix.setBounds (mx, 0, 300, 26); for (int c = 0; c < kColumns; ++c) { auto r = column (c).reduced (6, 0); r.removeFromTop (34); for (int t = 0; t < kTones; ++t) { auto q = r.removeFromTop (31); q.removeFromBottom (6); bars[(c * kTones + t) * 3]->setBounds (q.removeFromTop (14)); q.removeFromTop (3); bars[(c * kTones + t) * 3 + 1]->setBounds (q.removeFromLeft (q.getWidth() / 2).withTrimmedRight (2)); bars[(c * kTones + t) * 3 + 2]->setBounds (q.withTrimmedLeft (2)); } }
        auto r = Rectangle<int>::leftTopRightBottom (mx, mh + 8, getWidth(), getHeight()).reduced (12, 12); drop.setBounds (r.removeFromRight (168)); r.removeFromRight (12); if (env) env->setBounds (r.removeFromLeft (258)); r.removeFromLeft (10); if (oct) oct->setBounds (r.removeFromBottom (46).withWidth (124).withTrimmedTop (4)); const int w = r.getWidth() / jmax (1, adsr.size()); for (auto* k : adsr) k->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (jmin (w - 6, 84), jmin (r.getHeight(), 96)));
    }
    PaintCache cache; void paint (Graphics& g) override { cache.draw (g, *this, [this] (Graphics& q) { art (q); }); }
    void art (Graphics& g)
    {
        for (int l = 0; l < kLayers; ++l) { g.setColour (col::tab.withAlpha (0.55f)); g.fillPath (rounded (Rectangle<float> (360, (float) (l * (sh + 2)), 56, 26), 11, false, false, false, true)); if (l) { g.setColour (col::shade.withAlpha (0.5f)); g.fillRect (0.0f, (float) (l * (sh + 2)) - 1.6f, (float) lw, 0.9f); } }
        well (g, Rectangle<int>::leftTopRightBottom (mx, 30, getWidth(), mh).toFloat().reduced (1)); g.setFont (text (12.5f)); for (int c = 0; c < kColumns; ++c) { const auto r = column (c).toFloat(); if (c) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRect (r.getX(), r.getY() + 8, 0.8f, r.getHeight() - 18); } const bool quiet = host.proc().engine.shared.gate[c].load() < 0.5f; g.setColour (quiet ? col::dim.withAlpha (0.5f) : col::layer[c]); g.setFont (text (13)); g.drawText (layerNames[c], r.reduced (6, 0).withHeight (22).translated (0, 2), Justification::centredLeft, false); g.setColour (col::dim.withAlpha (0.8f)); g.setFont (text (9.5f)); g.drawText ("Detune", r.reduced (6, 0).withHeight (11).translated (0, 21), Justification::centredLeft, false); g.drawText ("Pan", r.reduced (6, 0).withHeight (11).translated (r.getWidth() * 0.5f - 4, 21), Justification::centredLeft, false); }
        g.setFont (text (12)); g.setColour (col::dim); for (int t = 0; t < kTones; ++t) g.drawText ("Note " + String (t + 1), mx + 12, 66 + t * 31, 50, 15, Justification::centredLeft, false); plate (g, Rectangle<int>::leftTopRightBottom (mx, mh + 8, getWidth(), getHeight()).toFloat().reduced (1));
    }
};

// ---- Filter -----------------------------------------------------------------------------------------------------
struct FilterPage : Page
{
    Host& host; Header head; FilterGraph graph; EnvGraph env; OwnedArray<Knob> knobs; int over = -1;
    FilterPage (Host& h, Spectrum& s) : host (h), head (h, MdFilter, "Filter", pFlOn), graph (h, s), env (h, envP (0, 0), envP (0, 1), envP (0, 2), envP (0, 3), col::teal, "Envelope 1")
    { setInterceptsMouseClicks (true, true); for (Component* c : std::initializer_list<Component*> { &head, &graph, &env }) addAndMakeVisible (c); env.live = [&h] { return h.proc().engine.sourceValue[SEnv1].load(); }; const std::pair<int, const char*> k[] = { { pFlCutoff, "Cutoff" }, { pFlRes, "Resonance" }, { pFlDrive, "Drive" }, { pFlEnv, "Envelope 1" }, { pFlKey, "Key follow" }, { pFlSpread, "Stereo offset" }, { pFlMix, "Mix" } }; for (auto& q : k) addAndMakeVisible (knobs.add (new Knob (h, q.first, q.second))); }
    Rectangle<float> typeKey (int i) const { return Rectangle<float> ((float) getWidth() - 372 + (float) (i % 2) * 187, 30 + (float) (i / 2) * 50, 183, 46); }
    void resized() override { head.setBounds (0, 0, 320, 26); graph.setBounds (0, 30, getWidth() - 384, 316); env.setBounds (getWidth() - 372, 290, 372, getHeight() - 290); auto r = Rectangle<int> (0, 354, getWidth() - 384, getHeight() - 354).reduced (14, 8); const int w = r.getWidth() / knobs.size(); for (auto* k : knobs) k->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (96, 94)); }
    PaintCache cache; void paint (Graphics& g) override { cache.draw (g, *this, [this] (Graphics& q) { art (q); }); }
    void art (Graphics& g)
    {
        plate (g, Rectangle<float> (0, 354, (float) getWidth() - 384, (float) getHeight() - 354).reduced (1)); const int cur = (int) host.proc().value (pFlType);
        for (int i = 0; i < kFilters; ++i) { const auto r = typeKey (i); const bool on = i == cur; keycap (g, r, on ? Key::Active : Key::Dark, over == i); Path q; const auto a = r.reduced (12, 11).withWidth (52); for (int k = 0; k <= 40; ++k) { const float hz = 90 * std::exp2 ((float) k / 40 * 6.4f), y = a.getY() + jlimit (0.0f, 1.0f, (16 - VoiceFilter::responseDb (i, 800, 0.45f, hz)) / 46) * a.getHeight(); k ? q.lineTo (a.getX() + (float) k / 40 * a.getWidth(), y) : q.startNewSubPath (a.getX(), y); } g.setColour (on ? col::teal : col::dim); g.strokePath (q, PathStrokeType (1.5f, PathStrokeType::curved)); g.setColour (on ? Colours::white : col::lit); g.setFont (text (13)); g.drawText (filterNames[i], r.withTrimmedLeft (76), Justification::centredLeft, false); }
    }
    int at (Point<float> q) const { for (int i = 0; i < kFilters; ++i) if (typeKey (i).contains (q)) return i; return -1; }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.position); if (o != over) { over = o; cache.reset(); repaint(); } } void mouseExit (const MouseEvent&) override { over = -1; cache.reset(); repaint(); }
    void mouseDown (const MouseEvent& e) override { const int i = at (e.position); if (i < 0) return; auto& p = host.proc(); p.checkpoint(); p.param (pFlType).beginChangeGesture(); p.setValue (pFlType, (float) i); p.param (pFlType).endChangeGesture(); if (p.value (pFlOn) < 0.5f) p.setValue (pFlOn, 1); host.changed(); cache.reset(); repaint(); } void refresh() override { cache.reset(); repaint(); head.repaint(); }
};

// ---- Chords and arpeggiator --------------------------------------------------------------------------------------
struct ChordMap : Component, Ticker
{
    Host& host; uint32 rev = 0; int dk = -1, dt = -1, start = 0, sounding = -1; ChordMap (Host& h) : host (h) { host.addTicker (this); setTitle ("Chord map"); setBufferedToImage (true); } ~ChordMap() override { host.removeTicker (this); if (sounding >= 0) host.proc().uiNote (sounding, false); }
    void tick() override { const uint32 r = host.proc().revision.load(); if (r != rev && isShowing()) { rev = r; repaint(); } }
    Rectangle<float> cell (int k, int row) const { const float w = ((float) getWidth() - 12) / 12, h = ((float) getHeight() - 46) / kTones; return row < 0 ? Rectangle<float> (6 + (float) k * w, 7, w, 31) : Rectangle<float> (6 + (float) k * w, 39 + (float) (kTones - 1 - row) * h, w, h); }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); well (g, getLocalBounds().toFloat().reduced (1), 8); const bool fl = keyUsesFlats (p.meta.key, p.meta.scale); for (int k = 0; k < 12; ++k)
        {
            bool in = false; for (int d = 0; d < 7; ++d) in |= (p.meta.key + scaleSteps[p.meta.scale][d]) % 12 == k; const auto h = cell (k, -1).reduced (2); keycap (g, h, in ? Key::Violet : Key::Dark, false, false, col::violet, 4.5f); g.setColour (Colours::white); g.setFont (text (13)); g.drawFittedText (String (chordName (k, p.meta.chords[(size_t) k], fl)), h.reduced (2, 0).toNearestInt(), Justification::centred, 1, 0.6f);
            for (int t = 0; t < kTones; ++t) { const auto r = cell (k, t).reduced (2, 1.5f); const int v = p.meta.chords[(size_t) k][(size_t) t]; const bool on = v != kNoTone; const Colour tone = ramp (0.12f + 0.8f * jlimit (0.0f, 1.0f, (float) (v + 6) / 34)); g.setColour (dk == k && dt == t ? tone.withAlpha (0.55f) : on ? tone.withAlpha (0.20f) : Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (r, 4); if (on) { g.setColour (tone); g.fillRoundedRectangle (r.withWidth (2.4f), 1); } if (on) { g.setColour (col::lit); g.setFont (text (13)); g.drawText (noteName (k + v + 48, fl), r.withTrimmedRight (r.getWidth() * 0.45f), Justification::centred, false); g.setColour (col::dim); g.setFont (text (11)); g.drawText ((v > 0 ? "+" : "") + String (v), r.withTrimmedLeft (r.getWidth() * 0.45f), Justification::centred, false); } }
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

// The held notes as a ladder, with the step that sounds now.
struct ArpScope : Component, Ticker
{
    Host& host; int pos = -1; std::vector<int> past; uint32 n = 0; ArpScope (Host& h) : host (h) { host.addTicker (this); setInterceptsMouseClicks (false, false); } ~ArpScope() override { host.removeTicker (this); }
    void tick() override { if (! isShowing()) return; const int a = host.proc().engine.arpPos.load(); if (a != pos) { pos = a; if (a >= 0) { past.push_back (a); if (past.size() > 32) past.erase (past.begin()); } else past.clear(); repaint(); } else if (++n % 20 == 0) repaint(); }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); well (g, getLocalBounds().toFloat().reduced (1)); const auto a = getLocalBounds().toFloat().reduced (12, 10); const bool on = p.value (pArOn) > 0.5f; const float gate = jmin (1.0f, p.value (pArGate)), sw = p.value (pArSwing) * 0.5f; const int N = 32; const float w = a.getWidth() / N; int tot = 1; for (int v : past) tot = jmax (tot, v + 1); tot = jmax (tot, 4);
        for (int i = 0; i < N; ++i) { const float x = a.getX() + (float) i * w; g.setColour (Colours::white.withAlpha (i % 4 == 0 ? 0.12f : 0.05f)); g.fillRect (x, a.getY(), 0.8f, a.getHeight()); const int k = i - (N - (int) past.size()); if (k < 0) continue; const float y = a.getBottom() - ((float) past[(size_t) k] + 0.5f) / (float) tot * a.getHeight(), dx = (k & 1) ? sw * w : 0.0f; const bool now = k == (int) past.size() - 1; const auto r = Rectangle<float> (x + dx + 1, y - 3, jmax (3.0f, (w - 2) * gate), 6); const Colour c = now ? Colours::white : ramp (0.2f + 0.7f * (float) past[(size_t) k] / (float) tot); g.setColour (c.withAlpha (now ? 0.35f : 0.18f)); g.fillRoundedRectangle (r.expanded (3), 4); g.setColour (c); g.fillRoundedRectangle (r, 2); }
        if (past.empty()) { g.setColour (col::dim); g.setFont (text (13)); g.drawText (on ? "Hold a key to run the pattern" : "Off. Press power, then hold a key.", a, Justification::centred, false); }
    }
};
struct ChordsPage : Page
{
    Host& host; Header head, arpHead; ChordMap map; MenuBox key, scale, size; Stepper voicing, inv, order, vmode, tuning, amode, arate, aoct; Toggle on, lead; OwnedArray<Knob> knobs, aknobs; ArpScope ladder; static constexpr int lw = 330, th = 288;
    ChordsPage (Host& h) : host (h), head (h, MdChords, "Chords"), arpHead (h, MdArp, "Arpeggiator", pArOn), map (h), key (h, "Key"), scale (h, "Scale"), size (h, "Chord size"), voicing (h, pSpread, "Voicing"), inv (h, pInversion, "Inversion"), order (h, pStrumDir, "Strum order"), vmode (h, pVoiceMode, "Note mode"), tuning (h, pTuning, "Tuning"), amode (h, pArMode, "Pattern"), arate (h, pArRate, "Rate"), aoct (h, pArOct, "Octaves"), on (h, pChordOn, "One-finger chords"), lead (h, pLeading, "Voice leading"), ladder (h)
    {
        for (Component* c : std::initializer_list<Component*> { &head, &arpHead, &map, &key, &scale, &size, &voicing, &inv, &order, &vmode, &tuning, &amode, &arate, &aoct, &on, &lead, &ladder }) addAndMakeVisible (c); auto& p = h.proc(); const std::pair<int, const char*> k[] = { { pStrum, "Strum" }, { pHuman, "Humanise" }, { pGlide, "Glide" } }; for (auto& q : k) addAndMakeVisible (knobs.add (new Knob (h, q.first, q.second))); const std::pair<int, const char*> a[] = { { pArGate, "Gate" }, { pArSwing, "Swing" }, { pArRatchet, "Ratchet" } }; for (auto& q : a) addAndMakeVisible (aknobs.add (new Knob (h, q.first, q.second)));
        auto set = [this] (int k2, int s, int z) { host.proc().setChordSettings (k2, s, z); host.changed(); };
        key.show = [&p] { return String (noteName (p.meta.key, keyUsesFlats (p.meta.key, p.meta.scale))); }; key.nudge = [&p, set] (int d) { set ((p.meta.key + d + 12) % 12, p.meta.scale, p.meta.size); }; key.open = [this, set] { list (key, 12, [] (int i) { return String (noteName (i, i != 6)); }, [this, set] (int i) { set (i, host.proc().meta.scale, host.proc().meta.size); }); };
        scale.show = [&p] { return String (scaleNames[p.meta.scale]); }; scale.nudge = [&p, set] (int d) { set (p.meta.key, (p.meta.scale + d + kScales) % kScales, p.meta.size); }; scale.open = [this, set] { list (scale, kScales, [] (int i) { return String (scaleNames[i]); }, [this, set] (int i) { set (host.proc().meta.key, i, host.proc().meta.size); }); };
        size.show = [&p] { return String (sizeNames[p.meta.size]); }; size.nudge = [&p, set] (int d) { set (p.meta.key, p.meta.scale, (p.meta.size + d + kSizes) % kSizes); }; size.open = [this, set] { list (size, kSizes, [] (int i) { return String (sizeNames[i]); }, [this, set] (int i) { set (host.proc().meta.key, host.proc().meta.scale, i); }); };
    }
    void list (Component& at, int n, std::function<String (int)> name, std::function<void (int)> done) { PopupMenu m; for (int i = 0; i < n; ++i) m.addItem (i + 1, name (i)); Component::SafePointer<ChordsPage> self (this); m.showMenuAsync (PopupMenu::Options().withTargetComponent (at).withParentComponent (editorOf (this)), [self, done] (int c) { if (self != nullptr && c > 0) done (c - 1); }); }
    void refresh() override { for (Component* c : std::initializer_list<Component*> { &key, &scale, &size, &map, &arpHead }) c->repaint(); }
    PaintCache cache; void paint (Graphics& g) override { cache.draw (g, *this, [this] (Graphics& q) { art (q); }); }
    void art (Graphics& g) { const float w = (float) getWidth(); plate (g, Rectangle<float> (0, 30, lw, th - 30).reduced (1)); plate (g, Rectangle<float> (w - 104, 30, 104, th - 30).reduced (1)); plate (g, Rectangle<float> (0, th + 38, w, (float) getHeight() - th - 38).reduced (1)); }
    void resized() override
    {
        head.setBounds (0, 0, 320, 26); auto l = Rectangle<int> (0, 30, lw, th - 30).reduced (14, 9); auto t = l.removeFromTop (26); on.setBounds (t.removeFromLeft (170)); lead.setBounds (t); l.removeFromTop (6); Component* m[8] = { &key, &scale, &size, &voicing, &inv, &order, &vmode, &tuning }; const int mh2 = l.getHeight() / 4; for (int i = 0; i < 8; ++i) m[i]->setBounds (l.getX() + (i % 2) * (l.getWidth() / 2 + 4), l.getY() + (i / 2) * mh2, l.getWidth() / 2 - 4, 43);
        auto k = Rectangle<int> (getWidth() - 104, 30, 104, th - 30).reduced (8, 6); for (auto* q : knobs) q->setBounds (k.removeFromTop ((th - 42) / 3).withSizeKeepingCentre (80, 78)); map.setBounds (lw + 8, 30, getWidth() - lw - 120, th - 30);
        arpHead.setBounds (0, th + 8, 320, 26); auto a = Rectangle<int> (0, th + 38, getWidth(), getHeight() - th - 38).reduced (14, 10); auto s = a.removeFromLeft (150); const int sh = s.getHeight() / 3; for (Component* c : std::initializer_list<Component*> { &amode, &arate, &aoct }) c->setBounds (s.removeFromTop (sh).withHeight (40)); a.removeFromLeft (14); for (auto* q : aknobs) q->setBounds (a.removeFromLeft (92).withSizeKeepingCentre (88, 92)); a.removeFromLeft (14); ladder.setBounds (a);
    }
};

// ---- Grains -----------------------------------------------------------------------------------------------------
struct Wave : Component, Ticker, FileDragAndDropTarget, ModTarget
{
    Host& host; int slot; uint32 rev = 0; float pos = -1; bool hover = false, dragging = false; Rectangle<int> name, root; struct Mark { float x, y, a; }; std::vector<Mark> marks; float rate = 0; Random rnd; float r0 = 0;
    Wave (Host& h, int s) : host (h), slot (s) { host.addTicker (this); setTitle (s ? "Sample B" : "Sample A"); } ~Wave() override { host.removeTicker (this); }
    int pp() const { return slot ? pGrainPosB : pGrainPosA; } int modParam() const override { return pp(); } Colour c() const { return slot ? col::teal : col::lime; }
    void tick() override
    {
        if (! isShowing()) return; auto& p = host.proc(); const float x = p.engine.shown[pp()].load(), m = p.engine.shown[pGrainMorph].load(), share = slot ? m : 1 - m; rate += p.engine.grainRate.load() / 30.0f * share; const float spray = p.engine.shown[pGrainSpray].load() * 0.5f; bool any = ! marks.empty();
        while (rate >= 1) { rate -= 1; if (marks.size() < 60) { float q = x + (rnd.nextFloat() * 2 - 1) * spray; q -= std::floor (q); marks.push_back ({ q, rnd.nextFloat(), 1 }); any = true; } } if (rate > 1) rate = 0; for (auto& k : marks) k.a -= 0.10f; marks.erase (std::remove_if (marks.begin(), marks.end(), [] (const Mark& k) { return k.a <= 0; }), marks.end());
        if (any || rev != p.revision.load() || std::abs (x - pos) > 0.001f || host.dragSource() != 0) { rev = p.revision.load(); pos = x; repaint(); }
    }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (14, 10).withTrimmedTop (30).withTrimmedBottom (2); }
    void paint (Graphics& g) override
    {
        well (g, getLocalBounds().toFloat().reduced (1), 8); auto& p = host.proc(); const auto* s = p.sample (slot); const auto a = area(); g.setColour (c()); g.fillRoundedRectangle (12, 11, 21, 21, 4.5f); g.setColour (col::rim); g.setFont (text (14)); g.drawText (slot ? "B" : "A", 12, 11, 21, 21, Justification::centred, false);
        g.setColour (col::lit); g.setFont (text (13.5f)); g.drawFittedText (s ? String (s->name) : String ("Drop audio here"), name.withTrimmedRight (20), Justification::centredLeft, 1, 0.8f); chevron (g, { (float) name.getRight() - 9, (float) name.getCentreY() }, 0, 1, col::dim, 4); if (s) { g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (root.toFloat(), 4); g.setColour (col::lit); g.setFont (text (12.5f)); g.drawText ("Root " + rootText (s->root), root, Justification::centred, false); }
        if (s) { const int n = (int) (a.getWidth() / 2.5f); for (int i = 0; i < n; ++i) { const float h = jmax (1.0f, s->peaks[(size_t) (i * 511 / n)] * a.getHeight() * 0.48f), x = (float) i / (float) n, d = std::abs (x - pos); const float near = std::exp (-d * d * 90); g.setColour (mix (c().withAlpha (0.42f), Colours::white.withAlpha (0.95f), near * 0.55f)); g.fillRect (a.getX() + (float) i * 2.5f, a.getCentreY() - h, 1.5f, h * 2); } }
        for (const auto& m : marks) { const float w = p.value (pGrainSize) * 0.05f + 3; const Rectangle<float> k (a.getX() + m.x * a.getWidth() - w / 2, a.getY() + m.y * (a.getHeight() - 5), w, 2.4f); g.setColour (col::magenta.withAlpha (m.a * 0.25f)); g.fillRoundedRectangle (k.expanded (2.5f), 3); g.setColour (Colour (0xffffb0e4).withAlpha (m.a)); g.fillRoundedRectangle (k, 1.2f); }
        g.setColour (host.dragSource() ? col::mod : Colours::white); const float px = a.getX() + pos * a.getWidth(); g.drawLine (px, a.getY(), px, a.getBottom(), 1.2f); g.fillEllipse (px - 4.5f, a.getBottom() - 4.5f, 9, 9); if (hover) { g.setColour (c()); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2), 7, 2); }
    }
    void resized() override { name = { 42, 9, getWidth() - 312, 25 }; root = { getWidth() - 162, 9, 150, 25 }; }
    void mouseMove (const MouseEvent& e) override { if (root.contains (e.getPosition())) host.readout ("Root note", "Drag to retune, double-click for the detected pitch"); else if (name.contains (e.getPosition())) host.readout ("Sample", "Click to change"); else host.readout (slot ? "Position B" : "Position A", valueText (pp(), host.proc().norm (pp()))); }
    void mouseExit (const MouseEvent&) override { host.readout ({}, {}); }
    void mouseDown (const MouseEvent& e) override { auto& p = host.proc(); if (name.contains (e.getPosition())) { menu(); return; } if (root.contains (e.getPosition())) { if (auto* s = p.sample (slot)) { p.checkpoint(); r0 = hzToMidi (s->root); } return; } r0 = 0; p.checkpoint(); p.param (pp()).beginChangeGesture(); dragging = true; mouseDrag (e); }
    void mouseDrag (const MouseEvent& e) override { auto& p = host.proc(); if (dragging) { const auto a = area(); p.setNorm (pp(), jlimit (0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth())); host.readout (slot ? "Position B" : "Position A", valueText (pp(), p.norm (pp()))); } else if (r0 > 0 && std::abs (e.getDistanceFromDragStartY()) > 2) { const float m = jlimit (12.0f, 120.0f, e.mods.isShiftDown() ? r0 - (float) e.getDistanceFromDragStartY() * 0.01f : std::round (r0 - (float) e.getDistanceFromDragStartY() / 8.0f)); p.retune (slot, midiToHz (m)); } }
    void mouseUp (const MouseEvent&) override { if (dragging) host.proc().param (pp()).endChangeGesture(); dragging = false; r0 = 0; }
    void mouseDoubleClick (const MouseEvent& e) override { if (root.contains (e.getPosition())) host.proc().retune (slot, 0); }
    void menu() { PopupMenu m; m.addItem (1, "Choose a file"); m.addSectionHeader ("Built-in"); for (int i = 0; i < kFactorySamples; ++i) m.addItem (10 + i, factorySampleNames[i], true, host.proc().meta.samples[(size_t) slot].factory == i); Component::SafePointer<Wave> self (this); m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (name)).withParentComponent (editorOf (this)), [self] (int c) { if (self == nullptr || c == 0) return; if (c == 1) chooseFile (self->host, self->slot); else self->host.proc().useFactorySample (self->slot, c - 10); self->host.changed(); }); }
    bool isInterestedInFileDrag (const StringArray& f) override { return f.size() == 1; } void fileDragEnter (const StringArray&, int, int) override { hover = true; repaint(); } void fileDragExit (const StringArray&) override { hover = false; repaint(); }
    void filesDropped (const StringArray& f, int, int) override { hover = false; String err; if (host.proc().loadSample (slot, File (f[0]), err)) { const auto* s = host.proc().sample (slot); host.readout ("Loaded", s->confidence < 0.25f ? "No clear pitch: plays from C3" : "Detected " + rootText (s->root)); } else host.readout ("Sample not loaded", err); host.changed(); repaint(); }
};

struct WindowGraph : Component, Ticker      // the grain's fade shape, at its real length against 600 ms
{
    Host& host; float key = -1; WindowGraph (Host& h) : host (h) { host.addTicker (this); setInterceptsMouseClicks (false, false); } ~WindowGraph() override { host.removeTicker (this); } void tick() override { if (! isShowing()) return; const float k = host.proc().value (pGrainWindow) * 1000 + host.proc().engine.shown[pGrainSize].load() * 100; if (std::abs (k - key) > 0.2f) { key = k; repaint(); } }
    void paint (Graphics& g) override { well (g, getLocalBounds().toFloat().reduced (1), 5, 1.8f); const auto a = getLocalBounds().toFloat().reduced (10, 9); const int s = (int) host.proc().value (pGrainWindow); const float ln = params()[pGrainSize].denorm (host.proc().engine.shown[pGrainSize].load()) / 600; Path q; for (int i = 0; i <= 80; ++i) { const float x = (float) i / 80; float w; switch (s) { case 1: w = jmin (1.0f, x * 40) * (1 - x) * (1 - x) * (1 - x); break; case 2: w = jmin (1.0f, (1 - x) * 40) * x * x * x; break; case 3: w = jmin (1.0f, jmin (x, 1 - x) * 12) * 0.8f; break; default: w = 4 * x * (1 - x); w *= 2 - w; } const Point<float> k (a.getX() + x * ln * a.getWidth(), a.getBottom() - w * a.getHeight() * 0.95f); i ? q.lineTo (k) : q.startNewSubPath (k); } Path f = q; f.closeSubPath(); fillUnder (g, f, col::lime, a.getY(), a.getBottom(), 0.4f); glow (g, q, col::lime, 1.4f, 0.8f); g.setColour (col::dim); g.setFont (text (11)); g.drawText ("600 ms", a, Justification::topRight, false); }
};
struct GrainsPage : Page
{
    Host& host; Header head; MuteSolo ms; Wave a, b; Fader morph; OwnedArray<Knob> knobs; Stepper window; Toggle sync; WindowGraph shape; Click capA, capB;
    GrainsPage (Host& h) : host (h), head (h, MdGrains, "Grains"), ms (h, 5), a (h, 0), b (h, 1), morph (h, pGrainMorph, col::violet), window (h, pGrainWindow, "Grain shape"), sync (h, pGrainSync, "Sync density"), shape (h), capA (h, "Capture into A", "Resamples what PRISM just played, up to 8 s"), capB (h, "Capture into B", "Resamples what PRISM just played, up to 8 s")
    {
        for (Component* c : std::initializer_list<Component*> { &head, &ms, &a, &b, &morph, &window, &sync, &shape, &capA, &capB }) addAndMakeVisible (c); for (int s = 0; s < 2; ++s) { auto& c = s ? capB : capA; c.draw = [] (Graphics& g, Rectangle<float> r, bool o) { keycap (g, r.reduced (0.8f), Key::Dark, o); led (g, { r.getX() + 14, r.getCentreY() }, col::coral, o ? 1.0f : 0.7f, 3.2f); g.setColour (col::lit); g.setFont (text (12.5f)); g.drawText ("Capture", r.withTrimmedLeft (25), Justification::centredLeft, false); }; c.onClick = [this, s] { String err; const bool ok = host.proc().captureOutput (s, err); host.changed(); host.readout (ok ? "Captured" : "Nothing captured", ok ? String (host.proc().sample (s)->name) + " in " + (s ? "B" : "A") : err); }; }
        const std::pair<int, const char*> k[] = { { pGrainSize, "Size" }, { pGrainDensity, "Density" }, { pGrainSpray, "Spray" }, { pGrainScan, "Scan" }, { pGrainPitch, "Pitch spread" }, { pGrainOctave, "Octave grains" }, { pGrainReverse, "Reverse" }, { pGrainWidth, "Width" }, { pGrainColour, "Colour" }, { pGrainAttack, "Attack" }, { pGrainRelease, "Release" }, { pGrainLevel, "Level" } }; for (auto& q : k) addAndMakeVisible (knobs.add (new Knob (h, q.first, q.second)));
    }
    void refresh() override { a.repaint(); b.repaint(); ms.repaint(); for (auto* k : knobs) k->repaint(); }
    void resized() override { head.setBounds (0, 0, 300, 26); ms.setBounds (308, 0, 64, 26); const int w = getWidth() / 2 - 5; a.setBounds (0, 32, w, 236); b.setBounds (getWidth() - w, 32, w, 236); capA.setBounds (w - 262, 41, 92, 25); capB.setBounds (getWidth() - 262, 41, 92, 25); morph.setBounds (getWidth() / 2 - 330, 294, 660, 24); auto r = Rectangle<int> (0, 334, getWidth(), getHeight() - 334).reduced (12, 10); auto s = r.removeFromRight (196); auto t = s.removeFromTop (43); window.setBounds (t); s.removeFromTop (4); sync.setBounds (s.removeFromBottom (22)); shape.setBounds (s.withTrimmedBottom (2)); r.removeFromRight (12); const int kw = r.getWidth() / knobs.size(); for (auto* k : knobs) k->setBounds (r.removeFromLeft (kw).withSizeKeepingCentre (kw - 4, 96)); }
    PaintCache cache; void paint (Graphics& g) override { cache.draw (g, *this, [this] (Graphics& q) { art (q); }); }
    void art (Graphics& g) { plate (g, Rectangle<float> (0, 334, (float) getWidth(), (float) getHeight() - 334).reduced (1)); const auto m = morph.getBounds().toFloat(); bracket (g, m.getX(), m.getRight(), m.getY() - 11, "Grain Morph"); g.setFont (text (16)); g.setColour (col::ink); g.drawText ("A", m.withX (m.getX() - 40).withWidth (28), Justification::centredRight, false); g.drawText ("B", m.withX (m.getRight() + 12).withWidth (28), Justification::centredLeft, false); }
};

// ---- Matter -----------------------------------------------------------------------------------------------------
struct PartialPlot : Component, Ticker
{
    Host& host; std::array<float, 12> key {}; PartialPlot (Host& h) : host (h) { host.addTicker (this); setBufferedToImage (true); setInterceptsMouseClicks (false, false); } ~PartialPlot() override { host.removeTicker (this); }
    void tick() override { if (! isShowing()) return; auto& e = host.proc().engine; std::array<float, 12> k {}; int n = 0; for (int i : { pMatX, pMatY, pMatZ, pMat0, pMat1, pMat2, pMat3, pMatStretch, pMatDecay }) k[(size_t) n++] = e.shown[i].load(); if (k != key) { key = k; repaint(); } }
    void paint (Graphics& g) override
    {
        well (g, getLocalBounds().toFloat().reduced (1), 8); auto& p = host.proc(); auto& e = p.engine; const int c[4] = { (int) p.value (pMat0), (int) p.value (pMat1), (int) p.value (pMat2), (int) p.value (pMat3) }; MatterBlend m; const auto& d = params(); blendMatter (c, e.shown[pMatX].load(), e.shown[pMatY].load(), e.shown[pMatZ].load(), d[pMatStretch].denorm (e.shown[pMatStretch].load()), d[pMatDecay].denorm (e.shown[pMatDecay].load()), m);
        g.setColour (col::lit); g.setFont (text (13)); g.drawText ("Partials", 16, 9, 100, 18, Justification::centredLeft, false); g.setColour (col::dim); g.setFont (text (12)); g.drawText ("Height is level, tail is decay", getWidth() - 216, 9, 200, 18, Justification::centredRight, false); auto a = getLocalBounds().toFloat().reduced (20, 10).withTrimmedTop (24).withTrimmedBottom (18);
        for (int o = 0; o <= 5; ++o) { const float x = a.getX() + (float) o / 5.4f * a.getWidth(); g.setColour (Colours::white.withAlpha (0.09f)); g.fillRect (x, a.getY(), 0.8f, a.getHeight()); g.setColour (col::dim); g.setFont (text (11)); g.drawText (String (1 << o) + "x", Rectangle<float> (x - 20, a.getBottom() + 4, 40, 14), Justification::centred, false); }
        for (int k = 0; k < kModes; ++k) { const float x = std::log2 (m.ratio[k]) / 5.4f, h = jlimit (0.02f, 1.0f, (20 * std::log10 (m.gain[k] + 1.0e-5f) + 48) / 48), t = 5 + 46 * jlimit (0.0f, 1.0f, (std::log2 (m.t60[k]) + 4) / 7); if (x > 1 || x < -0.02f) continue; const float px = a.getX() + x * a.getWidth(), y = a.getBottom() - h * a.getHeight(); const Colour q = ramp (0.05f + x * 0.95f); Path f; f.startNewSubPath (px, a.getBottom()); f.lineTo (px, y); f.quadraticTo (px + t * 0.25f, a.getBottom() - h * a.getHeight() * 0.18f, px + t, a.getBottom()); f.closeSubPath(); g.setGradientFill (ColourGradient (q.withAlpha (0.45f), px, 0, q.withAlpha (0.0f), px + t, 0, false)); g.fillPath (f); Path l; l.startNewSubPath (px, a.getBottom()); l.lineTo (px, y); glow (g, l, q, 1.8f); g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (3.4f, 3.4f).withCentre ({ px, y })); }
    }
};
struct MatterPage : Page
{
    Host& host; Header head; Stage stage; OwnedArray<Stepper> corners; OwnedArray<Knob> knobs; PartialPlot plot;
    MatterPage (Host& h, Spectrum& s) : host (h), head (h, MdMatter, "Matter"), stage (h, s, true), plot (h)
    {
        addAndMakeVisible (stage); addAndMakeVisible (head); addAndMakeVisible (plot); static const char* const n[4] = { "Top left", "Top right", "Bottom left", "Bottom right" }; for (int c = 0; c < 4; ++c) addAndMakeVisible (corners.add (new Stepper (h, pMat0 + c, n[c])));
        const std::pair<int, const char*> k[] = { { pMatX, "Pad X" }, { pMatY, "Pad Y" }, { pMatZ, "Overtones" }, { pMatStrike, "Hardness" }, { pMatFeed, "Layer feed" }, { pMatDecay, "Decay" }, { pMatStretch, "Stretch" }, { pMatWidth, "Width" }, { pMatLevel, "Level" } }; for (auto& q : k) addAndMakeVisible (knobs.add (new Knob (h, q.first, q.second)));
    }
    static constexpr int lw = 520; void resized() override { head.setBounds (0, 0, 300, 26); stage.setBounds (3, 33, lw - 6, getHeight() - 36); auto r = getLocalBounds().withTrimmedLeft (lw + 10); auto c = r.removeFromTop (46); const int cw = c.getWidth() / 4; for (auto* s : corners) s->setBounds (c.removeFromLeft (cw).reduced (4, 1)); r.removeFromTop (10); auto k = r.removeFromBottom (124).reduced (10, 10); r.removeFromBottom (8); plot.setBounds (r); const int kw = k.getWidth() / knobs.size(); for (auto* q : knobs) q->setBounds (k.removeFromLeft (kw).withSizeKeepingCentre (kw - 2, 94)); }
    PaintCache cache; void paint (Graphics& g) override { cache.draw (g, *this, [this] (Graphics& q) { art (q); }); }
    void art (Graphics& g) { well (g, stage.getBounds().toFloat().expanded (2), 7); plate (g, Rectangle<float> (lw + 10, (float) getHeight() - 124, (float) getWidth() - lw - 10, 124).reduced (1)); }
};

// ---- Effects ----------------------------------------------------------------------------------------------------
struct FxUnit : Component
{
    Host& host; int fx; Header head; FxScope scope; OwnedArray<Component> items; std::function<void (FxUnit*, const MouseEvent&, int)> move;
    FxUnit (Host& h, Spectrum& s, int f) : host (h), fx (f), head (h, fxModule[f], moduleNames[fxModule[f]], fxOnParam[f]), scope (h, s, f)
    {
        addAndMakeVisible (head); addAndMakeVisible (scope); auto K = [&] (int i, const char* n) { items.add (new Knob (h, i, n)); }; auto T = [&] (int i, const char* n) { items.add (new Toggle (h, i, n)); }; auto S = [&] (int i, const char* n) { items.add (new Stepper (h, i, n)); };
        switch (f)
        {
            case 0: K (pShSize, "Size"); K (pShDecay, "Decay"); K (pShShimmer, "Shimmer"); K (pShTone, "Tone"); K (pShPre, "Predelay"); K (pShWidth, "Width"); K (pShMix, "Mix"); S (pShInterval, "Interval"); T (pShFreeze, "Freeze"); break; case 1: K (pOtDepth, "Depth"); K (pOtTime, "Time"); K (pOtGain, "Output"); K (pOtLow, "Low"); K (pOtMid, "Mid"); K (pOtHigh, "High"); break;
            case 2: K (pSdTime, "Time"); K (pSdFeedback, "Feedback"); K (pSdSpread, "Spread"); K (pSdSmear, "Smear"); K (pSdMix, "Mix"); T (pSdSync, "Sync"); T (pSdFreeze, "Freeze"); break; case 3: K (pStDrive, "Drive"); K (pStHarm, "Even harm."); K (pStTone, "Tone"); K (pStMix, "Mix"); break;
            case 4: K (pChRate, "Rate"); K (pChDepth, "Depth"); K (pChWidth, "Width"); K (pChMix, "Mix"); break; case 5: K (pEqLow, "Low"); K (pEqMid, "Mid"); K (pEqHigh, "High"); K (pEqLowF, "Low freq."); K (pEqMidF, "Mid freq."); K (pEqHighF, "High freq."); break;
            case 6: K (pGlChance, "Chance"); K (pGlReverse, "Reverse"); K (pGlPitch, "Pitch jumps"); K (pGlMix, "Mix"); S (pGlRate, "Slice"); break; default: K (pCrBits, "Bits"); K (pCrRate, "Rate"); K (pCrTone, "Tone"); K (pCrMix, "Mix");
        }
        for (auto* c : items) addAndMakeVisible (c); setMouseCursor (MouseCursor::DraggingHandCursor);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (2); head.setBounds (r.removeFromTop (26)); r.removeFromTop (6); int nk = 0, no = 0; for (auto* c : items) dynamic_cast<Knob*> (c) ? ++nk : ++no; const bool two = nk > 4 || no > 0; auto k = r.removeFromBottom (two ? 126 : 76); r.removeFromBottom (4); scope.setBounds (r); if (! two) { const int w = k.getWidth() / nk; for (auto* c : items) c->setBounds (k.removeFromLeft (w).withSizeKeepingCentre (74, 74)); return; }
        const int cols = nk == 6 ? 3 : 4, w = k.getWidth() / cols; int i = 0, j = 0; for (auto* c : items) { if (dynamic_cast<Knob*> (c)) { c->setBounds (k.getX() + (i % cols) * w, k.getY() + (i / cols) * 63, w, 62); ++i; } } const int x = k.getX() + (nk % cols) * w, sp = (cols - nk % cols) * w; for (auto* c : items) if (! dynamic_cast<Knob*> (c)) { const bool st = dynamic_cast<Stepper*> (c) != nullptr; const int half = no == 2 ? 31 : 62; c->setBounds (nk == 4 ? Rectangle<int> (k.getX() + 4, k.getY() + 68, st ? 130 : 90, 40) : st ? Rectangle<int> (x + 2, k.getY() + 62 + j * half, sp - 6, 38) : Rectangle<int> (x, k.getY() + 65 + j * half + (no == 2 && fx == 0 ? 8 : 0), sp + 2, 22)); ++j; }
    }
    void paint (Graphics& g) override { auto r = getLocalBounds().toFloat().reduced (1); if (! head.isOn()) { g.setColour (col::shade.withAlpha (0.14f)); g.fillRoundedRectangle (r, 8); } g.setColour (col::shade.withAlpha (0.55f)); g.fillRect (r.getX() + 4, r.getBottom() - 1, r.getWidth() - 8, 0.9f); }
    void mouseEnter (const MouseEvent&) override { host.readout (moduleNames[fxModule[fx]], "Drag the panel to change the order"); } void mouseExit (const MouseEvent&) override { host.readout ({}, {}); }
    void mouseDown (const MouseEvent& e) override { if (move) move (this, e, 0); } void mouseDrag (const MouseEvent& e) override { if (move) move (this, e, 1); } void mouseUp (const MouseEvent& e) override { if (move) move (this, e, 2); }
};
struct FxPage : Page
{
    Host& host; OwnedArray<FxUnit> units; Point<int> grab; FxUnit* held = nullptr; static constexpr int cols = 4;
    FxPage (Host& h, Spectrum& s) : host (h)
    {
        for (int f = 0; f < kFx; ++f)
        {
            auto* u = units.add (new FxUnit (h, s, f)); addAndMakeVisible (u); u->move = [this] (FxUnit* q, const MouseEvent& e, int phase)
            {
                auto& o = host.proc().meta.fxOrder; if (phase == 0) { held = q; grab = e.getPosition(); q->toFront (false); } else if (phase == 2) { held = nullptr; place (true); }
                else if (held && e.getDistanceFromDragStart() > 4) { const auto pt = e.getEventRelativeTo (this).getPosition(); q->setTopLeftPosition (pt - grab); const auto c = q->getBounds().getCentre(); const int slot = jlimit (0, cols - 1, c.x * cols / getWidth()) + (c.y > getHeight() / 2 ? cols : 0); int cur = 0; for (int i = 0; i < kFx; ++i) if (o[(size_t) i] == q->fx) cur = i; if (slot != cur) { host.proc().checkpoint(); const int v = o[(size_t) cur], st = slot > cur ? 1 : -1; for (int i = cur; i != slot; i += st) o[(size_t) i] = o[(size_t) (i + st)]; o[(size_t) slot] = v; host.proc().syncShared(); place (true); } }
            };
        }
    }
    void place (bool animate) { const int w = getWidth() / cols, h = getHeight() / 2; for (int i = 0; i < kFx; ++i) { auto* u = units[host.proc().meta.fxOrder[(size_t) i]]; if (u == held) continue; const Rectangle<int> r ((i % cols) * w + (i % cols ? 6 : 0), (i / cols) * h + (i / cols ? 5 : 0), w - (i % cols ? 6 : 0) - (i % cols < cols - 1 ? 6 : 0), h - 5); if (animate) Desktop::getInstance().getAnimator().animateComponent (u, r, 1, 160, false, 1, 1); else u->setBounds (r); } repaint(); }
    void resized() override { place (false); } void refresh() override { if (held == nullptr) place (false); for (auto* u : units) u->repaint(); }
    void paint (Graphics& g) override { const float w = (float) getWidth() / cols, h = (float) getHeight() / 2; for (int i = 1; i < kFx; ++i) if (i % cols) chevron (g, { (float) (i % cols) * w, (float) (i / cols) * h + (i / cols ? 18.0f : 13.0f) }, 1, 0, col::faint, 3.4f); }
};

// ---- Modulation dock --------------------------------------------------------------------------------------------
inline bool bipolarSource (int s) { return lfoOf (s) >= 0 || s == SSeq1 || s == SSeq2 || s == SKey || s == SChaosX || s == SChaosY; }
struct SourceChip : Component, Ticker
{
    Host& host; int src; bool drag = false, over = false; float v = 0; std::function<bool()> selected; std::function<void()> pick; SourceChip (Host& h, int s) : host (h), src (s) { setTitle (srcNames[s]); setMouseCursor (MouseCursor::DraggingHandCursor); setBufferedToImage (true); host.addTicker (this); } ~SourceChip() override { host.removeTicker (this); }
    void tick() override { if (! isShowing()) return; const float x = host.proc().engine.sourceValue[src].load(); if (std::abs (x - v) > 0.012f) { v = x; repaint (0, getHeight() - 7, getWidth(), 7); } }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1); const bool s = selected && selected(); const Key k = s ? Key::Violet : Key::Dark; keycap (g, r, k, over, false, col::violet, 4.5f); g.setColour (s ? Colours::white : col::dim); for (int y = 0; y < 3; ++y) for (int x = 0; x < 2; ++x) g.fillEllipse (r.getX() + 7 + (float) x * 4, r.getCentreY() - 6.5f + (float) y * 4, 1.9f, 1.9f); g.setColour (s ? Colours::white : col::lit); g.setFont (text (12.3f)); g.drawFittedText (srcNames[src], r.withTrimmedLeft (19).withTrimmedBottom (3).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        const auto m = Rectangle<float> (r.getX() + 6, r.getBottom() - 5, r.getWidth() - 12, 1.7f); g.setColour (Colours::black.withAlpha (0.35f)); g.fillRect (m); const bool bi = bipolarSource (src); const float x0 = bi ? m.getCentreX() : m.getX(), x1 = bi ? m.getCentreX() + jlimit (-1.0f, 1.0f, v) * m.getWidth() * 0.5f : m.getX() + jlimit (0.0f, 1.0f, v) * m.getWidth(); g.setColour (s ? Colours::white : col::mod); g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (x0, x1), m.getY(), jmax (x0, x1) + 0.8f, m.getBottom()));
    }
    void mouseEnter (const MouseEvent&) override { over = true; host.readout (srcNames[src], "Drag onto a control to modulate it"); repaint(); } void mouseExit (const MouseEvent&) override { over = false; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent&) override { drag = false; if (pick) pick(); }
    void mouseDrag (const MouseEvent& e) override { if (! drag && e.getDistanceFromDragStart() > 4) { drag = true; host.beginModDrag (src, this); } if (drag) host.moveModDrag (e.getScreenPosition()); }
    void mouseUp (const MouseEvent& e) override { if (drag) host.endModDrag (e.getScreenPosition()); drag = false; }
};

struct SourceScope : Component, Ticker      // draws and edits the selected source
{
    Host& host; int src = SLfo1; std::array<float, 240> hist {}; int at = 0, last = -1; SourceScope (Host& h) : host (h) { host.addTicker (this); } ~SourceScope() override { host.removeTicker (this); }
    void pick (int s) { src = s; hist.fill (host.proc().engine.sourceValue[s].load()); at = 0; repaint(); } void tick() override { if (! isShowing()) return; hist[(size_t) at] = host.proc().engine.sourceValue[src].load(); at = (at + 1) % (int) hist.size(); repaint(); }
    static float shape (Processor& p, int l, int sh, float x) { const float ph = x - std::floor (x), t = x * 3, fr = t - std::floor (t); auto hs = [] (int c) { return fsin ((float) (c + 9) * 0.377f + 0.2f) * 0.9f; }; switch (sh) { case 0: return fsin (ph); case 1: return 1 - 4 * std::abs ((ph < 0.75f ? ph + 0.25f : ph - 0.75f) - 0.5f); case 2: return 1 - 2 * ph; case 3: return ph < 0.5f ? 1.0f : -1.0f; case 4: return hs ((int) t); case 6: { const float q = ph * kDrawn; const int k = (int) q % kDrawn; return lerp (p.meta.drawn[(size_t) l][(size_t) k], p.meta.drawn[(size_t) l][(size_t) ((k + 1) % kDrawn)], q - std::floor (q)); } default: { const float s = fr * fr * (3 - 2 * fr); return lerp (hs ((int) t), hs ((int) t + 1), s); } } }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (12, 12); }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); well (g, getLocalBounds().toFloat().reduced (1)); const auto a = area(); g.setColour (Colours::white.withAlpha (0.07f)); for (int i = 0; i <= 8; ++i) g.fillRect (a.getX() + (float) i * a.getWidth() / 8, a.getY(), 0.8f, a.getHeight()); g.setColour (Colours::white.withAlpha (0.16f)); g.fillRect (a.getX(), a.getCentreY(), a.getWidth(), 0.8f); const int l = lfoOf (src);
        if (l >= 0)
        {
            const int sh = (int) p.value (lfoP (l, 1)); const bool noise = sh == 4 || sh == 5; if (noise) { history (g, a, col::mod); return; } Path q; for (int i = 0; i <= 200; ++i) { const float x = (float) i / 200 * 0.9999f; const Point<float> k (a.getX() + x * a.getWidth(), a.getCentreY() - shape (p, l, sh, x) * a.getHeight() * 0.46f); i ? q.lineTo (k) : q.startNewSubPath (k); } Path f = q; f.lineTo (a.getRight(), a.getCentreY()); f.lineTo (a.getX(), a.getCentreY()); f.closeSubPath(); g.setColour (col::mod.withAlpha (0.10f)); g.fillPath (f); glow (g, q, col::mod, 1.7f); const float ph = p.engine.lfoPos[l].load(), x = a.getX() + ph * a.getWidth(); g.setColour (Colours::white.withAlpha (0.4f)); g.fillRect (x - 0.4f, a.getY(), 0.9f, a.getHeight()); g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (7, 7).withCentre ({ x, a.getCentreY() - shape (p, l, sh, ph * 0.9999f) * a.getHeight() * 0.46f })); g.setColour (col::dim); g.setFont (text (11.5f)); if (isMouseOver()) g.drawText ("Draw to make your own shape", a, Justification::bottomRight, false);
        }
        else if (src == SSeq1 || src == SSeq2) { const int s = src - SSeq1, n = (int) p.value (pSeq0 + s * 3), now = p.engine.seqPos[s].load(); const float w = a.getWidth() / kSeqSteps; for (int i = 0; i < kSeqSteps; ++i) { const float v = p.meta.seq[(size_t) s][(size_t) i], x = a.getX() + (float) i * w, h = v * a.getHeight() * 0.5f; const bool on = i < n; g.setColour (Colours::white.withAlpha (i == now && on ? 0.16f : on ? 0.055f : 0.02f)); g.fillRoundedRectangle (x + 1.5f, a.getY(), w - 3, a.getHeight(), 2.5f); const Colour c = on ? (i == now ? Colours::white : ramp (0.95f - std::abs (v) * 0.8f)) : col::line; g.setColour (c); g.fillRoundedRectangle (Rectangle<float>::leftTopRightBottom (x + 1.5f, a.getCentreY() - jmax (h, 1.2f), x + w - 1.5f, a.getCentreY() - jmin (h, -1.2f)), 2); } }
        else history (g, a, src >= SShimmer && src <= SSpace ? col::amber : col::mod);
    }
    void history (Graphics& g, Rectangle<float> a, Colour c) { const bool bi = bipolarSource (src); Path q; const int n = (int) hist.size(); for (int i = 0; i < n; ++i) { const float v = hist[(size_t) ((at + i) % n)], y = bi ? a.getCentreY() - jlimit (-1.0f, 1.0f, v) * a.getHeight() * 0.46f : a.getBottom() - jlimit (0.0f, 1.0f, v) * a.getHeight(); const Point<float> k (a.getX() + (float) i / (float) (n - 1) * a.getWidth(), y); i ? q.lineTo (k) : q.startNewSubPath (k); } glow (g, q, c, 1.6f); const auto e = q.getCurrentPosition(); g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (6, 6).withCentre (e)); static const char* const d[] = { "How hard the key is played", "Distance from C3", "MIDI controller 1", "Channel or polyphonic pressure", "A new random value for every note" }; String s; if (src >= SVelocity && src <= SRandom) s = d[src - SVelocity]; else if (src >= SShimmer && src <= SSpace) s = "The macro knob's position"; else if (src == SChaosX || src == SChaosY) s = "A Lorenz attractor: never repeats"; else if (src == SFollower) s = "The level of PRISM's own output"; else if (src == SNotePos) s = "Position within the chord, low to high"; else if (src == SSlide) s = "MPE slide, or MIDI controller 74"; g.setColour (col::dim); g.setFont (text (12.5f)); g.drawText (s, a.withHeight (16), Justification::centredLeft, false); }
    void edit (const MouseEvent& e)
    {
        const auto a = area(); auto& p = host.proc(); float v = jlimit (-1.0f, 1.0f, (a.getCentreY() - e.position.y) / (a.getHeight() * 0.46f)); if (std::abs (v) < 0.05f || e.mods.isPopupMenu()) v = 0; const float x = jlimit (0.0f, 0.9999f, (e.position.x - a.getX()) / a.getWidth());
        if (const int l = lfoOf (src); l >= 0) { const int k = (int) (x * kDrawn), from = last < 0 ? k : last; const float v0 = p.meta.drawn[(size_t) l][(size_t) from]; const int n = std::abs (k - from); for (int i = 0; i <= n; ++i) p.meta.drawn[(size_t) l][(size_t) (from + (k > from ? i : -i))] = n == 0 ? v : lerp (v0, v, (float) i / (float) n); last = k; p.syncShared(); host.readout ("LFO shape", String (roundToInt (v * 100)) + "%"); return; }
        if (src != SSeq1 && src != SSeq2) return; const int i = (int) (x * kSeqSteps); p.meta.seq[(size_t) (src - SSeq1)][(size_t) i] = v; p.syncShared(); host.readout ("Step " + String (i + 1), String (roundToInt (v * 100)) + "%");
    }
    void mouseDown (const MouseEvent& e) override { last = -1; auto& p = host.proc(); const int l = lfoOf (src); if (l < 0 && src != SSeq1 && src != SSeq2) return; p.checkpoint(); if (l >= 0) { const int sh = (int) p.value (lfoP (l, 1)); if (sh != 6) { for (int i = 0; i < kDrawn; ++i) p.meta.drawn[(size_t) l][(size_t) i] = shape (p, l, sh, (float) i / kDrawn); p.setValue (lfoP (l, 1), 6); } } edit (e); }
    void mouseDrag (const MouseEvent& e) override { edit (e); } void mouseUp (const MouseEvent&) override { last = -1; host.readout ({}, {}); }
};

struct RouteList : Component, Ticker
{
    Host& host; uint32 rev = 0; int row = -1; float start = 0; int scroll = 0, over = -1; RouteList (Host& h) : host (h) { host.addTicker (this); setTitle ("Modulation routes"); setBufferedToImage (true); } ~RouteList() override { host.removeTicker (this); }
    void tick() override { const uint32 r = host.proc().revision.load(); if (r != rev && isShowing()) { rev = r; repaint(); } }
    std::vector<int> used() const { std::vector<int> v; for (int i = 0; i < kRoutes; ++i) if (host.proc().meta.routes[(size_t) i].src != 0) v.push_back (i); return v; }
    static constexpr int rh = 24, top = 6; Rectangle<float> amountBox (float y) const { return { (float) getWidth() - 116, y + 7, 86, rh - 14 }; } Rectangle<float> viaBox (float y) const { return { (float) getWidth() - 232, y + 2, 72, rh - 4 }; }
    void paint (Graphics& g) override
    {
        well (g, getLocalBounds().toFloat().reduced (1)); g.reduceClipRegion (getLocalBounds().reduced (3, 5)); const auto u = used(); if (u.empty()) { g.setColour (col::dim); g.setFont (text (13.5f)); g.drawFittedText ("Drag a source onto any knob, fader, bar, waveform, or the pad.", getLocalBounds().reduced (40, 10), Justification::centred, 3, 1); return; }
        scroll = jlimit (0, jmax (0, (int) u.size() * rh - getHeight() + top * 2), scroll); for (size_t i = 0; i < u.size(); ++i)
        {
            const auto& r = host.proc().meta.routes[(size_t) u[i]]; const float y = (float) (top + (int) i * rh - scroll); if ((int) i == over) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRect (3.0f, y, (float) getWidth() - 6, (float) rh); } g.setColour (col::mod); g.setFont (text (12.5f)); g.drawFittedText (srcNames[r.src], Rectangle<float> (12, y, 76, rh).toNearestInt(), Justification::centredLeft, 1, 0.8f); g.setColour (col::lit); g.drawFittedText (fullName (r.dst), Rectangle<float> (92, y, (float) getWidth() - 330, rh).toNearestInt(), Justification::centredLeft, 1, 0.75f);
            const auto vb = viaBox (y); g.setColour (r.via ? col::lime : col::dim); g.setFont (text (11.5f)); g.drawFittedText (r.via ? "x " + String (srcNames[r.via]) : String ("Scale by"), vb.toNearestInt(), Justification::centredLeft, 1, 0.75f); const auto b = amountBox (y); g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (b, 3); const float c = b.getCentreX(), w = r.amt * b.getWidth() * 0.5f; g.setColour (r.amt < 0 ? col::coral : col::mod); g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (c, c + w), b.getY(), jmax (c, c + w) + 0.8f, b.getBottom())); g.setColour (col::lit); g.setFont (text (11.5f)); g.drawText (String (roundToInt (r.amt * 100)) + "%", b.withX (b.getX() - 44).withWidth (38), Justification::centredRight, false); const float x = (float) getWidth() - 17, cy = y + rh * 0.5f; g.setColour (col::dim); g.drawLine (x - 3.4f, cy - 3.4f, x + 3.4f, cy + 3.4f, 1.3f); g.drawLine (x - 3.4f, cy + 3.4f, x + 3.4f, cy - 3.4f, 1.3f);
        }
    }
    int at (int y) const { if (y < top) return -1; const int i = (y - top + scroll) / rh; return i >= 0 && i < (int) used().size() ? i : -1; }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.y); if (o != over) { over = o; repaint(); } if (o >= 0) { const float x = e.position.x; host.readout ("Route", x > getWidth() - 28 ? "Remove" : x > getWidth() - 120 ? "Drag to set the amount" : x > getWidth() - 236 && x < getWidth() - 158 ? "Click to scale it by a second source" : "Source and target"); } } void mouseExit (const MouseEvent&) override { over = -1; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        const int i = at (e.y); row = -1; if (i < 0) return; const int r = used()[(size_t) i]; auto& p = host.proc(); if (e.x > getWidth() - 28) { p.checkpoint(); p.meta.routes[(size_t) r] = {}; p.syncShared(); host.changed(); return; } if (e.x > getWidth() - 120) { p.checkpoint(); row = r; start = p.meta.routes[(size_t) r].amt; return; }
        if (viaBox (0).withHeight (1000).contains (e.position)) { PopupMenu m; m.addItem (1, "Not scaled", true, p.meta.routes[(size_t) r].via == 0); for (int s = 1; s < kSources; ++s) m.addItem (1 + s, srcNames[s], true, p.meta.routes[(size_t) r].via == s); Component::SafePointer<RouteList> self (this); m.showMenuAsync (PopupMenu::Options().withMousePosition().withParentComponent (editorOf (this)), [self, r] (int c) { if (self == nullptr || c == 0) return; auto& q = self->host.proc(); q.checkpoint(); q.meta.routes[(size_t) r].via = c - 1; q.syncShared(); self->repaint(); }); }
    }
    void mouseDrag (const MouseEvent& e) override { if (row < 0) return; auto& p = host.proc(); float v = jlimit (-1.0f, 1.0f, start + (float) e.getDistanceFromDragStartX() / 43.0f * (e.mods.isShiftDown() ? 0.2f : 1.0f)); if (std::abs (v) < 0.012f) v = 0; p.meta.routes[(size_t) row].amt = v; p.syncShared(); }
    void mouseDoubleClick (const MouseEvent&) override { if (row >= 0) { host.proc().meta.routes[(size_t) row].amt = 0.25f; host.proc().syncShared(); } } void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { scroll -= roundToInt (w.deltaY * 90); repaint(); }
};

struct ModDock : Component
{
    Host& host; Header head; OwnedArray<SourceChip> chips; SourceScope scope; std::unique_ptr<EnvGraph> env; OwnedArray<Component> edits; RouteList routes; int sel = SLfo1; static constexpr int rw = 440, cw = 388;
    ModDock (Host& h) : host (h), head (h, MdModulation, "Modulation"), scope (h), routes (h)
    {
        addAndMakeVisible (head); addAndMakeVisible (scope); addAndMakeVisible (routes); static const int order[kSources - 1] = { SLfo1, SLfo2, SLfo3, SLfo4, SEnv1, SEnv2, SEnv3, SRandom, SSeq1, SSeq2, SChaosX, SChaosY, SVelocity, SKey, SNotePos, SFollower, SWheel, SPressure, SSlide, SShimmer, SSugar, SGlass, SSpace }; for (int s : order) { auto* c = chips.add (new SourceChip (h, s)); c->selected = [this, s] { return sel == s; }; c->pick = [this, s] { select (s); }; addAndMakeVisible (c); } select (SLfo1);
    }
    void select (int s)
    {
        sel = s; scope.pick (s); edits.clear(); env = nullptr; auto K = [&] (int i, const char* n) { edits.add (new Knob (host, i, n)); }; auto S = [&] (int i, const char* n) { edits.add (new Stepper (host, i, n)); }; auto T = [&] (int i, const char* n) { edits.add (new Toggle (host, i, n)); };
        if (const int l = lfoOf (s); l >= 0) { K (lfoP (l, 0), "Rate"); K (lfoP (l, 4), "Fade in"); K (lfoP (l, 5), "Phase"); S (lfoP (l, 1), "Shape"); T (lfoP (l, 2), "Sync"); T (lfoP (l, 3), "Retrigger"); } else if (const int q = envOf (s); q >= 0) { K (envP (q, 0), "Attack"); K (envP (q, 1), "Decay"); K (envP (q, 2), "Sustain"); K (envP (q, 3), "Release"); env = std::make_unique<EnvGraph> (host, envP (q, 0), envP (q, 1), envP (q, 2), envP (q, 3), col::mod); env->live = [this, s] { return host.proc().engine.sourceValue[s].load(); }; addAndMakeVisible (*env); } else if (s == SSeq1 || s == SSeq2) { const int b = pSeq0 + (s - SSeq1) * 3; K (b + 2, "Glide"); S (b, "Length"); S (b + 1, "Rate"); } else if (s == SChaosX || s == SChaosY) K (pChaosRate, "Rate");
        scope.setVisible (env == nullptr); for (auto* c : edits) addAndMakeVisible (c); for (auto* c : chips) c->repaint(); resized();
    }
    PaintCache cache; void paint (Graphics& g) override { cache.draw (g, *this, [this] (Graphics& q) { plate (q, getLocalBounds().toFloat().withTrimmedTop (30).reduced (1)); }); g.setColour (col::ink); g.setFont (text (13.5f)); int n = 0; for (auto& r : host.proc().meta.routes) n += r.src != 0; g.drawText ("Routes", getWidth() - rw, 0, 100, 26, Justification::centredLeft, false); g.setColour (col::soft); g.drawText (String (n) + " of " + String (kRoutes), getWidth() - 112, 0, 100, 26, Justification::centredRight, false); }
    void resized() override
    {
        head.setBounds (0, 0, 320, 26); auto r = getLocalBounds().withTrimmedTop (30).reduced (12, 11); routes.setBounds (r.removeFromRight (rw - 12)); r.removeFromRight (12); auto l = r.removeFromLeft (cw); const int ch = l.getHeight() / 6; for (int i = 0; i < chips.size(); ++i) chips[i]->setBounds (l.getX() + (i % 4) * cw / 4, l.getY() + (i / 4) * ch, cw / 4 - 3, jmin (30, ch - 2)); r.removeFromLeft (10);
        auto e = edits.isEmpty() ? Rectangle<int>() : r.removeFromBottom (76); if (! edits.isEmpty()) r.removeFromBottom (6); scope.setBounds (r); if (env) env->setBounds (r); int x = e.getX(); int tg = 0; for (auto* c : edits) { if (dynamic_cast<Knob*> (c)) { c->setBounds (x, e.getY(), 66, 76); x += 68; } else if (dynamic_cast<Stepper*> (c)) { c->setBounds (x + 4, e.getY() + 14, 98, 43); x += 108; } else { c->setBounds (x + 2, e.getY() + 14 + tg++ * 26, e.getRight() - x - 2, 22); } }
    }
};

struct Strip : Component, Ticker      // the output, always in sight
{
    Host& host; Spectrum& spec; Strip (Host& h, Spectrum& s) : host (h), spec (s) { host.addTicker (this); setInterceptsMouseClicks (false, false); } ~Strip() override { host.removeTicker (this); } void tick() override { if (isShowing()) repaint(); }
    void paint (Graphics& g) override { well (g, getLocalBounds().toFloat().reduced (1), 5, 1.8f); const auto a = getLocalBounds().toFloat().reduced (8, 5); const float w = a.getWidth() / Spectrum::Bands; for (int b = 0; b < Spectrum::Bands; ++b) { const float v = spec.band[(size_t) b]; g.setColour (ramp (0.02f + v * 1.05f).withAlpha (0.35f + 0.65f * v)); const float h = 1.2f + v * (a.getHeight() - 1.2f); g.fillRect (a.getX() + (float) b * w + 0.5f, a.getBottom() - h, w - 1.2f, h); } }
};

struct DesignView : Component
{
    Host& host; OwnedArray<Click> tabs; OwnedArray<Page> pages; Strip strip; DicePanel dice; ModDock dock; int page = 0; static constexpr int n = 6;
    DesignView (Host& h, Spectrum& s) : host (h), strip (h, s), dice (h, true), dock (h)
    {
        pages.add (new LayersPage (h)); pages.add (new FilterPage (h, s)); pages.add (new ChordsPage (h)); pages.add (new GrainsPage (h)); pages.add (new MatterPage (h, s)); pages.add (new FxPage (h, s)); static const char* const names[n] = { "Layers", "Filter", "Chords", "Grains", "Matter", "Effects" };
        for (int i = 0; i < n; ++i) { auto* t = tabs.add (new Click (h)); t->setTitle (names[i]); t->onClick = [this, i] { show (i); }; t->draw = wordKey (names[i], [this, i] { return page == i ? Key::Violet : Key::Dark; }, 13.5f); addAndMakeVisible (t); addChildComponent (pages[i]); }
        addAndMakeVisible (strip); addAndMakeVisible (dice); addAndMakeVisible (dock); show (0); setInterceptsMouseClicks (false, true);
    }
    void show (int i) { page = i; for (int k = 0; k < n; ++k) pages[k]->setVisible (k == i); for (auto* t : tabs) t->repaint(); }
    void refresh() { for (auto* p : pages) p->refresh(); dock.repaint(); }
    void resized() override { auto r = getLocalBounds().reduced (20, 0); r.removeFromTop (5); auto t = r.removeFromTop (30); for (auto* q : tabs) { q->setBounds (t.removeFromLeft (80)); t.removeFromLeft (3); } dice.setBounds (t.removeFromRight (510)); t.removeFromRight (16); t.removeFromLeft (14); strip.setBounds (t); r.removeFromTop (11); auto d = r.removeFromBottom (250); r.removeFromBottom (10); dock.setBounds (d.withTrimmedBottom (12)); for (auto* p : pages) p->setBounds (r); }
};
} // namespace prism::ui
