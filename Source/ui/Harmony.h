#pragma once
#include "Stage.h"

namespace prism::ui
{
inline bool chordMode (Processor& p) { return p.value (pChordOn) > 0.5f; }
inline String chordLabel (Processor& p, int pc) { return chordMode (p) ? String (chordName (pc, p.meta.chords[(size_t) pc], keyUsesFlats (p.meta.key, p.meta.scale))) : String (noteName (pc, keyUsesFlats (p.meta.key, p.meta.scale))); }
inline String keyName (Processor& p, int k) { return String (noteName (k % 12, keyUsesFlats (p.meta.key, p.meta.scale))) + String (k / 12 - 2); }

// Play mode: one key plays a chord, or one key plays one note.
struct ModeSwitch : Component, Ticker
{
    Host& host; bool chord = true; int over = -1; ModeSwitch (Host& h) : host (h) { host.addTicker (this); setTitle ("Play mode"); setBufferedToImage (true); } ~ModeSwitch() override { host.removeTicker (this); }
    void tick() override { const bool c = chordMode (host.proc()); if (c != chord) { chord = c; repaint(); } }
    void paint (Graphics& g) override { for (int i = 0; i < 2; ++i) { const auto r = getLocalBounds().toFloat().withWidth ((float) getWidth() * 0.5f).translated ((float) (i * getWidth()) * 0.5f, 0).reduced (1.5f, 0.8f); const Key k = chord == (i == 0) ? Key::Violet : Key::Dark; keycap (g, r, k, over == i); g.setColour (keyText (k)); g.setFont (text (13.5f)); g.drawText (i == 0 ? "Chords" : "Notes", r, Justification::centred, false); } }
    void mouseMove (const MouseEvent& e) override { const int o = e.x < getWidth() / 2 ? 0 : 1; if (o != over) { over = o; host.readout (o == 0 ? "Chords" : "Notes", o == 0 ? "One key plays a chord" : "One key plays one note"); repaint(); } }
    void mouseExit (const MouseEvent&) override { over = -1; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent& e) override { auto& q = host.proc().param (pChordOn); q.beginChangeGesture(); q.setValueNotifyingHost (e.x < getWidth() / 2 ? 1.0f : 0.0f); q.endChangeGesture(); tick(); host.changed(); }
};

struct Keyboard : Component, Ticker
{
    Host& host; int lo = 36, octs = 4, shift = 0, down = -1; uint32 sig = 1; std::array<float, 128> lit {};
    Keyboard (Host& h) : host (h) { host.addTicker (this); setTitle ("Keyboard"); setBufferedToImage (true); } ~Keyboard() override { host.removeTicker (this); if (down >= 0) host.proc().uiNote (down, false); }
    static bool black (int k) { const int c = k % 12; return c == 1 || c == 3 || c == 6 || c == 8 || c == 10; }
    Rectangle<float> keyRect (int k) const
    {
        static const float wx[12] = { 0, 0.62f, 1, 1.72f, 2, 3, 3.60f, 4, 4.67f, 5, 5.74f, 6 }; const float w = (float) getWidth() / (float) (octs * 7), x = ((float) ((k - lo) / 12) * 7 + wx[k % 12]) * w; return black (k) ? Rectangle<float> (x, 0, w * 0.64f, (float) getHeight() * 0.58f) : Rectangle<float> (x, 0, w, (float) getHeight());
    }
    int keyAt (Point<float> q) const { for (int b = 1; b >= 0; --b) for (int k = lo; k < lo + octs * 12; ++k) if (black (k) == (b == 1) && keyRect (k).contains (q)) return k; return -1; }
    void tick() override { if (! isShowing()) return; const int want = jlimit (0, 72, (chordMode (host.proc()) ? 36 : 48) + shift * 12); if (want != lo) { press (-1, 0); lo = want; } uint32 s = 7; auto& e = host.proc().engine; for (int k = 0; k < 128; ++k) { const float t = jmin (1.0f, e.toneLevel[k].load() * 7.0f); auto& gk = lit[(size_t) k]; gk = jmax (t, gk * 0.81f); s = s * 31 + (uint32) (gk * 12) + (uint32) e.heldKeys[k].load() * 77; } s = s * 31 + host.proc().revision.load() + (uint32) lo * 3 + (host.proc().value (pChordOn) > 0.5f ? 1u : 0u); if (s != sig) { sig = s; repaint(); } }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); const auto all = getLocalBounds().toFloat(); g.setColour (col::rim); g.fillRoundedRectangle (all, 6); g.reduceClipRegion (rounded (all.reduced (1.5f), 5));
        for (int b = 0; b < 2; ++b) for (int k = lo; k < lo + octs * 12; ++k)
        {
            if (black (k) != (b == 1)) continue; const auto r = keyRect (k).reduced (0.9f, 0); const bool held = p.engine.heldKeys[k].load() != 0; const float gl = lit[(size_t) k]; const float bot = r.getBottom() - (b ? 0 : 3.0f);
            if (b == 0)
            {
                g.setColour (Colour (0xffaebdd4)); g.fillRoundedRectangle (r.getX(), -6, r.getWidth(), r.getBottom() + 5, 4); g.setGradientFill (ColourGradient (Colour (0xffd3dded), 0, 0, Colour (0xfff4f8ff), 0, bot, false)); g.fillRoundedRectangle (r.getX(), -6, r.getWidth(), bot + 6 - (held ? 0.0f : 1.5f), 4);
                if (held) { g.setGradientFill (ColourGradient (col::violet.withAlpha (0.05f), 0, 0, col::violet.withAlpha (0.45f), 0, bot, false)); g.fillRoundedRectangle (r.getX(), -6, r.getWidth(), bot + 6, 4); }
            }
            else
            {
                g.setColour (Colour (0xff3d4e6e).withAlpha (0.35f)); g.fillRoundedRectangle (r.getX() - 0.5f, -6, r.getWidth() + 2.5f, r.getBottom() + 10, 4); g.setColour (col::rim); g.fillRoundedRectangle (r.getX(), -6, r.getWidth(), r.getBottom() + 6, 4); g.setGradientFill (ColourGradient (Colour (0xff272d49), 0, 0, Colour (held ? 0xff5a45c8 : 0xff383f60), 0, r.getBottom(), false)); g.fillRoundedRectangle (r.getX() + 1.8f, -6, r.getWidth() - 3.6f, r.getBottom() + (held ? 4.0f : 1.5f), 3.5f);
            }
            if (gl > 0.03f) { const auto q = Rectangle<float> (r.getWidth() * (b ? 0.44f : 0.5f), 3).withCentre ({ r.getCentreX(), b ? r.getBottom() - 11 : bot - 10 }); const Colour c = b ? col::teal : col::violet; g.setColour (c.withAlpha (0.25f * gl)); g.fillRoundedRectangle (q.expanded (4, 3), 4); g.setColour (c.withAlpha (0.3f + 0.7f * gl)); g.fillRoundedRectangle (q, 1.5f); }
            if (b == 0) { g.setColour (held ? col::ink : col::soft); g.setFont (text (11)); g.drawFittedText (! chordMode (p) && k % 12 == 0 ? keyName (p, k) : chordLabel (p, k % 12), r.withTop (bot - 31).withHeight (16).reduced (1, 0).toNearestInt(), Justification::centred, 1, 0.68f); }
        }
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.30f), 0, 0, Colours::black.withAlpha (0.0f), 0, 9, false)); g.fillRect (0, 0, getWidth(), 9);
    }
    void press (int k, float y) { if (k == down) return; auto& p = host.proc(); if (down >= 0) p.uiNote (down, false); down = k; if (k >= 0) { const auto r = keyRect (k); p.uiNote (k, true, jlimit (0.35f, 1.0f, 0.45f + 0.6f * y / r.getHeight())); host.readout (keyName (p, k), chordMode (p) ? chordLabel (p, k % 12) : String()); } }
    void mouseDown (const MouseEvent& e) override { press (keyAt (e.position), e.position.y); }
    void mouseDrag (const MouseEvent& e) override { press (keyAt (e.position), e.position.y); }
    void mouseUp (const MouseEvent&) override { press (-1, 0); host.readout ({}, {}); }
    void mouseMove (const MouseEvent& e) override { const int k = keyAt (e.position); if (k >= 0) host.readout (keyName (host.proc(), k), chordMode (host.proc()) ? chordLabel (host.proc(), k % 12) : String()); }
    void mouseExit (const MouseEvent&) override { host.readout ({}, {}); }
};

