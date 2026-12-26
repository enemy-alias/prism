#pragma once
#include "Stage.h"

namespace prism::ui
{
inline String chordLabel (Processor& p, int pc) { return p.value (pChordOn) > 0.5f ? String (chordName (pc, p.meta.chords[(size_t) pc], keyUsesFlats (p.meta.key, p.meta.scale))) : String (noteName (pc, keyUsesFlats (p.meta.key, p.meta.scale))); }

inline bool chordMode (Processor& p) { return p.value (pChordOn) > 0.5f; }
inline String keyName (Processor& p, int k) { return String (noteName (k % 12, keyUsesFlats (p.meta.key, p.meta.scale))) + String (k / 12 - 2); }

// Play mode: one key plays a chord, or one key plays one note.
struct ModeSwitch : Component, Ticker
{
    Host& host; bool chord = true; int over = -1; ModeSwitch (Host& h) : host (h) { host.addTicker (this); setTitle ("Play mode"); } ~ModeSwitch() override { host.removeTicker (this); }
    void tick() override { const bool c = chordMode (host.proc()); if (c != chord) { chord = c; repaint(); } }
    Rectangle<float> part (int i) const { return getLocalBounds().toFloat().withWidth ((float) getWidth() * 0.5f).translated ((float) (i * getWidth()) * 0.5f, 0).reduced (1); }
    void paint (Graphics& g) override { for (int i = 0; i < 2; ++i) { const bool on = chord == (i == 0); g.setColour (on ? col::ink : Colours::white.withAlpha (over == i ? 0.9f : 0.5f)); g.fillRoundedRectangle (part (i), 8); g.setColour (on ? Colours::white : col::ink); g.setFont (bold (14)); g.drawText (i == 0 ? "Chords" : "Notes", part (i), Justification::centred, false); } }
    void mouseMove (const MouseEvent& e) override { const int o = e.x < getWidth() / 2 ? 0 : 1; if (o != over) { over = o; host.readout (o == 0 ? "Chords" : "Notes", o == 0 ? "One key plays a chord" : "One key plays one note"); repaint(); } }
    void mouseExit (const MouseEvent&) override { over = -1; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent& e) override { auto& q = host.proc().param (pChordOn); q.beginChangeGesture(); q.setValueNotifyingHost (e.x < getWidth() / 2 ? 1.0f : 0.0f); q.endChangeGesture(); tick(); host.changed(); }
};

struct Keyboard : Component, Ticker
{
    Host& host; int lo = 36, octs = 3, down = -1; uint32 sig = 1; std::array<float, 128> glow {};
    Keyboard (Host& h) : host (h) { host.addTicker (this); setTitle ("Keyboard"); } ~Keyboard() override { host.removeTicker (this); if (down >= 0) host.proc().uiNote (down, false); }
    static bool black (int k) { const int c = k % 12; return c == 1 || c == 3 || c == 6 || c == 8 || c == 10; }
    Rectangle<float> keyRect (int k) const
    {
        static const float wx[12] = { 0, 0.62f, 1, 1.72f, 2, 3, 3.60f, 4, 4.67f, 5, 5.74f, 6 }; const float w = (float) getWidth() / (float) (octs * 7), x = ((float) ((k - lo) / 12) * 7 + wx[k % 12]) * w; return black (k) ? Rectangle<float> (x, 0, w * 0.64f, (float) getHeight() * 0.58f) : Rectangle<float> (x, 0, w, (float) getHeight());
    }
    int keyAt (Point<float> q) const { for (int b = 1; b >= 0; --b) for (int k = lo; k < lo + octs * 12; ++k) if (black (k) == (b == 1) && keyRect (k).contains (q)) return k; return -1; }
    void tick() override { if (! isShowing()) return; const int want = chordMode (host.proc()) ? 36 : 48; if (want != lo) { press (-1, 0); lo = want; } uint32 s = 7; auto& e = host.proc().engine; for (int k = 0; k < 128; ++k) { const float t = jmin (1.0f, e.toneLevel[k].load() * 7.0f); auto& gk = glow[(size_t) k]; gk = jmax (t, gk * 0.82f); s = s * 31 + (uint32) (gk * 12) + (uint32) e.heldKeys[k].load() * 77; } s = s * 31 + host.proc().revision.load() + (host.proc().value (pChordOn) > 0.5f ? 1u : 0u); if (s != sig) { sig = s; repaint(); } }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); Path clip; clip.addRoundedRectangle (getLocalBounds().toFloat(), 8); g.reduceClipRegion (clip);
        for (int b = 0; b < 2; ++b) for (int k = lo; k < lo + octs * 12; ++k)
        {
            if (black (k) != (b == 1)) continue; const auto r = keyRect (k).reduced (0.8f, 0); const bool held = p.engine.heldKeys[k].load() != 0; const float gl = glow[(size_t) k]; Path q; q.addRoundedRectangle (r.getX(), r.getY() - 6, r.getWidth(), r.getHeight() + 6, 5);
            if (b == 0) { g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.86f), 0, 0, Colours::white.withAlpha (0.62f), 0, r.getBottom(), false)); g.fillPath (q); }
            else { g.setGradientFill (ColourGradient (Colour (0xff4a3f7d), 0, 0, col::ink, 0, r.getBottom(), false)); g.fillPath (q); }
            if (held) { g.setColour (col::chord.withAlpha (b == 0 ? 0.45f : 1.0f)); g.fillPath (q); }
            if (gl > 0.03f) { g.setColour (col::chord.withAlpha (0.25f + 0.75f * gl)); g.fillRoundedRectangle (r.withTrimmedTop (r.getHeight() - 7).reduced (3, 1), 2.5f); }
            if (b == 0) { g.setColour (col::ink); g.setFont (text (11)); g.drawFittedText (chordMode (p) ? chordLabel (p, k % 12) : k % 12 == 0 ? keyName (p, k) : chordLabel (p, k % 12), r.withTrimmedTop (r.getHeight() - 26).withHeight (18).reduced (1, 0).toNearestInt(), Justification::centred, 1, 0.7f); }
        }
    }
    void press (int k, float y) { if (k == down) return; auto& p = host.proc(); if (down >= 0) p.uiNote (down, false); down = k; if (k >= 0) { const auto r = keyRect (k); p.uiNote (k, true, jlimit (0.35f, 1.0f, 0.45f + 0.6f * y / r.getHeight())); host.readout (keyName (p, k), chordMode (p) ? chordLabel (p, k % 12) : String()); } }
    void mouseDown (const MouseEvent& e) override { press (keyAt (e.position), e.position.y); }
    void mouseDrag (const MouseEvent& e) override { press (keyAt (e.position), e.position.y); }
    void mouseUp (const MouseEvent&) override { press (-1, 0); host.readout ({}, {}); }
    void mouseMove (const MouseEvent& e) override { const int k = keyAt (e.position); if (k >= 0) host.readout (keyName (host.proc(), k), chordMode (host.proc()) ? chordLabel (host.proc(), k % 12) : String()); }
    void mouseExit (const MouseEvent&) override { host.readout ({}, {}); }
};

