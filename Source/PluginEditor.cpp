#include "PluginEditor.h"

namespace prism
{
using namespace juce; using namespace ui;

// Load, voices, and output level, on small displays in the header.
struct Status : Component, Ticker
{
    Host& host; float l[2] {}, pk[2] {}; float cpu = 0; int n = 0, voices = 0; Status (Host& h) : host (h) { host.addTicker (this); setInterceptsMouseClicks (false, false); } ~Status() override { host.removeTicker (this); }
    void tick() override { auto& p = host.proc(); for (int i = 0; i < 2; ++i) { const float x = jlimit (0.0f, 1.0f, (gainToDb (p.peak[i].load()) + 48) / 48); l[i] = x > l[i] ? x : l[i] + (x - l[i]) * 0.23f; pk[i] = jmax (l[i], pk[i] - 0.008f); } cpu += ((float) p.load.getLoadAsPercentage() - cpu) * 0.10f; voices = p.engine.activeVoices.load(); repaint(); }
    void paint (Graphics& g) override
    {
        const auto a = Rectangle<float> (0, 0, 84, (float) getHeight()).reduced (1), b = Rectangle<float> (88, 0, (float) getWidth() - 88, (float) getHeight()).reduced (1); well (g, a, 5, 1.8f); well (g, b, 5, 1.8f); g.setFont (text (11)); g.setColour (col::dim); g.drawText ("Load", a.reduced (9, 5), Justification::topLeft, false); g.drawText ("Voices", a.reduced (9, 5), Justification::bottomLeft, false); g.setColour (col::lit); g.setFont (text (12.5f)); g.drawText (String (roundToInt (cpu)) + "%", a.reduced (9, 4), Justification::topRight, false); g.drawText (String (voices), a.reduced (9, 4), Justification::bottomRight, false);
        for (int i = 0; i < 2; ++i) { const float y = b.getY() + (i ? 24.0f : 12.0f), x0 = b.getX() + 20, w = b.getWidth() - 30; g.setColour (col::dim); g.setFont (text (11)); g.drawText (i ? "R" : "L", Rectangle<float> (b.getX() + 8, y - 5, 12, 12), Justification::centredLeft, false); g.setColour (Colours::white.withAlpha (0.09f)); g.fillRect (x0, y, w, 2.4f); g.setGradientFill (ColourGradient (col::violet, x0, 0, col::coral, x0 + w, 0, false)); g.fillRect (x0, y, w * l[i], 2.4f); g.setColour (l[i] > 0.985f ? col::coral : col::lime); g.fillRect (x0 + w * pk[i] - 1, y - 1.5f, 1.6f, 5.4f); }
    }
};

struct Editor::Root : Component, Host
{
    Processor& p; std::vector<Ticker*> tickers; Spectrum spec; String rn, rv; int src = 0; bool design = false; uint32 rev = 0; int msgHold = 0, frames = 0, snapShown = -2; double bpmShown = 0;
    PlayView play; DesignView des; Click prev, next, preset, save, undo, redo, tabPlay, tabDesign, gear; OwnedArray<Click> snaps; Knob level; Status status; MatterPicker picker; Browser browser; Settings settings; DragLayer drag; Bubble bub;
    Root (Processor& pr) : p (pr), play (*this, spec), des (*this, spec), prev (*this, "Previous preset"), next (*this, "Next preset"), preset (*this, "Presets", "Click to browse"), save (*this, "Save preset"), undo (*this, "Undo"), redo (*this, "Redo"), tabPlay (*this, "Play view"), tabDesign (*this, "Design view"), gear (*this, "Settings"), level (*this, pLevel, "Level", col::violet, KnobStyle::Open), status (*this), picker (*this), browser (*this), settings (*this)
    {
        setSize (W, H); setOpaque (true); addAndMakeVisible (play); addChildComponent (des); for (Component* c : std::initializer_list<Component*> { &preset, &prev, &next, &save, &undo, &redo, &tabPlay, &tabDesign, &gear, &level, &status }) addAndMakeVisible (c); for (Component* c : std::initializer_list<Component*> { &picker, &browser, &settings, &bub }) addChildComponent (c); addAndMakeVisible (drag);
        auto arrow = [] (float d) { return [d] (Graphics& g, Rectangle<float> r, bool o) { chevron (g, r.getCentre(), d, 0, o ? col::violet : col::ink, 4); }; }; prev.draw = arrow (-1); next.draw = arrow (1); prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); };
        preset.draw = [this] (Graphics& g, Rectangle<float> r, bool o) { strip (g, r, 84); g.setColour (o ? Colours::white : col::lit); g.setFont (text (13)); g.drawText ("Browse", r.withTrimmedLeft (12).withWidth (60), Justification::centredLeft, false); chevron (g, { r.getX() + 68, r.getCentreY() }, 0, 1, col::lit, 4); g.setColour (col::ink); g.setFont (text (15)); g.drawFittedText (String::fromUTF8 (p.meta.name.c_str()), r.withTrimmedLeft (96).withTrimmedRight (54).toNearestInt(), Justification::centredLeft, 1, 0.75f); }; preset.onClick = [this] { browser.open(); drag.toFront (false); };
        save.draw = wordKey ("Save", nullptr); save.onClick = [this] { askName(); };
        auto curl = [this] (bool back) { return [this, back] (Graphics& g, Rectangle<float> r, bool o) { const bool on = back ? p.canUndo() : p.canRedo(); keycap (g, r.reduced (0.8f), Key::Dark, o && on); const Colour k = on ? col::lit : col::dim.withAlpha (0.45f); Path a; const float cx = r.getCentreX(), cy = r.getCentreY() + 1, d = back ? 1.0f : -1.0f; a.startNewSubPath (cx - d * 5, cy - 3); a.lineTo (cx + d * 1.5f, cy - 3); a.addCentredArc (cx + d * 1.5f, cy + 0.6f, 3.6f, 3.6f, 0, 0, d * kPi, false); a.lineTo (cx - d * 2, cy + 4.2f); g.setColour (k); g.strokePath (a, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded)); Path t; t.startNewSubPath (cx - d * 2.4f, cy - 5.8f); t.lineTo (cx - d * 5.2f, cy - 3); t.lineTo (cx - d * 2.4f, cy - 0.2f); g.strokePath (t, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded)); }; }; undo.draw = curl (true); redo.draw = curl (false); undo.onClick = [this] { p.undo(); changed(); }; redo.onClick = [this] { p.redo(); changed(); };
        auto tab = [this] (bool d, const char* s) { return [this, d, s] (Graphics& g, Rectangle<float> r, bool o) { const bool on = design == d; g.setColour (on ? Colour (0xff2f3657) : o ? Colour (0xffdde6f5) : col::tab); g.fillPath (rounded (r, 11, false, false, false, true)); g.setColour (on ? Colours::white : col::ink); g.setFont (text (15)); g.drawText (s, r.withTrimmedLeft (14), Justification::centredLeft, false); if (on) { g.setColour (col::violet.brighter (0.1f)); g.fillRect (r.getX(), r.getY(), 2.6f, r.getHeight()); } }; }; tabPlay.draw = tab (false, "Play"); tabDesign.draw = tab (true, "Design"); tabPlay.onClick = [this] { setView (false); }; tabDesign.onClick = [this] { setView (true); };
        for (int i = 0; i < 4; ++i) { const String n = String::charToString ((juce_wchar) ('A' + i)); auto* c = snaps.add (new Click (*this, "Snapshot " + n, "Click to store or recall, right-click for more")); addAndMakeVisible (c); c->draw = [this, i, n] (Graphics& g, Rectangle<float> r, bool o) { const bool has = p.hasSnapshot (i), now = has && p.activeSnapshot() == i; const Key k = now ? Key::Violet : Key::Dark; keycap (g, r.reduced (0.8f), k, o); g.setColour (now ? Colours::white : has ? col::lit : col::dim.withAlpha (0.6f)); g.setFont (text (13.5f)); g.drawText (n, r, Justification::centred, false); if (now && p.morphProgress() > 0) { g.setColour (col::mod); g.fillRect (r.getX() + 4, r.getBottom() - 5, (r.getWidth() - 8) * p.morphProgress(), 2.0f); } }; c->onClick = [this, i] { const bool had = p.hasSnapshot (i); p.recallSnapshot (i); changed(); readout (had ? "Snapshot recalled" : "Snapshot stored", String::charToString ((juce_wchar) ('A' + i))); msgHold = 35; }; c->onRight = [this, i] { PopupMenu m; m.addItem (1, "Store here"); m.addItem (2, "Clear", p.hasSnapshot (i)); m.showMenuAsync (PopupMenu::Options().withTargetComponent (snaps[i]).withParentComponent (editorOf (this)), [s = Component::SafePointer<Root> (this), i] (int k) { if (s == nullptr) return; if (k == 1) s->p.storeSnapshot (i); if (k == 2) s->p.clearSnapshot (i); s->changed(); }); }; }
        gear.draw = [] (Graphics& g, Rectangle<float> r, bool o) { keycap (g, r.reduced (0.8f), Key::Dark, o); g.setColour (col::lit); for (int i = 0; i < 3; ++i) { const float y = r.getCentreY() + (float) (i - 1) * 6, x = r.getCentreX() + (i == 1 ? 3.0f : -3.0f); g.fillRect (r.getCentreX() - 7, y - 0.6f, 14.0f, 1.3f); g.setColour (col::dark); g.fillEllipse (Rectangle<float> (6.4f, 6.4f).withCentre ({ x, y })); g.setColour (col::lit); g.drawEllipse (Rectangle<float> (4.6f, 4.6f).withCentre ({ x, y }), 1.3f); } }; gear.onClick = [this] { settings.open(); drag.toFront (false); bub.toFront (false); }; resized();
    }
    ~Root() override { p.playProgression (false); }
    void step (int d) { const int n = p.presetNames().size(), i = p.presetIndex(); p.loadPreset (((i < 0 ? (d > 0 ? -1 : 0) : i) + d + n) % n); changed(); }
    void setView (bool d) { design = d; play.setVisible (! d); des.setVisible (d); tabPlay.repaint(); tabDesign.repaint(); }
    void resized() override
    {
        play.setBounds (0, 56, W, H - 56); des.setBounds (0, 56, W, H - 56); for (Component* c : std::initializer_list<Component*> { &picker, &browser, &settings, &drag }) c->setBounds (getLocalBounds()); const int y = 11, h = 34; tabPlay.setBounds (136, y, 70, h); tabDesign.setBounds (209, y, 82, h); preset.setBounds (302, y, 288, h); prev.setBounds (538, y, 24, h); next.setBounds (562, y, 24, h); save.setBounds (598, y, 50, h); undo.setBounds (652, y, 30, h); redo.setBounds (684, y, 30, h); for (int i = 0; i < snaps.size(); ++i) snaps[i]->setBounds (728 + i * 32, y, 30, h); status.setBounds (1048, y - 2, 182, h + 4); level.setBounds (1230, 4, 50, 52); gear.setBounds (1278, y, 30, h);
    }
    void paint (Graphics& g) override
    {
        drawSprite (g, "body", getLocalBounds().toFloat(), [] (Graphics& q)
        {
            q.setGradientFill (ColourGradient (Colour (0xffecf3fc), 0, 0, Colour (0xffd5dfed), (float) W * 0.25f, (float) H, false)); q.fillAll(); q.setGradientFill (ColourGradient (Colours::white.withAlpha (0.35f), 260, 60, Colours::white.withAlpha (0.0f), 900, 520, true)); q.fillAll(); seam (q, { 0, 54.5f, (float) W, 1.6f });
        });
        // a prism splitting a beam
        { const Point<float> c (36, 28); Path t; t.startNewSubPath (c.x, c.y - 12); t.lineTo (c.x + 12.5f, c.y + 9.5f); t.lineTo (c.x - 12.5f, c.y + 9.5f); t.closeSubPath(); g.setColour (Colour (0xff2f3657)); g.strokePath (t, PathStrokeType (2.2f, PathStrokeType::mitered)); const Colour k[3] = { col::orange, col::magenta, col::violet }; for (int i = 0; i < 3; ++i) { g.setColour (k[i]); g.drawLine (c.x + 1, c.y + 1, c.x + 17, c.y - 1 + (float) i * 4.4f, 1.7f); } g.setColour (Colour (0xff2f3657)); g.drawLine (c.x - 17, c.y + 5, c.x + 1, c.y + 1, 1.7f); }
        g.setColour (Colour (0xff2f3657)); g.setFont (text (21)); g.drawText ("PRISM", 58, 10, 78, 36, Justification::centredLeft, false);
        const auto r = Rectangle<float> (868, 9, 174, 38); well (g, r.reduced (1), 5, 1.8f); const auto q = r.reduced (10, 5).toNearestInt(); g.setFont (text (11.5f)); g.setColour (col::dim); const bool idle = rn.isEmpty(); const String a = idle ? String (noteName (p.meta.key, keyUsesFlats (p.meta.key, p.meta.scale))) + " " + scaleNames[p.meta.scale] : rn, b = idle ? String (p.bpm.load(), 1) + " bpm" : rv; g.drawFittedText (a, q.withHeight (13), Justification::centredLeft, 1, 0.75f); g.setFont (text (13.5f)); g.setColour (col::lit); g.drawFittedText (b, q.withTrimmedTop (13), Justification::centredLeft, 1, 0.7f);
    }
    // ---- Host ----
    Processor& proc() override { return p; } bool calm() const override { return p.settings().getBoolValue ("calm", false); }
    void readout (const String& n, const String& v) override { if (n.isEmpty() && msgHold > 0) return; if (rn != n || rv != v) { rn = n; rv = v; repaint (866, 7, 178, 42); } }
    void bubble (Component* c, const String& v) override
    {
        if (c == nullptr || src != 0 || dynamic_cast<Stepper*> (c) || dynamic_cast<Toggle*> (c) || ! c->isShowing()) { bub.setVisible (false); return; } const auto a = getLocalArea (c, c->getLocalBounds()); bub.s = v; const int w = roundToInt (textWidth (text (13), v)) + 18; int y = a.getY() - 25; if (y < 2) y = a.getBottom() + 3; bub.setBounds (jlimit (2, W - w - 2, a.getCentreX() - w / 2), y, w, 23); bub.setVisible (true); bub.toFront (false); bub.repaint();
    }
    void addTicker (Ticker* t) override { tickers.push_back (t); } void removeTicker (Ticker* t) override { tickers.erase (std::remove (tickers.begin(), tickers.end(), t), tickers.end()); }
    int dragSource() const override { return src; }
    void beginModDrag (int s, Component* from) override { src = drag.src = s; bub.setVisible (false); drag.a = drag.b = getLocalArea (from, from->getLocalBounds()).toFloat().getCentre(); }
    void moveModDrag (Point<int> screen) override { drag.b = getLocalPoint (nullptr, screen).toFloat(); drag.repaint(); if (design) for (int i = 0; i < des.tabs.size(); ++i) if (des.tabs[i]->isVisible() && getLocalArea (des.tabs[i], des.tabs[i]->getLocalBounds()).toFloat().contains (drag.b) && des.page != i) des.show (i); if (auto* t = targetAt (drag.b); t != nullptr && t->modParam() >= 0) readout (String (srcNames[src]) + " to", dynamic_cast<Stage*> (t) ? String ("Pad") : fullName (t->modParam())); }
    ModTarget* targetAt (Point<float> q) { drag.setVisible (false); auto* c = getComponentAt (q); drag.setVisible (true); for (; c != nullptr && c != this; c = c->getParentComponent()) if (auto* t = dynamic_cast<ModTarget*> (c)) return t; return nullptr; }
    void endModDrag (Point<int> screen) override
    {
        const auto q = getLocalPoint (nullptr, screen).toFloat(); const int s = src; src = drag.src = 0; drag.repaint(); auto* t = targetAt (q); if (t == nullptr) return;
        if (dynamic_cast<Stage*> (t)) { PopupMenu m; m.addItem (1, "Pad X"); m.addItem (2, "Pad Y"); m.addItem (3, "Overtones"); m.showMenuAsync (PopupMenu::Options().withMousePosition().withParentComponent (editorOf (this)), [self = Component::SafePointer<Root> (this), s] (int c) { if (self != nullptr && c > 0) ParamControl::addRoute (*self, s, c == 1 ? pMatX : c == 2 ? pMatY : pMatZ); }); return; }
        if (t->modParam() >= 0) { ParamControl::addRoute (*this, s, t->modParam()); msgHold = 45; } else { readout ("Not a modulation target", "This control stays fixed"); msgHold = 45; }
    }
    void pickMatter (int c) override { picker.corner = c; picker.open(); drag.toFront (false); }
    void showDesign (int pg) override { setView (true); des.show (pg); }
    void changed() override { des.refresh(); preset.repaint(); undo.repaint(); redo.repaint(); for (auto* s : snaps) s->repaint(); play.repaint(); }
    void frame()
    {
        spec.update (p); if (msgHold > 0 && --msgHold == 0) readout ({}, {}); const uint32 r = p.revision.load(); if (r != rev) { rev = r; changed(); } const auto copy = tickers; for (auto* t : copy) if (std::find (tickers.begin(), tickers.end(), t) != tickers.end()) t->tick(); if (std::abs (p.bpm.load() - bpmShown) > 0.05) { bpmShown = p.bpm.load(); repaint (866, 7, 178, 42); } if (++frames % 8 == 0) { undo.repaint(); redo.repaint(); } if (p.morphProgress() > 0 || p.activeSnapshot() != snapShown) { snapShown = p.activeSnapshot(); for (auto* s : snaps) s->repaint(); }
    }
    void askName()
    {
        auto* e = new TextEditor(); addAndMakeVisible (e); e->setBounds (preset.getBounds().withTrimmedLeft (86).reduced (1)); e->setFont (text (15)); e->setJustification (Justification::centredLeft); e->setText (String::fromUTF8 (p.meta.name.c_str()), false); e->selectAll(); e->grabKeyboardFocus(); readout ("Save preset", "Type a name, then Return"); msgHold = 100000; auto done = std::make_shared<bool> (false); Component::SafePointer<TextEditor> s (e); Component::SafePointer<Root> self (this);
        auto fin = [s, self, done] (bool ok) { if (*done || s == nullptr || self == nullptr) return; *done = true; self->msgHold = 0; self->readout ({}, {}); if (ok) { const bool w = self->p.saveUserPreset (s->getText()); self->readout (w ? "Saved" : "Not saved", w ? String::fromUTF8 (self->p.meta.name.c_str()) : String ("The preset folder can't be written")); self->msgHold = 60; self->changed(); } MessageManager::callAsync ([s] { delete s.getComponent(); }); }; e->onReturnKey = [fin] { fin (true); }; e->onEscapeKey = [fin] { fin (false); }; e->onFocusLost = [fin] { fin (false); };
    }
};