// Pitch wheel (springs back) and modulation wheel.
struct Wheel : Component, Ticker
{
    Host& host; bool bend; float v = 0, start = 0; bool held = false; Wheel (Host& h, bool b) : host (h), bend (b) { host.addTicker (this); setTitle (b ? "Pitch wheel" : "Mod wheel"); setBufferedToImage (true); setMouseCursor (MouseCursor::UpDownResizeCursor); } ~Wheel() override { host.removeTicker (this); }
    void send() { auto& e = host.proc().engine; if (bend) e.pitchBend (v); else e.wheel (v); host.readout (bend ? "Pitch bend" : "Mod wheel", bend ? String (v * host.proc().value (pBend), 2) + " st" : String (roundToInt (v * 100)) + "%"); repaint(); }
    void tick() override { if (bend && ! held && v != 0) { v = std::abs (v) < 0.01f ? 0 : v * 0.49f; host.proc().engine.pitchBend (v); repaint(); } }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().withTrimmedBottom (16).reduced (3, 1); g.setColour (Colours::white.withAlpha (0.95f)); g.fillRoundedRectangle (r.translated (0, 1.2f), 7); g.setColour (col::rim); g.fillRoundedRectangle (r, 7); const float t = bend ? (v + 1) * 0.5f : v; const auto q = r.reduced (3); const int N = 13; for (int i = 0; i < N; ++i) { const float a = ((float) i / N + t * 0.45f), s = std::fmod (a, 1.0f), y = q.getY() + s * q.getHeight(), k = 1 - std::abs (s * 2 - 1); g.setColour (mix (col::darker, Colour (0xff4a5378), k)); g.fillRect (q.getX() + 2, y, q.getWidth() - 4, 1.4f + 1.6f * k); }
        const float y = q.getBottom() - 5 - t * (q.getHeight() - 10); const Colour c = bend ? col::violet : col::teal; g.setColour (c.withAlpha (0.25f)); g.fillRoundedRectangle (q.getX(), y - 5, q.getWidth(), 10, 4); g.setColour (c.brighter (0.2f)); g.fillRoundedRectangle (q.getX() + 2, y - 1.5f, q.getWidth() - 4, 3, 1.5f); g.setColour (col::soft); g.setFont (text (11.5f)); g.drawText (bend ? "Bend" : "Mod", getLocalBounds().removeFromBottom (15), Justification::centred, false);
    }
    void mouseDown (const MouseEvent&) override { held = true; start = v; } void mouseDrag (const MouseEvent& e) override { v = jlimit (bend ? -1.0f : 0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / ((float) getHeight() * (bend ? 0.4f : 0.7f))); send(); } void mouseUp (const MouseEvent&) override { held = false; host.readout ({}, {}); }
};

