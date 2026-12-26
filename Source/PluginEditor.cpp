#include "PluginEditor.h"

namespace prism
{
using namespace juce; using namespace ui;

// Full-window picker for the 48 materials.
struct MatterPicker : Component
{
    Host& host; int corner = 0, over = -1; MatterPicker (Host& h) : host (h) { setWantsKeyboardFocus (false); }
    Rectangle<float> panel() const { return getLocalBounds().toFloat().withSizeKeepingCentre (980, 372); }
    Rectangle<float> cell (int i) const { const auto p = panel().reduced (18, 14).withTrimmedTop (62); const float w = p.getWidth() / 8, h = p.getHeight() / 6; return Rectangle<float> (p.getX() + (float) (i / 6) * w, p.getY() + (float) (i % 6) * h, w, h).reduced (3); }
    void paint (Graphics& g) override
    {
        g.fillAll (col::ground.withAlpha (0.72f)); const auto p = panel(); g.setColour (Colours::white.withAlpha (0.9f)); g.fillRoundedRectangle (p, 18); glass (g, p, 18, 0.2f, 0.7f); static const char* const n[4] = { "top left", "top right", "bottom left", "bottom right" }; g.setColour (col::ink); g.setFont (display (20)); g.drawText ("Material for the " + String (n[corner]) + " corner", p.reduced (22, 14).withHeight (28), Justification::centredLeft, false); const int cur = (int) host.proc().value (pMat0 + corner);
        for (int c = 0; c < 8; ++c) { g.setColour (col::soft); g.setFont (bold (12.5f)); g.drawText (matterGroups[c], cell (c * 6).translated (4, -26).withHeight (20), Justification::centredLeft, false); }
        for (int i = 0; i < kMatters; ++i) { const auto r = cell (i); if (i == cur) { g.setColour (col::matter.withAlpha (0.55f)); g.fillRoundedRectangle (r, 7); } else { g.setColour (i == over ? Colour (0xffd9d6ff) : Colour (0xffeef0fd)); g.fillRoundedRectangle (r, 7); } g.setColour (col::ink); g.setFont (text (13)); g.drawFittedText (matterDefs[i].name, r.reduced (6, 0).toNearestInt(), Justification::centredLeft, 1, 0.8f); }
    }
    int at (Point<float> q) const { for (int i = 0; i < kMatters; ++i) if (cell (i).contains (q)) return i; return -1; }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.position); if (o != over) { over = o; repaint(); } }
    void mouseDown (const MouseEvent& e) override { const int i = at (e.position); if (i >= 0) { host.proc().checkpoint(); host.proc().setValue (pMat0 + corner, (float) i); host.proc().uiNote (60, true); Timer::callAfterDelay (220, [s = Component::SafePointer<MatterPicker> (this)] { if (s != nullptr) s->host.proc().uiNote (60, false); }); host.changed(); repaint(); } else if (! panel().contains (e.position)) setVisible (false); }
};

struct DragLayer : Component { Point<float> a, b; int src = 0; DragLayer() { setInterceptsMouseClicks (false, false); } void paint (Graphics& g) override { if (src == 0) return; Path p; p.startNewSubPath (a); p.quadraticTo ((a.x + b.x) * 0.5f, jmax (a.y, b.y) - std::abs (a.y - b.y) * 0.1f, b.x, b.y); g.setColour (col::mod); g.strokePath (p, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded)); g.fillEllipse (Rectangle<float> (12, 12).withCentre (b)); g.setFont (bold (12)); const String n (srcNames[src]); const float w = GlyphArrangement::getStringWidth (g.getCurrentFont(), n) + 16; const auto r = Rectangle<float> (b.x + 12, b.y - 24, w, 20); g.fillRoundedRectangle (r, 6); g.setColour (Colours::white); g.drawText (n, r, Justification::centred, false); } };