// Chip that drags a MIDI file out to the host's arrangement.
struct MidiChip : Component
{
    Host& host; bool captureChip; bool sent = false, over = false; MidiChip (Host& h, bool c) : host (h), captureChip (c) { setMouseCursor (MouseCursor::DraggingHandCursor); setTitle (c ? "Drag last played as MIDI" : "Drag progression as MIDI"); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.6f); g.setColour (Colours::white.withAlpha (over ? 1.0f : 0.75f)); g.fillRoundedRectangle (r, 7); g.setColour (col::chord); g.drawRoundedRectangle (r, 7, 1.4f); for (int y = 0; y < 3; ++y) for (int x = 0; x < 2; ++x) g.fillEllipse (r.getX() + 8 + (float) x * 5, r.getCentreY() - 7 + (float) y * 5.6f, 2.6f, 2.6f);
        g.setColour (col::ink); g.setFont (text (12)); g.drawFittedText (captureChip ? "Drag last played" : "Drag progression", r.withTrimmedLeft (22).toNearestInt(), Justification::centredLeft, 1, 0.8f);
    }
    void mouseEnter (const MouseEvent&) override { over = true; host.readout (captureChip ? "Last played" : "Progression", "Drag to a track to export MIDI"); repaint(); }
    void mouseExit (const MouseEvent&) override { over = false; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent&) override { sent = false; }
    void mouseDrag (const MouseEvent& e) override
    {
        if (sent || e.getDistanceFromDragStart() < 5) return; sent = true; const File f = captureChip ? host.proc().writeCapturedMidi() : host.proc().writeProgressionMidi(); if (! f.existsAsFile()) { host.readout ("Nothing played yet", "Play some keys first"); return; }
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
};