// Chip that drags a MIDI file out to the host's arrangement.
struct MidiChip : Component
{
    Host& host; bool captureChip; bool sent = false, over = false; MidiChip (Host& h, bool c) : host (h), captureChip (c) { setMouseCursor (MouseCursor::DraggingHandCursor); setTitle (c ? "Drag last played as MIDI" : "Drag progression as MIDI"); setBufferedToImage (true); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.8f); keycap (g, r, Key::Dark, over); g.setColour (over ? col::teal : col::dim); for (int y = 0; y < 3; ++y) for (int x = 0; x < 2; ++x) g.fillEllipse (r.getX() + 9 + (float) x * 4.6f, r.getCentreY() - 6 + (float) y * 4.7f, 2.2f, 2.2f); g.setColour (col::lit); g.setFont (text (12.5f)); g.drawFittedText (captureChip ? "Drag last played" : "Drag progression", r.withTrimmedLeft (23).toNearestInt(), Justification::centredLeft, 1, 0.8f);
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
        play.draw = [this] (Graphics& g, Rectangle<float> r, bool o) { const auto c = r.withSizeKeepingCentre (52, 50); keycap (g, c, playing ? Key::Active : Key::Dark, o, false, col::amber, 7); g.setColour (Colour (0xffe6ebfa)); if (playing) g.fillRoundedRectangle (c.withSizeKeepingCentre (15, 15), 2); else { Path t; t.addTriangle (c.getCentreX() - 6, c.getCentreY() - 9, c.getCentreX() - 6, c.getCentreY() + 9, c.getCentreX() + 10, c.getCentreY()); g.fillPath (t); } };
    }
    ~Progression() override { host.removeTicker (this); }
    void tick() override { if (! isShowing()) return; auto& p = host.proc(); const int s = p.progressionStep(); const uint32 r = p.revision.load(); const bool pl = p.progressionPlaying(); if (s != step || r != rev || pl != playing) { step = s; rev = r; playing = pl; repaint(); play.repaint(); } }
    void resized() override { auto r = getLocalBounds(); play.setBounds (r.removeFromLeft (58)); auto c = r.removeFromRight (142); cap.setBounds (c.removeFromBottom (getHeight() / 2 - 2)); chip.setBounds (c.removeFromTop (getHeight() / 2 - 2)); }
    Rectangle<float> cell (int i) const { auto r = getLocalBounds().withTrimmedLeft (66).withTrimmedRight (150).toFloat(); const auto& l = host.proc().meta.progLen; float tot = 0, at = 0; for (int v : l) tot += (float) std::max (1, v); for (int k = 0; k < i; ++k) at += (float) std::max (1, l[(size_t) k]); return { r.getX() + at / tot * r.getWidth(), r.getY(), (float) std::max (1, l[(size_t) i]) / tot * r.getWidth(), r.getHeight() }; }
    int cellAt (Point<float> q) const { for (int i = 0; i < kProg; ++i) if (cell (i).contains (q)) return i; return -1; }
    void paint (Graphics& g) override
    {
        auto& p = host.proc(); for (int i = 0; i < kProg; ++i)
        {
            const auto r = cell (i).reduced (2, 2.5f); const int k = p.meta.progKey[(size_t) i]; const bool on = i == step; keycap (g, r, on ? Key::Active : Key::Dark, i == dragging, false, col::amber, 6);
            g.setColour (k < 0 ? col::dim : col::lit); g.setFont (text (15)); g.drawFittedText (k < 0 ? String ("Rest") : chordLabel (p, k), r.reduced (4, 0).withTrimmedBottom (r.getHeight() * 0.32f).toNearestInt(), Justification::centred, 1, 0.6f); g.setColour (col::dim); g.setFont (text (11)); const int b = p.meta.progLen[(size_t) i]; g.drawFittedText (r.getWidth() < 52 ? String (b) : String (b) + (b == 1 ? " beat" : " beats"), r.withTrimmedTop (r.getHeight() * 0.56f).withTrimmedBottom (4).toNearestInt(), Justification::centred, 1, 0.8f);
        }
    }
    void mouseMove (const MouseEvent& e) override { if (cellAt (e.position) >= 0) host.readout ("Progression", "Drag to change, right-click for length"); }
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