struct Editor::Root : Component, Host
{
    Processor& p; std::vector<Ticker*> tickers; Spectrum spec; Image ground; String rn, rv; int src = 0; bool design = false; uint32 rev = 0; int msgHold = 0; Component* hot = nullptr;
    PlayView play; DesignView des; Click prev, next, preset, save, undo, redo, tabPlay, tabDesign; Knob level; MatterPicker picker; DragLayer drag;
    Root (Processor& pr) : p (pr), play (*this, spec), des (*this, spec), prev (*this, "Previous preset"), next (*this, "Next preset"), preset (*this, "Preset"), save (*this, "Save preset"), undo (*this, "Undo"), redo (*this, "Redo"), tabPlay (*this, "Play view"), tabDesign (*this, "Design view"), level (*this, pLevel, "Level", col::ink), picker (*this)
    {
        setSize (W, H); ground = makeGround (W / 2, H / 2); addAndMakeVisible (play); addChildComponent (des); for (Component* c : std::initializer_list<Component*> { &prev, &next, &preset, &save, &undo, &redo, &tabPlay, &tabDesign, &level }) addAndMakeVisible (c); addChildComponent (picker); addAndMakeVisible (drag);
        auto arrow = [] (float dir) { return [dir] (Graphics& g, Rectangle<float> r, bool o) { g.setColour (Colours::white.withAlpha (o ? 1.0f : 0.6f)); g.fillRoundedRectangle (r.reduced (1), 7); Path t; const auto c = r.getCentre(); t.addTriangle (c.x - dir * 4, c.y - 5.5f, c.x - dir * 4, c.y + 5.5f, c.x + dir * 4.5f, c.y); g.setColour (col::ink); g.fillPath (t); }; };
        prev.draw = arrow (-1); next.draw = arrow (1); prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); };
        preset.draw = [this] (Graphics& g, Rectangle<float> r, bool o) { g.setColour (Colours::white.withAlpha (o ? 1.0f : 0.6f)); g.fillRoundedRectangle (r.reduced (1), 7); g.setColour (col::ink); g.setFont (bold (15)); g.drawFittedText (String::fromUTF8 (p.meta.name.c_str()), r.reduced (12, 0).toNearestInt(), Justification::centred, 1, 0.8f); }; preset.onClick = [this] { presetMenu(); };
        auto word = [] (const char* s) { return [s] (Graphics& g, Rectangle<float> r, bool o) { g.setColour (Colours::white.withAlpha (o ? 1.0f : 0.6f)); g.fillRoundedRectangle (r.reduced (1), 7); g.setColour (col::ink); g.setFont (text (13)); g.drawText (s, r, Justification::centred, false); }; }; save.draw = word ("Save"); save.onClick = [this] { askName(); };
        auto curl = [this] (bool back) { return [this, back] (Graphics& g, Rectangle<float> r, bool o) { const bool on = back ? p.canUndo() : p.canRedo(); if (o && on) { g.setColour (Colours::white.withAlpha (0.8f)); g.fillRoundedRectangle (r.reduced (1), 7); } g.setColour (on ? col::ink : col::faint); Path a; const float cx = r.getCentreX(), cy = r.getCentreY() + 1, d = back ? 1.0f : -1.0f; a.addCentredArc (cx, cy, 6, 6, 0, d * -1.2f, d * 2.3f, true); g.strokePath (a, PathStrokeType (2)); const float tx = cx + 6 * std::sin (d * -1.2f), ty = cy - 6 * std::cos (1.2f); Path t; t.addTriangle (tx - d * 4.5f, ty - 1, tx + d * 3.5f, ty - 5.5f, tx + d * 3.5f, ty + 3.5f); g.fillPath (t); }; };
        undo.draw = curl (true); redo.draw = curl (false); undo.onClick = [this] { p.undo(); changed(); }; redo.onClick = [this] { p.redo(); changed(); };
        auto tab = [this] (bool d, const char* s) { return [this, d, s] (Graphics& g, Rectangle<float> r, bool o) { const bool on = design == d; g.setColour (on ? col::ink : Colours::white.withAlpha (o ? 0.9f : 0.5f)); g.fillRoundedRectangle (r.reduced (1), 8); g.setColour (on ? Colours::white : col::ink); g.setFont (bold (14)); g.drawText (s, r, Justification::centred, false); }; }; tabPlay.draw = tab (false, "Play"); tabDesign.draw = tab (true, "Design"); tabPlay.onClick = [this] { setView (false); }; tabDesign.onClick = [this] { setView (true); }; resized();
    }
    ~Root() override { p.playProgression (false); }
    void step (int d) { const int n = p.presetNames().size(), i = p.presetIndex(); p.loadPreset (((i < 0 ? (d > 0 ? -1 : 0) : i) + d + n) % n); changed(); }
    void setView (bool d) { design = d; play.setVisible (! d); des.setVisible (d); tabPlay.repaint(); tabDesign.repaint(); }
    void resized() override
    {
        play.setBounds (0, 56, W, H - 56); des.setBounds (0, 56, W, H - 56); picker.setBounds (getLocalBounds()); drag.setBounds (getLocalBounds()); int x = 176; tabPlay.setBounds (x, 13, 66, 32); tabDesign.setBounds (x + 68, 13, 74, 32); x = 348; prev.setBounds (x, 13, 28, 32); preset.setBounds (x + 30, 13, 208, 32); next.setBounds (x + 240, 13, 28, 32); save.setBounds (x + 272, 13, 54, 32); undo.setBounds (x + 336, 13, 32, 32); redo.setBounds (x + 368, 13, 32, 32); level.setBounds (W - 92, 1, 64, 56);
    }
    void paint (Graphics& g) override
    {
        g.drawImage (ground, getLocalBounds().toFloat()); g.setColour (col::ink); g.setFont (display (27)); g.drawText ("PRISM", 24, 11, 140, 36, Justification::centredLeft, false);
        const auto r = Rectangle<float> (762, 9, 320, 40); g.setFont (text (12)); g.setColour (col::soft); g.drawFittedText (rn, r.withHeight (19).toNearestInt(), Justification::centredRight, 1, 0.8f); g.setFont (bold (13)); g.setColour (col::ink); g.drawFittedText (rv, r.withTrimmedTop (19).toNearestInt(), Justification::centredRight, 1, 0.7f);
    }
    // ---- Host ----
    Processor& proc() override { return p; }
    void readout (const String& n, const String& v) override { if (n.isEmpty() && msgHold > 0) return; if (rn != n || rv != v) { rn = n; rv = v; repaint (756, 4, 330, 50); } }
    void addTicker (Ticker* t) override { tickers.push_back (t); } void removeTicker (Ticker* t) override { tickers.erase (std::remove (tickers.begin(), tickers.end(), t), tickers.end()); }
    int dragSource() const override { return src; }
    void beginModDrag (int s, Component* from) override { src = drag.src = s; drag.a = drag.b = getLocalArea (from, from->getLocalBounds()).toFloat().getCentre(); }
    void moveModDrag (Point<int> screen) override { drag.b = getLocalPoint (nullptr, screen).toFloat(); drag.repaint(); if (design) for (int i = 0; i < des.tabs.size(); ++i) if (des.tabs[i]->isVisible() && getLocalArea (des.tabs[i], des.tabs[i]->getLocalBounds()).toFloat().contains (drag.b) && des.page != i) des.show (i); if (auto* t = targetAt (drag.b); t != nullptr && t->modParam() >= 0) readout (String (srcNames[src]) + " to", dynamic_cast<Stage*> (t) ? String ("Pad") : fullName (t->modParam())); }
    ModTarget* targetAt (Point<float> q) { drag.setVisible (false); auto* c = getComponentAt (q); drag.setVisible (true); for (; c != nullptr && c != this; c = c->getParentComponent()) if (auto* t = dynamic_cast<ModTarget*> (c)) return t; return nullptr; }
    void endModDrag (Point<int> screen) override
    {
        const auto q = getLocalPoint (nullptr, screen).toFloat(); const int s = src; src = drag.src = 0; drag.repaint(); auto* t = targetAt (q); if (t == nullptr) return;
        if (dynamic_cast<Stage*> (t)) { PopupMenu m; m.addItem (1, "Pad X"); m.addItem (2, "Pad Y"); m.addItem (3, "Overtones"); m.showMenuAsync (PopupMenu::Options().withMousePosition().withParentComponent (editorOf (this)), [self = Component::SafePointer<Root> (this), s] (int c) { if (self != nullptr && c > 0) ParamControl::addRoute (*self, s, c == 1 ? pMatX : c == 2 ? pMatY : pMatZ); }); return; }
        if (t->modParam() >= 0) { ParamControl::addRoute (*this, s, t->modParam()); msgHold = 45; } else { readout ("This control can't be modulated", {}); msgHold = 45; }
    }
    void pickMatter (int c) override { picker.corner = c; picker.setVisible (true); picker.toFront (false); drag.toFront (false); }
    void showDesign (int pg) override { setView (true); des.show (pg); }
    void changed() override { des.refresh(); preset.repaint(); undo.repaint(); redo.repaint(); play.repaint(); }
    void frame() { spec.update (p); if (msgHold > 0) --msgHold; const uint32 r = p.revision.load(); if (r != rev) { rev = r; changed(); } const auto copy = tickers; for (auto* t : copy) if (std::find (tickers.begin(), tickers.end(), t) != tickers.end()) t->tick(); static int k = 0; if (++k % 10 == 0) { undo.repaint(); redo.repaint(); } }

    void presetMenu()
    {
        PopupMenu m; const auto n = p.presetNames(); const int cur = p.presetIndex(), f = p.factoryCount(); m.addSectionHeader ("Factory"); for (int i = 0; i < f; ++i) m.addItem (i + 1, n[i], true, i == cur); m.addColumnBreak(); m.addSectionHeader ("User"); if (n.size() == f) m.addItem (9999, "None saved yet", false); for (int i = f; i < n.size(); ++i) m.addItem (i + 1, n[i], true, i == cur); if (cur >= f) { m.addSeparator(); m.addItem (5000, "Delete " + n[cur]); }
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset).withParentComponent (editorOf (this)).withMaximumNumColumns (2), [self = Component::SafePointer<Root> (this), cur] (int c) { if (self == nullptr || c == 0) return; if (c == 5000) self->p.deleteUserPreset (cur); else self->p.loadPreset (c - 1); self->changed(); });
    }
    void askName()
    {
        auto* e = new TextEditor(); addAndMakeVisible (e); e->setBounds (preset.getBounds().reduced (1)); e->setFont (bold (15)); e->setJustification (Justification::centred); e->setText (String::fromUTF8 (p.meta.name.c_str()), false); e->selectAll(); e->grabKeyboardFocus(); readout ("Save preset", "Type a name, then press Return"); auto done = std::make_shared<bool> (false); Component::SafePointer<TextEditor> s (e); Component::SafePointer<Root> self (this);
        auto fin = [s, self, done] (bool ok) { if (*done || s == nullptr || self == nullptr) return; *done = true; if (ok) { const bool w = self->p.saveUserPreset (s->getText()); self->readout (w ? "Saved" : "Not saved", w ? String::fromUTF8 (self->p.meta.name.c_str()) : String ("The preset folder can't be written")); self->msgHold = 60; self->changed(); } MessageManager::callAsync ([s] { delete s.getComponent(); }); }; e->onReturnKey = [fin] { fin (true); }; e->onEscapeKey = [fin] { fin (false); }; e->onFocusLost = [fin] { fin (false); };
    }
};