struct Progression : Component, Ticker
{
    Host& host; int step = -2, dragging = -1, startKey = 0, sounding = -1; uint32 rev = 0; bool playing = false, moved = false; Click play; MidiChip chip, cap;
    Progression (Host& h) : host (h), play (h, "Play progression"), chip (h, false), cap (h, true)
    {
        host.addTicker (this); addAndMakeVisible (play); addAndMakeVisible (chip); addAndMakeVisible (cap); play.onClick = [this] { auto& p = host.proc(); p.playProgression (! p.progressionPlaying()); };
        play.draw = [this] (Graphics& g, Rectangle<float> r, bool o) { const auto c = r.withSizeKeepingCentre (38, 38); g.setColour (o ? col::ink.brighter (0.25f) : col::ink); g.fillEllipse (c); g.setColour (Colours::white); if (playing) g.fillRoundedRectangle (c.withSizeKeepingCentre (12, 12), 2); else { Path t; t.addTriangle (c.getCentreX() - 5, c.getCentreY() - 7.5f, c.getCentreX() - 5, c.getCentreY() + 7.5f, c.getCentreX() + 8, c.getCentreY()); g.fillPath (t); } };
    }
    ~Progression() override { host.removeTicker (this); }
    void tick() override { if (! isShowing()) return; auto& p = host.proc(); const int s = p.progressionStep(); const uint32 r = p.revision.load(); const bool pl = p.progressionPlaying(); if (s != step || r != rev || pl != playing) { step = s; rev = r; playing = pl; repaint(); play.repaint(); } }
    void resized() override { auto r = getLocalBounds(); play.setBounds (r.removeFromLeft (46)); auto c = r.removeFromRight (140); cap.setBounds (c.removeFromBottom (getHeight() / 2 - 2)); chip.setBounds (c.removeFromTop (getHeight() / 2 - 2)); }
    Rectangle<float> cell (int i) const { auto r = getLocalBounds().withTrimmedLeft (52).withTrimmedRight (148).toFloat(); const auto& l = host.proc().meta.progLen; float tot = 0, at = 0; for (int v : l) tot += (float) std::max (1, v); for (int k = 0; k < i; ++k) at += (float) std::max (1, l[(size_t) k]); return { r.getX() + at / tot * r.getWidth(), r.getY(), (float) std::max (1, l[(size_t) i]) / tot * r.getWidth(), r.getHeight() }; }
    int cellAt (Point<float> q) const { for (int i = 0; i < kProg; ++i) if (cell (i).contains (q)) return i; return -1; }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); for (int i = 0; i < kProg; ++i)
        {
            const auto r = cell (i).reduced (2, 0.8f); const int k = p.meta.progKey[(size_t) i]; const bool on = i == step; if (on) { g.setColour (col::chord.withAlpha (0.45f)); g.fillRoundedRectangle (r, 8); } else { g.setColour (Colours::white.withAlpha (k < 0 ? 0.25f : i == dragging ? 0.95f : 0.62f)); g.fillRoundedRectangle (r, 8); }
            g.setColour (k < 0 ? col::faint : col::ink); g.setFont (bold (14)); g.drawFittedText (k < 0 ? String ("Rest") : chordLabel (p, k), r.reduced (3, 0).withTrimmedBottom (r.getHeight() * 0.32f).toNearestInt(), Justification::centred, 1, 0.6f); g.setColour (col::soft); g.setFont (text (10.5f)); const int b = p.meta.progLen[(size_t) i]; g.drawFittedText (r.getWidth() < 52 ? String (b) : String (b) + (b == 1 ? " beat" : " beats"), r.withTrimmedTop (r.getHeight() * 0.60f).toNearestInt(), Justification::centred, 1, 0.8f);
        }
    }
    void mouseMove (const MouseEvent& e) override { if (cellAt (e.position) >= 0) host.readout ("Progression", "Click to hear, drag up or down to change, right-click for length"); }
    void mouseExit (const MouseEvent&) override { host.readout ({}, {}); }
    void mouseDown (const MouseEvent& e) override
    {
        const int i = cellAt (e.position); if (i < 0) return; auto& p = host.proc();
        if (e.mods.isPopupMenu())
        {
            PopupMenu m; m.addItem (50, p.meta.progKey[(size_t) i] < 0 ? "Use a chord" : "Rest"); m.addSeparator(); for (int b : { 1, 2, 3, 4, 6, 8 }) m.addItem (b, String (b) + (b == 1 ? " beat" : " beats"), true, p.meta.progLen[(size_t) i] == b); Component::SafePointer<Progression> self (this);
            m.showMenuAsync (PopupMenu::Options().withMousePosition().withParentComponent (editorOf (this)), [self, i] (int c) { if (self == nullptr || c == 0) return; auto& q = self->host.proc(); q.checkpoint(); if (c == 50) q.meta.progKey[(size_t) i] = q.meta.progKey[(size_t) i] < 0 ? q.meta.key : -1; else q.meta.progLen[(size_t) i] = c; q.syncShared(); }); return;
        }
        dragging = i; startKey = p.meta.progKey[(size_t) i]; moved = false; sound (startKey); repaint();
    }
    void sound (int pc) { auto& p = host.proc(); if (sounding >= 0) p.uiNote (sounding, false); sounding = -1; if (pc >= 0 && ! p.progressionPlaying()) { sounding = 48 + pc - (pc > 7 ? 12 : 0) + (p.value (pChordOn) < 0.5f ? 24 : 0); p.uiNote (sounding, true); } }
    void mouseDrag (const MouseEvent& e) override { if (dragging < 0) return; const int d = -e.getDistanceFromDragStartY() / 9; const int k = ((jmax (0, startKey) + d) % 12 + 12) % 12; auto& p = host.proc(); if (d != 0 && ! moved) { moved = true; p.checkpoint(); } if (moved && k != p.meta.progKey[(size_t) dragging]) { p.meta.progKey[(size_t) dragging] = k; p.syncShared(); sound (k); } }
    void mouseUp (const MouseEvent&) override { sound (-1); dragging = -1; repaint(); }
};