// The dice, how far they may go, and what kind of sound they look for. Past rolls stay one click away.
struct DicePanel : Component, Ticker
{
    Host& host; Click die, back, fwd; Fader dev; Stepper character; int face = 5; float spin = 0, lamp = 0; bool small; int n = -1, at = -1;
    DicePanel (Host& h, bool s) : host (h), die (h, "Dice", "Every unlocked module"), back (h, "Previous roll"), fwd (h, "Next roll"), dev (h, pDeviance, col::violet), character (h, pCharacter, s ? String() : String ("Look for")), small (s)
    {
        host.addTicker (this); for (Component* c : std::initializer_list<Component*> { &die, &dev, &character, &back, &fwd }) addAndMakeVisible (c);
        die.draw = [this] (Graphics& g, Rectangle<float> r, bool o)
        {
            const auto b = r.reduced (small ? 1.0f : 3.0f); const float rad = small ? 6.0f : 13.0f; if (! small) { g.setColour (Colours::white.withAlpha (0.9f)); g.fillRoundedRectangle (b.expanded (2.5f).translated (0, 1), rad + 2); g.setColour (col::groove); g.fillRoundedRectangle (b.expanded (2.5f), rad + 2); }
            g.setGradientFill (ColourGradient (Colour (o ? 0xff343b5c : 0xff2b3150), b.getX(), b.getY(), Colour (0xff1f2439), b.getX(), b.getBottom(), false)); g.fillRoundedRectangle (b, rad); const float sz = small ? 17.0f : 40.0f; const auto d = Rectangle<float> (sz, sz).withCentre (small ? Point<float> (b.getX() + 18, b.getCentreY()) : b.getCentre().translated (0, 3));
            { Graphics::ScopedSaveState ss (g); g.addTransform (AffineTransform::rotation (spin * spin * 4.0f, d.getCentreX(), d.getCentreY())); drawDie (g, d, Colour (0xffeef3fd), col::dark, face); } if (small) { g.setColour (col::lit); g.setFont (text (13.5f)); g.drawText ("Dice", b.withTrimmedLeft (34), Justification::centredLeft, false); } else led (g, b.getTopRight().translated (-13, 13), col::amber, 0.35f + 0.65f * lamp, 3.6f);
        };
        die.onClick = [this] { spin = lamp = 1; face = 1 + Random::getSystemRandom().nextInt (6); host.proc().dice(); host.changed(); if (host.proc().settings().getBoolValue ("audition", true) && host.proc().engine.activeVoices.load() == 0) { host.proc().uiNote (60, true); Timer::callAfterDelay (260, [q = Component::SafePointer<DicePanel> (this)] { if (q != nullptr) q->host.proc().uiNote (60, false); }); } };
        auto arrow = [this] (int d) { return [this, d] (Graphics& g, Rectangle<float> r, bool o) { auto& p = host.proc(); const bool on = d < 0 ? p.rollIndex() > 0 : p.rollIndex() < p.rollCount() - 1; keycap (g, r.reduced (0.8f), Key::Dark, o && on, false, col::violet, 4); chevron (g, r.getCentre(), (float) d, 0, on ? col::lit : col::dim.withAlpha (0.5f), 3.8f); }; }; back.draw = arrow (-1); fwd.draw = arrow (1); back.onClick = [this] { host.proc().recallRoll (host.proc().rollIndex() - 1); host.changed(); }; fwd.onClick = [this] { host.proc().recallRoll (host.proc().rollIndex() + 1); host.changed(); };
    }
    ~DicePanel() override { host.removeTicker (this); }
    void tick() override { if (! isShowing()) return; if (spin > 0.01f || lamp > 0.01f) { spin = spin > 0.01f ? spin * 0.81f : 0; lamp = lamp > 0.01f ? lamp * 0.90f : 0; die.repaint(); } auto& p = host.proc(); if (p.rollCount() != n || p.rollIndex() != at) { n = p.rollCount(); at = p.rollIndex(); repaint(); } }
    void resized() override
    {
        auto r = getLocalBounds(); if (small) { die.setBounds (r.removeFromLeft (82)); r.removeFromLeft (8); back.setBounds (r.removeFromLeft (24)); r.removeFromLeft (2); fwd.setBounds (r.removeFromLeft (24)); r.removeFromLeft (10); character.setBounds (r.removeFromRight (112).reduced (0, 2)); r.removeFromRight (12); r.removeFromLeft (58); dev.setBounds (r.reduced (0, 4)); return; }
        r = r.reduced (12, 10); die.setBounds (r.removeFromLeft (r.getHeight())); r.removeFromLeft (20); auto q = r.removeFromRight (142); character.setBounds (q.removeFromTop (42)); q.removeFromTop (12); back.setBounds (q.removeFromLeft (28).withHeight (26)); fwd.setBounds (q.removeFromRight (28).withHeight (26)); r.removeFromRight (20); dev.setBounds (r.withTrimmedTop (26).withHeight (24));
    }
    void paint (Graphics& g) override
    {
        const auto b = dev.getBounds().toFloat(); if (small) { g.setColour (col::ink); g.setFont (text (12.5f)); g.drawText ("Deviance", Rectangle<float> (b.getX() - 58, 0, 56, (float) getHeight()), Justification::centredLeft, false); return; }
        plate (g, getLocalBounds().toFloat().reduced (1)); g.setColour (col::ink); g.setFont (text (15)); g.drawText ("Deviance", Rectangle<float> (b.getX(), 12, 200, 20), Justification::centredLeft, false); g.drawText (valueText (pDeviance, host.proc().norm (pDeviance)), Rectangle<float> (b.getRight() - 80, 12, 80, 20), Justification::centredRight, false); g.setFont (text (12)); g.setColour (col::soft); g.drawText ("Small variations", Rectangle<float> (b.getX(), b.getBottom() + 3, 160, 16), Justification::centredLeft, false); g.drawText ("Radical changes", Rectangle<float> (b.getRight() - 160, b.getBottom() + 3, 160, 16), Justification::centredRight, false);
        g.setColour (col::ink); g.setFont (text (12.5f)); g.drawText (n <= 0 ? String ("No rolls") : "Roll " + String (at + 1) + " of " + String (n), Rectangle<int>::leftTopRightBottom (back.getRight(), back.getY(), fwd.getX(), back.getBottom()), Justification::centred, false);
    }
};