Editor::Editor (Processor& pr) : AudioProcessorEditor (pr), proc (pr)
{
    setLookAndFeel (&look); root = std::make_unique<Root> (pr); addAndMakeVisible (*root); setWantsKeyboardFocus (false); setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) W / H); setResizeLimits (W * 3 / 5, H * 3 / 5, W * 2, H * 2);
    float s = 1; if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) s = jmin (1.0f, (float) d->userArea.getWidth() * 0.92f / W, (float) d->userArea.getHeight() * 0.88f / H); s = jmax (0.6f, s); setSize (roundToInt (W * s), roundToInt (H * s)); startTimerHz (30);
}
Editor::~Editor() { stopTimer(); root = nullptr; setLookAndFeel (nullptr); }
void Editor::paint (Graphics& g) { g.fillAll (col::ground); }
void Editor::resized() { if (root) root->setTransform (AffineTransform::scale ((float) getWidth() / W, (float) getHeight() / H)); }
void Editor::show (bool d, int pg) { root->setView (d); if (pg >= 0) root->des.show (pg); }
void Editor::step() { root->frame(); }
bool Editor::isInterestedInFileDrag (const StringArray& f) { return f.size() == 1 && ! f[0].endsWithIgnoreCase (".mid"); }
void Editor::filesDropped (const StringArray& f, int x, int y)
{
    // anywhere outside a waveform: the open layer's sample on the Layers page, otherwise grain slot A or B by side
    const auto q = root->getLocalPoint (this, Point<int> (x, y)).toFloat(); int slot = q.x < W * 0.5f ? 0 : 1; if (root->design && root->des.page == 0) if (auto* l = dynamic_cast<LayersPage*> (root->des.pages[0])) { slot = 2 + l->sel; for (int c = 0; c < kLayers; ++c) if (root->getLocalArea (l->picks[c], l->picks[c]->getLocalBounds()).toFloat().contains (q)) slot = 2 + c; }
    String err; if (proc.loadSample (slot, File (f[0]), err)) root->readout (slot < 2 ? String ("Loaded into grain sample ") + (slot ? "B" : "A") : "Loaded into " + String (layerNames[slot - 2]), "Detected " + LayersPage::rootText (proc.sample (slot)->root)); else root->readout ("Sample not loaded", err); root->msgHold = 90; root->changed();
}
} // namespace prism