// The big die, plus Deviance.
struct DicePanel : Component, Ticker
{
    Host& host; Click die; Bar dev; int face = 5; float spin = 0; bool small;
    DicePanel (Host& h, bool s) : host (h), die (h, "Dice: every unlocked module"), dev (h, pDeviance, col::mod), small (s)
    {
        host.addTicker (this); addAndMakeVisible (die); addAndMakeVisible (dev);
        die.draw = [this] (Graphics& g, Rectangle<float> r, bool o)
        {
            const float sz = small ? 24.0f : 46.0f; auto b = r.reduced (0.8f); g.setColour (o ? col::ink.brighter (0.22f) : col::ink); g.fillRoundedRectangle (b, small ? 8.0f : 14.0f); const auto d = Rectangle<float> (sz, sz).withCentre ({ b.getX() + (small ? 20.0f : 38.0f), b.getCentreY() });
            { Graphics::ScopedSaveState ss (g); g.addTransform (AffineTransform::rotation (spin * spin * 4.0f, d.getCentreX(), d.getCentreY())); g.setGradientFill (iridescent (d, 0.1f + spin, 1, 0.25f)); g.fillRoundedRectangle (d, sz * 0.22f); drawDie (g, d, Colours::transparentBlack, col::ink, face); }
            g.setColour (Colours::white); g.setFont (small ? bold (14) : display (23)); g.drawText ("Dice", b.withTrimmedLeft (small ? 39.0f : 74.0f), Justification::centredLeft, false);
        };
        die.onClick = [this] { spin = 1; face = 1 + Random::getSystemRandom().nextInt (6); host.proc().dice(); host.changed(); };
    }
    ~DicePanel() override { host.removeTicker (this); }
    void tick() override { if (spin > 0.01f && isShowing()) { spin *= 0.82f; if (spin <= 0.01f) spin = 0; die.repaint(); } }
    void resized() override { auto r = getLocalBounds(); die.setBounds (r.removeFromLeft (small ? 86 : 152)); r.removeFromLeft (small ? 12 : 22); if (small) { r.removeFromLeft (66); dev.setBounds (r.withSizeKeepingCentre (r.getWidth(), 12)); } else { r.removeFromTop (26); dev.setBounds (r.removeFromTop (20)); } }
    void paint (Graphics& g) override
    {
        const auto b = dev.getBounds().toFloat(); g.setColour (col::ink);
        if (small) { g.setFont (text (12)); g.drawText ("Deviance", Rectangle<float> (b.getX() - 66, 0, 62, (float) getHeight()), Justification::centredLeft, false); return; }
        g.setFont (bold (16)); g.drawText ("Deviance", Rectangle<float> (b.getX(), 0, 200, 24), Justification::centredLeft, false); g.drawText (valueText (pDeviance, dev.shownNorm), Rectangle<float> (b.getRight() - 80, 0, 80, 24), Justification::centredRight, false); g.setFont (text (11.5f)); g.setColour (col::soft); g.drawText ("Small variations", Rectangle<float> (b.getX(), b.getBottom() + 3, 160, 16), Justification::centredLeft, false); g.drawText ("Radical changes", Rectangle<float> (b.getRight() - 160, b.getBottom() + 3, 160, 16), Justification::centredRight, false);
    }
};