// One key per module: click to lock it against Dice. The lamp is lit while the module is open.
struct LockGrid : Component, Ticker
{
    Host& host; uint32 sig = 99999; int over = -1; static constexpr int cols = 5, count = 20; LockGrid (Host& h) : host (h) { host.addTicker (this); setTitle ("Module locks"); setBufferedToImage (true); } ~LockGrid() override { host.removeTicker (this); }
    static int moduleAt (int i) { static const int m[count] = { MdSynth, MdPluck, MdBass, MdVocal, MdBells, MdGrains, MdMatter, MdFilter, MdStack, MdModulation, MdChords, MdArp, MdShimmer, MdDelay, MdOtt, MdSaturation, MdChorus, MdEq, MdGlitch, MdCrush }; return m[i]; }
    static const char* shortName (int m) { return m == MdShimmer ? "Shimmer" : m == MdOtt ? "Multiband" : m == MdDelay ? "Delay" : m == MdArp ? "Arp" : m == MdModulation ? "Modulation" : moduleNames[m]; }
    Rectangle<float> pill (int i) const { const auto a = getLocalBounds().toFloat().reduced (9, 8); const float w = a.getWidth() / cols, h = a.getHeight() / 4; return Rectangle<float> (a.getX() + (float) (i % cols) * w, a.getY() + (float) (i / cols) * h, w, h).reduced (2, 1.6f); }
    void tick() override { uint32 s = 0; for (int m = 0; m < kModules; ++m) if (host.proc().locks[(size_t) m]) s |= 1u << m; if (s != sig) { sig = s; repaint(); } }
    void paint (Graphics& g) override { plate (g, getLocalBounds().toFloat().reduced (1)); for (int i = 0; i < count; ++i) { const int m = moduleAt (i); const auto r = pill (i); const bool l = host.proc().locks[(size_t) m]; const Key k = l ? Key::Violet : Key::Pale; keycap (g, r, k, over == i, false, col::violet, 4.5f); drawLock (g, { r.getX() + 13, r.getCentreY() - 0.5f }, l, l ? Colours::white : col::faint); g.setColour (keyText (k)); g.setFont (text (12)); g.drawFittedText (shortName (m), r.withTrimmedLeft (23).toNearestInt(), Justification::centredLeft, 1, 0.8f); } }
    int at (Point<float> q) const { for (int i = 0; i < count; ++i) if (pill (i).contains (q)) return i; return -1; }
    void mouseMove (const MouseEvent& e) override { const int o = at (e.position); if (o != over) { over = o; repaint(); if (o >= 0) host.readout (String (moduleNames[moduleAt (o)]) + " lock", "Dice skips a locked module"); } }
    void mouseExit (const MouseEvent&) override { over = -1; host.readout ({}, {}); repaint(); }
    void mouseDown (const MouseEvent& e) override { const int i = at (e.position); if (i < 0) return; auto& k = host.proc().locks; const int m = moduleAt (i); if (e.mods.isPopupMenu() || e.mods.isAltDown()) { bool alone = true; for (int j = 0; j < count; ++j) if (moduleAt (j) != m && ! k[(size_t) moduleAt (j)]) alone = false; for (int j = 0; j < count; ++j) k[(size_t) moduleAt (j)] = alone ? false : moduleAt (j) != m; } else k[(size_t) m] = ! k[(size_t) m]; repaint(); }
};