Editor::Editor (Processor& pr) : AudioProcessorEditor (pr), proc (pr)
{
    setLookAndFeel (&look); root = std::make_unique<Root> (pr); addAndMakeVisible (*root); setWantsKeyboardFocus (false); setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) W / H); setResizeLimits (W * 11 / 20, H * 11 / 20, W * 2, H * 2); root->settings.scale = [this] { return (float) getWidth() / W; }; root->settings.resize = [this] (float s) { setSize (roundToInt (W * s), roundToInt (H * s)); };
    float s = 1; if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) s = jmin (1.0f, (float) d->userArea.getWidth() * 0.92f / W, (float) d->userArea.getHeight() * 0.88f / H); s = jlimit (0.55f, 2.0f, (float) pr.settings().getDoubleValue ("scale", jmax (0.6f, s))); setSize (roundToInt (W * s), roundToInt (H * s)); ready = true; startTimerHz (30);
}
Editor::~Editor() { stopTimer(); proc.settings().saveIfNeeded(); root = nullptr; setLookAndFeel (nullptr); }
void Editor::paint (Graphics& g) { g.fillAll (col::body); }
void Editor::resized() { if (root) { root->setTransform (AffineTransform::scale ((float) getWidth() / W, (float) getHeight() / H)); if (ready) proc.settings().setValue ("scale", (double) getWidth() / W); } }
void Editor::show (bool d, int pg) { root->setView (d); if (pg >= 0) root->des.show (pg); }
void Editor::overlay (int which) { root->picker.close(); root->browser.close(); root->settings.close(); if (which == 1) root->browser.open(); if (which == 2) root->settings.open(); if (which == 3) root->pickMatter (0); }
void Editor::stageView (int v) { root->play.stage.view = v; }
void Editor::pickSource (int s) { root->des.dock.select (s); }
void Editor::step() { root->frame(); }
void Editor::timerCallback()
{
    // Never crowd the host's main thread: when frames arrive late, drawing has taken all the time there is, so slow down.
    const double now = Time::getMillisecondCounterHiRes(), gap = now - lastFrame; lastFrame = now; const double due = getTimerInterval(); late += ((gap > due * 1.35 ? 1.0 : 0.0) - late) * 0.15; if (++sinceChange > 20) { const int cur = getTimerInterval(); if (late > 0.5 && cur < 120) { startTimer (jmin (120, cur * 3 / 2)); sinceChange = 0; late = 0; } else if (late < 0.02 && cur > 33 && sinceChange > 150) { startTimer (jmax (33, cur * 2 / 3)); sinceChange = 0; } }
    if (isShowing()) step();
}
bool Editor::isInterestedInFileDrag (const StringArray& f) { return f.size() == 1 && ! f[0].endsWithIgnoreCase (".mid"); }
void Editor::filesDropped (const StringArray& f, int x, int y)
{
    // anywhere outside a waveform: a layer's sample on the Layers page, otherwise grain slot A or B by side
    const auto q = root->getLocalPoint (this, Point<int> (x, y)).toFloat(); int slot = q.x < W * 0.5f ? 0 : 1; if (root->design && root->des.page == 0) if (auto* l = dynamic_cast<LayersPage*> (root->des.pages[0])) { slot = 2 + l->sel; for (int c = 0; c < kLayers; ++c) { const auto r = root->getLocalArea (l, Rectangle<int> (0, c * (LayersPage::sh + 2), LayersPage::lw, LayersPage::sh)).toFloat(); if (r.contains (q)) { slot = 2 + c; l->select (c); } } }
    String err; if (proc.loadSample (slot, File (f[0]), err)) root->readout (slot < 2 ? String ("Loaded into grain sample ") + (slot ? "B" : "A") : "Loaded into " + String (layerNames[slot - 2]), "Detected " + rootText (proc.sample (slot)->root)); else root->readout ("Sample not loaded", err); root->msgHold = 90; root->changed();
}
} // namespace prism