// One pill per module: click to lock it against Dice.
struct LockGrid : Component, Ticker
{
    Host& host; uint32 sig = 99999; int over = -1; static constexpr int cols = 5; LockGrid (Host& h) : host (h) { host.addTicker (this); setTitle ("Module locks"); } ~LockGrid() override { host.removeTicker (this); }
    static Colour colourOf (int m) { if (m >= MdSynth && m <= MdGrains) return col::layer[m - MdSynth]; if (m == MdModulation) return col::mod; if (m >= MdShimmer) return col::fx; if (m == MdMatter) return col::matter; return col::chord; }
    Rectangle<float> pill (int i) const { const float w = (float) getWidth() / cols, h = (float) getHeight() / 3; return Rectangle<float> ((float) (i % cols) * w, (float) (i / cols) * h, w, h).reduced (2.5f, 2.0f); }
    void tick() override { uint32 s = 0; for (int m = 0; m < kModules; ++m) if (host.proc().locks[(size_t) m]) s |= 1u << m; if (s != sig) { sig = s; repaint(); } }
    void paint (Graphics& g) override { for (int i = 0; i < 15; ++i) { const int m = MdChords + i; const auto r = pill (i); const bool l = host.proc().locks[(size_t) m]; const Colour c = colourOf (m); g.setColour (l ? c.withAlpha (0.30f) : Colours::white.withAlpha (over == i ? 0.9f : 0.5f)); g.fillRoundedRectangle (r, 6); if (l) { g.setColour (c); g.drawRoundedRectangle (r, 6, 1.4f); } drawLock (g, r.withWidth (20).translated (1, -1), l, col::ink); g.setColour (col::ink); g.setFont (text (11.5f)); g.drawFittedText (moduleNames[m], r.withTrimmedLeft (22).withTrimmedRight (2).toNearestInt(), Justification::centredLeft, 1, 0.75f); } }
    int at (Point<float> q) const { for (int i = 0; i < 15; ++i) if (pill (i).contains (q)) return i; return -1; }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.position); if (o != over) { over = o; repaint(); if (o >= 0) host.readout (String (moduleNames[MdChords + o]) + " lock", "Dice skips a locked module"); } }
    void mouseExit (const MouseEvent&) override { over = -1; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent& e) override { const int i = at (e.position); if (i >= 0) { auto& l = host.proc().locks[(size_t) (MdChords + i)]; l = ! l; repaint(); } }
};

struct PlayView : Component, Ticker
{
    Host& host; Stage stage; Knob sh, su, gl, sp; DicePanel dice; LockGrid locks; Progression prog; Keyboard keys; ModeSwitch mode;
    PlayView (Host& h, Spectrum& s) : host (h), stage (h, s, false), sh (h, pShimmer, "Shimmer", Colour (0xffff6fc4), true), su (h, pSugar, "Sugar", Colour (0xffffa63d), true), gl (h, pGlass, "Glass", Colour (0xff36c9e6), true), sp (h, pSpace, "Space", Colour (0xff6f7bff), true), dice (h, false), locks (h), prog (h), keys (h), mode (h)
    { for (Component* c : std::initializer_list<Component*> { &stage, &sh, &su, &gl, &sp, &dice, &locks, &prog, &keys, &mode }) addAndMakeVisible (c); host.addTicker (this); setInterceptsMouseClicks (false, true); }
    ~PlayView() override { host.removeTicker (this); }
    void resized() override
    {
        const int w = getWidth(); mode.setBounds (w - 48 - 140, 12, 140, 32); stage.setBounds (24, 6, w - 48, 452); const int k = 132, kh = 156; sh.setBounds (48, 74, k, kh); su.setBounds (48, 256, k, kh); gl.setBounds (w - 48 - k, 74, k, kh); sp.setBounds (w - 48 - k, 256, k, kh);
        auto r = getLocalBounds().reduced (24, 0).withTrimmedTop (466); auto a = r.removeFromTop (84); dice.setBounds (a.removeFromLeft (520).reduced (0, 6)); a.removeFromLeft (28); locks.setBounds (a.reduced (0, 2)); r.removeFromTop (8); prog.setBounds (r.removeFromTop (54)); r.removeFromTop (10); keys.setBounds (r.removeFromTop (78));
    }
    void tick() override
    {
        if (! isShowing()) return; auto& p = host.proc(); int k = -1; for (int i = 0; i < 128; ++i) if (p.engine.heldKeys[i].load()) k = i; if (k >= 0 && ! chordMode (p)) { StringArray n; for (int i = 0; i < 128 && n.size() < 6; ++i) if (p.engine.heldKeys[i].load()) n.add (keyName (p, i)); stage.chordText = n.joinIntoString (" "); }
        else if (k >= 0) stage.chordText = chordLabel (p, k % 12); else if (p.engine.activeVoices.load() == 0) stage.chordText = {};
    }
};
} // namespace prism::ui