// Two backlit needle meters with the ballistics of a VU meter: 300 ms to full scale.
struct Meters : Component, Ticker
{
    Host& host; float v[2] { 0, 0 }, hold[2] { 0, 0 }, shown[2] { -1, -1 }; Meters (Host& h) : host (h) { host.addTicker (this); setTitle ("Output level"); setBufferedToImage (true); } ~Meters() override { host.removeTicker (this); }
    void tick() override { if (! isShowing()) return; bool ch = false; for (int i = 0; i < 2; ++i) { const float pk = host.proc().peak[i].load(), x = jlimit (0.0f, 1.08f, (gainToDb (pk) + 40) / 43); v[i] += (x - v[i]) * (x > v[i] ? 0.39f : 0.10f); hold[i] = pk > 0.98f ? 1.0f : hold[i] * 0.94f; if (std::abs (v[i] - shown[i]) > 0.002f) { shown[i] = v[i]; ch = true; } } if (ch) repaint(); }
    void paint (Graphics& g) override
    {
        plate (g, getLocalBounds().toFloat().reduced (1)); const float w = ((float) getWidth() - 30) / 2; for (int i = 0; i < 2; ++i)
        {
            const auto r = Rectangle<float> (12 + (float) i * (w + 6), 9, w, (float) getHeight() - 20); const float in = w * 0.13f; auto shape = [&] (float d) { Path p; p.addPolygon ({}, 3, 0); p.clear(); p.startNewSubPath (r.getX() + d, r.getY() + d); p.lineTo (r.getRight() - d, r.getY() + d); p.lineTo (r.getRight() - in - d * 0.8f, r.getBottom() - d); p.lineTo (r.getX() + in + d * 0.8f, r.getBottom() - d); p.closeSubPath(); return p.createPathWithRoundedCorners (6); };
            g.setColour (Colours::white.withAlpha (0.95f)); g.fillPath (shape (-1), AffineTransform::translation (0, 1.4f)); g.setColour (col::rim); g.fillPath (shape (0)); const auto face = shape (2.6f); const float warm = 0.45f + 0.55f * jmin (1.0f, v[i]); ColourGradient q (Colour (0xff2a2d52), 0, r.getY(), Colour (0xffffd84a).withMultipliedBrightness (warm), 0, r.getBottom(), false); q.addColour (0.45, Colour (0xff6b3a55).withMultipliedBrightness (0.55f + 0.45f * warm)); q.addColour (0.76, Colour (0xfff08030).withMultipliedBrightness (warm)); g.setGradientFill (q); g.fillPath (face);
            const Point<float> o (r.getCentreX(), r.getBottom() + 14); const float R = r.getHeight() - 6; auto on = [&] (float t, float rad) { const float a = (t - 0.5f) * 0.74f; return Point<float> (o.x + std::sin (a) * rad, o.y - std::cos (a) * rad); }; Path sc, red; for (int k = 0; k <= 20; ++k) { const auto a = on ((float) k / 20, R); k ? sc.lineTo (a) : sc.startNewSubPath (a); if (k >= 18) k == 18 ? red.startNewSubPath (a) : red.lineTo (a); } g.setColour (Colours::white.withAlpha (0.7f)); g.strokePath (sc, PathStrokeType (0.9f)); g.setColour (Colour (0xffff5a5a)); g.strokePath (red, PathStrokeType (2.6f));
            static const int db[] = { -40, -20, 0 }; for (int k = 0; k <= 8; ++k) { const float t = (float) k * 5 / 43; g.setColour (Colours::white.withAlpha (0.5f)); g.drawLine ({ on (t, R), on (t, R + 2.5f) }, 0.8f); } g.setFont (text (9.5f)); for (int d : db) { const float t = (float) (d + 40) / 43; g.setColour (Colours::white.withAlpha (0.75f)); g.drawLine ({ on (t, R), on (t, R + 4) }, 0.9f); const auto l = on (t, R - 8); g.drawText (String (d), Rectangle<float> (20, 10).withCentre (l), Justification::centred, false); }
            { Graphics::ScopedSaveState s (g); g.reduceClipRegion (face); g.setColour (Colour (0xff161a2b)); g.drawLine ({ on (v[i], 10), on (v[i], R + 5) }, 1.5f); } if (hold[i] > 0.05f) led (g, { r.getX() + 11, r.getY() + 10 }, col::coral, hold[i], 2.2f); g.setColour (Colour (0xff161a2b).withAlpha (0.8f)); g.setFont (text (11)); g.drawText (i ? "R" : "L", Rectangle<float> (r.getX() + in + 7, r.getBottom() - 18, 14, 14), Justification::centredLeft, false);
        }
    }
};

struct PlayView : Component, Ticker
{
    Host& host; Stage stage; Knob sh, su, gl, sp; DicePanel dice; LockGrid locks; Meters meters; Progression prog; Keyboard keys; ModeSwitch mode; Wheel bend, mod; Toggle hold, arp; Click down, up;
    PlayView (Host& h, Spectrum& s) : host (h), stage (h, s, false), sh (h, pShimmer, "Shimmer", col::amber, KnobStyle::Large), su (h, pSugar, "Sugar", col::amber, KnobStyle::Large), gl (h, pGlass, "Glass", col::amber, KnobStyle::Large), sp (h, pSpace, "Space", col::amber, KnobStyle::Large), dice (h, false), locks (h), meters (h), prog (h), keys (h), mode (h), bend (h, true), mod (h, false), hold (h, pHold, "Hold"), arp (h, pArOn, "Arpeggiator"), down (h, "Keyboard down an octave"), up (h, "Keyboard up an octave")
    {
        for (Component* c : std::initializer_list<Component*> { &stage, &sh, &su, &gl, &sp, &dice, &locks, &meters, &prog, &keys, &mode, &bend, &mod, &hold, &arp, &down, &up }) addAndMakeVisible (c); host.addTicker (this); setInterceptsMouseClicks (false, true);
        auto oct = [this] (int d) { return [d, this] (Graphics& g, Rectangle<float> r, bool o) { const bool on = d < 0 ? keys.shift > -3 : keys.shift < 2; keycap (g, r.reduced (0.8f), Key::Dark, o && on, false, col::violet, 4); chevron (g, r.getCentre(), (float) d, 0, on ? col::lit : col::dim.withAlpha (0.5f), 3.8f); }; }; down.draw = oct (-1); up.draw = oct (1); down.onClick = [this] { keys.shift = jmax (-3, keys.shift - 1); repaint(); up.repaint(); }; up.onClick = [this] { keys.shift = jmin (2, keys.shift + 1); repaint(); down.repaint(); };
    }
    ~PlayView() override { host.removeTicker (this); }
    static Rectangle<int> device() { return { 212, 4, W - 424, 468 }; }
    void resized() override
    {
        const auto d = device(); stage.setBounds (d.getX() + 11, d.getY() + 11, d.getWidth() - 22, 384); prog.setBounds (d.getX() + 14, d.getBottom() - 65, d.getWidth() - 28, 56); const int k = 172, kh = 206; sh.setBounds (22, 14, k, kh); su.setBounds (22, 246, k, kh); gl.setBounds (W - 22 - k, 14, k, kh); sp.setBounds (W - 22 - k, 246, k, kh);
        dice.setBounds (20, 482, 566, 106); meters.setBounds (594, 482, 190, 106); locks.setBounds (792, 482, W - 812, 106); mode.setBounds (32, 606, 164, 30); hold.setBounds (34, 646, 80, 24); arp.setBounds (34, 674, 130, 24); down.setBounds (32, 708, 28, 26); up.setBounds (168, 708, 28, 26); bend.setBounds (208, 604, 34, 160); mod.setBounds (246, 604, 34, 160); keys.setBounds (292, 604, W - 312 - 12, 158);
    }
    void paint (Graphics& g) override
    {
        cache.draw (g, *this, [this] (Graphics& q) { fixedArt (q); }); g.setColour (col::ink); g.setFont (text (12.5f)); const int o = keys.shift; g.drawText ("Octave " + String (o > 0 ? "+" : "") + String (o), Rectangle<int> (60, 708, 108, 26), Justification::centred, false);
    }
    PaintCache cache; void fixedArt (Graphics& g)
    {
        const auto d = device().toFloat(); DropShadow (Colour (0xff4a5f80).withAlpha (0.28f), 18, { 0, 9 }).drawForPath (g, rounded (d.reduced (3), 20)); g.setColour (Colours::white); g.fillRoundedRectangle (d.expanded (1.5f).translated (0, 0.8f), 21); darkPlate (g, d, 20); g.setColour (col::rim); g.fillRoundedRectangle (stage.getBounds().toFloat().expanded (1.6f), 15.5f);
        for (float x : { d.getX() + 158, d.getRight() - 172 }) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (x, d.getBottom() - 60, 1.6f, 46, 1); g.setColour (Colours::white.withAlpha (0.06f)); g.fillRect (x + 1.8f, d.getBottom() - 59, 0.8f, 44.0f); }
        plate (g, Rectangle<float> (20, 596, (float) W - 40, 178)); 
    }
    void tick() override
    {
        if (! isShowing()) return; auto& p = host.proc(); int k = -1; for (int i = 0; i < 128; ++i) if (p.engine.heldKeys[i].load()) k = i; if (k >= 0 && ! chordMode (p)) { StringArray n; for (int i = 0; i < 128 && n.size() < 6; ++i) if (p.engine.heldKeys[i].load()) n.add (keyName (p, i)); stage.chordText = n.joinIntoString ("  "); }
        else if (k >= 0) stage.chordText = chordLabel (p, k % 12); else if (p.engine.activeVoices.load() == 0) stage.chordText = {};
    }
};
} // namespace prism::ui
