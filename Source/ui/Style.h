#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include "BinaryData.h"
#include "../PluginProcessor.h"

namespace prism::ui
{
using namespace juce;
constexpr int W = 1320, H = 840;

// A pale machined body holds near-black indigo displays. Colour appears only where something is live.
namespace col
{
const Colour ink { 0xff353d5a }, soft { 0xff5a6687 }, faint { 0xff98a6c1 }, body { 0xffe6edf8 }, hi { 0xfff6faff }, groove { 0xffcbd7e8 }, shade { 0xffb9c7db }, tile { 0xffd5dfef }, tab { 0xffcfdaec };
const Colour dark { 0xff2b3150 }, darker { 0xff1c2036 }, rim { 0xff10131f }, glass { 0xff181c30 }, glassTop { 0xff20264a };
const Colour lit { 0xffdce3f8 }, dim { 0xff8b95bb }, line { 0xff39415f };
const Colour violet { 0xff7c5cff }, teal { 0xff6ff0dc }, coral { 0xffff6b6b }, lime { 0xffe4ee8a }, magenta { 0xffff56c4 }, blue { 0xff4a6cff }, amber { 0xffffb13d }, orange { 0xffff8038 };
const Colour mod = teal;
const Colour layer[kColumns] = { Colour (0xff9b80ff), coral, Colour (0xff5b82ff), magenta, teal, lime };
}

struct Fonts { Typeface::Ptr coda = Typeface::createSystemTypefaceFor (BinaryData::Coda_ttf, (size_t) BinaryData::Coda_ttfSize); };
inline Fonts& fonts() { static SharedResourcePointer<Fonts> f; return *f; }
inline Font text (float h) { return Font (FontOptions (fonts().coda).withPointHeight (h).withKerningFactor (-0.012f)); }
inline float textWidth (const Font& f, const String& s) { return GlyphArrangement::getStringWidth (f, s); }

// Pictures that are costly to draw (shadows, dished caps) are drawn once per size and pixel density.
struct Sprites { std::map<String, Image> m; };
inline Image sprite (const String& key, int w, int h, float scale, const std::function<void (Graphics&)>& paint)
{
    static SharedResourcePointer<Sprites> s; const float q = jlimit (1.0f, 4.0f, std::ceil (scale * 2) * 0.5f); auto& im = s->m[key + "/" + String (w) + "x" + String (h) + "@" + String (q, 1)];
    if (! im.isValid()) { im = Image (Image::ARGB, roundToInt ((float) w * q), roundToInt ((float) h * q), true, NativeImageType()); Graphics g (im); g.addTransform (AffineTransform::scale (q)); paint (g); } return im;
}
inline void drawSprite (Graphics& g, const String& key, Rectangle<float> r, const std::function<void (Graphics&)>& paint)
{ g.setOpacity (1.0f); g.drawImage (sprite (key, roundToInt (r.getWidth()), roundToInt (r.getHeight()), g.getInternalContext().getPhysicalPixelScaleFactor(), paint), r); }

// A component's fixed artwork, drawn once and then copied. Call reset() when it must change.
struct PaintCache
{
    Image im; float q = 0; void reset() { im = {}; }
    void draw (Graphics& g, Component& c, const std::function<void (Graphics&)>& paint)
    {
        const float s = jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); const int w = roundToInt (std::ceil ((float) c.getWidth() * s)), h = roundToInt (std::ceil ((float) c.getHeight() * s)); if (w < 1 || h < 1) return;
        if (! im.isValid() || q != s || im.getWidth() != w || im.getHeight() != h) { q = s; im = Image (Image::ARGB, w, h, true, NativeImageType()); Graphics k (im); k.addTransform (AffineTransform::scale (s)); paint (k); }
        g.setOpacity (1.0f); g.drawImageTransformed (im, AffineTransform::scale (1.0f / s));
    }
};

inline Path rounded (Rectangle<float> r, float rad, bool tl = true, bool tr = true, bool bl = true, bool br = true) { Path p; p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), rad, rad, tl, tr, bl, br); return p; }
inline Colour mix (Colour a, Colour b, float t) { return a.interpolatedWith (b, jlimit (0.0f, 1.0f, t)); }

// ---- body parts -----------------------------------------------------------------------------------
inline void seam (Graphics& g, Rectangle<float> r)      // a milled groove
{
    const bool v = r.getHeight() > r.getWidth(); g.setColour (col::groove); g.fillRoundedRectangle (r, jmin (r.getWidth(), r.getHeight()) * 0.5f); g.setColour (col::hi.withAlpha (0.9f));
    if (v) g.fillRect (r.getRight() - 0.4f, r.getY() + 1, 0.9f, r.getHeight() - 2); else g.fillRect (r.getX() + 1, r.getBottom() - 0.4f, r.getWidth() - 2, 0.9f);
}
inline void plate (Graphics& g, Rectangle<float> r, float rad = 9)      // a panel set into the body
{
    const auto p = rounded (r, rad); g.setColour (Colours::white.withAlpha (0.95f)); g.fillPath (p, AffineTransform::translation (0, 1.2f)); g.setColour (col::shade.withAlpha (0.75f)); g.fillPath (p, AffineTransform::translation (0, -0.8f));
    g.setGradientFill (ColourGradient (Colour (0xffeaf1fb), r.getX(), r.getY(), Colour (0xffdbe5f2), r.getX(), r.getBottom(), false)); g.fillPath (p);
}
inline void screw (Graphics& g, Point<float> c, float rad = 4.5f)
{
    g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (rad * 2 + 2, rad * 2 + 2).withCentre (c.translated (0, 0.8f))); g.setColour (col::groove.darker (0.05f)); g.fillEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (c)); g.setColour (col::shade); Path s; s.addPolygon (c, 6, rad * 0.62f, 0.3f); g.fillPath (s); g.setColour (col::hi.withAlpha (0.8f)); g.strokePath (s, PathStrokeType (0.7f));
}
inline void well (Graphics& g, Rectangle<float> r, float rad = 6, float frame = 2.0f)     // a dark display with its bright bevel
{
    g.setColour (Colours::white.withAlpha (0.92f)); g.fillRoundedRectangle (r.expanded (0.6f, 0.4f).translated (0, 1.1f), rad + 0.8f); g.setColour (col::shade.withAlpha (0.7f)); g.fillRoundedRectangle (r.translated (0, -0.8f), rad); g.setColour (col::rim); g.fillRoundedRectangle (r, rad);
    const auto q = r.reduced (frame); g.setGradientFill (ColourGradient (col::glassTop, q.getRight(), q.getY(), col::glass, q.getX() + q.getWidth() * 0.35f, q.getBottom(), false)); g.fillRoundedRectangle (q, jmax (1.0f, rad - frame * 0.7f)); g.setColour (Colours::black.withAlpha (0.22f)); g.fillRect (q.withHeight (1.6f).reduced (rad * 0.5f, 0));
}
inline void darkPlate (Graphics& g, Rectangle<float> r, float rad)      // the bezel around the main display
{ g.setGradientFill (ColourGradient (Colour (0xff333a5b), r.getX(), r.getY(), Colour (0xff272d49), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, rad); g.setColour (Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (r.reduced (0.6f), rad, 1); }

inline void led (Graphics& g, Point<float> c, Colour on, float level, float rad = 3.2f)
{ g.setColour (col::rim); g.fillEllipse (Rectangle<float> (rad * 2 + 2.6f, rad * 2 + 2.6f).withCentre (c)); if (level > 0.02f) { g.setGradientFill (ColourGradient (on.withAlpha (0.55f * level), c.x, c.y, on.withAlpha (0.0f), c.x + rad * 3.2f, c.y, true)); g.fillEllipse (Rectangle<float> (rad * 6.4f, rad * 6.4f).withCentre (c)); } g.setColour (mix (Colour (0xff3a415f), on.brighter (0.25f), level)); g.fillEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (c)); }

enum class Key { Dark, Active, Violet, Pale };
inline void keycap (Graphics& g, Rectangle<float> r, Key k, bool over = false, bool down = false, Colour accent = col::violet, float rad = 5)
{
    if (k == Key::Pale) { g.setColour (col::shade.withAlpha (0.55f)); g.fillRoundedRectangle (r.translated (0, 1.3f), rad); g.setGradientFill (ColourGradient (over ? Colours::white : Colour (0xfff4f8fe), r.getX(), r.getY(), Colour (0xffdde7f4), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, rad); g.setColour (Colours::white.withAlpha (0.9f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1); return; }
    if (k == Key::Violet) { g.setColour (accent.darker (0.35f).withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 1.4f), rad); g.setGradientFill (ColourGradient (accent.brighter (over ? 0.25f : 0.1f), r.getX(), r.getY(), accent, r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, rad); return; }
    g.setColour (col::rim); g.fillRoundedRectangle (r, rad); if (k == Key::Active) { g.setColour (accent); g.drawRoundedRectangle (r.reduced (1.1f), rad - 0.6f, 1.5f); const auto q = r.reduced (3); g.setColour (col::darker); g.fillRoundedRectangle (q, rad - 2); return; }
    const auto q = r.reduced (2.2f); g.setGradientFill (ColourGradient (Colour (down ? 0xff262c47 : over ? 0xff465079 : 0xff3b4365), q.getX(), q.getY(), Colour (down ? 0xff2b3150 : 0xff293050), q.getX(), q.getBottom(), false)); g.fillRoundedRectangle (q, rad - 1.4f); g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (q.getX() + rad * 0.6f, q.getY(), q.getWidth() - rad * 1.2f, 0.9f);
}
inline Colour keyText (Key k) { return k == Key::Pale ? col::ink : k == Key::Violet ? Colours::white : col::lit; }

// Label between two brackets that reach down around the group it names.
inline void bracket (Graphics& g, float x0, float x1, float y, const String& s, bool dark = false)
{
    const auto f = text (12.5f); const float w = textWidth (f, s) + 16, c = (x0 + x1) * 0.5f; g.setColour (dark ? col::lit : col::ink); g.setFont (f); g.drawText (s, Rectangle<float> (c - w * 0.5f, y - 9, w, 18), Justification::centred, false); g.setColour (dark ? col::line : col::shade.darker (0.08f)); Path p; p.startNewSubPath (x0, y + 7); p.quadraticTo (x0, y, x0 + 6, y); p.lineTo (c - w * 0.5f, y); p.startNewSubPath (c + w * 0.5f, y); p.lineTo (x1 - 6, y); p.quadraticTo (x1, y, x1, y + 7); g.strokePath (p, PathStrokeType (1.1f));
}
// Header strip: a dark tab with the name, then a pale one with a cut corner.
inline void strip (Graphics& g, Rectangle<float> r, float darkW, bool on = true)
{ const auto d = r.withWidth (darkW), p = r.withTrimmedLeft (darkW); g.setColour (col::tab); g.fillPath (rounded (p, 11, false, false, false, true)); g.setGradientFill (ColourGradient (Colour (on ? 0xff353c5e : 0xff5b6484), d.getX(), d.getY(), Colour (on ? 0xff2a3050 : 0xff515a7a), d.getX(), d.getBottom(), false)); g.fillPath (rounded (d, 4, true, false, true, false)); }

inline void chevron (Graphics& g, Point<float> c, float dx, float dy, Colour k, float s = 4) { Path p; if (dy != 0) { p.startNewSubPath (c.x - s, c.y - dy * s * 0.5f); p.lineTo (c.x, c.y + dy * s * 0.5f); p.lineTo (c.x + s, c.y - dy * s * 0.5f); } else { p.startNewSubPath (c.x - dx * s * 0.5f, c.y - s); p.lineTo (c.x + dx * s * 0.5f, c.y); p.lineTo (c.x - dx * s * 0.5f, c.y + s); } g.setColour (k); g.strokePath (p, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded)); }
inline void powerIcon (Graphics& g, Point<float> c, float r, Colour k) { Path p; p.addCentredArc (c.x, c.y, r, r, 0, 0.7f, kTwoPi - 0.7f, true); p.startNewSubPath (c.x, c.y - r * 1.15f); p.lineTo (c.x, c.y - r * 0.1f); g.setColour (k); g.strokePath (p, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded)); }

// A lit trace inside a display.
inline void glow (Graphics& g, const Path& p, Colour c, float w = 1.6f, float strength = 1)
{ const auto j = PathStrokeType::curved; const auto e = PathStrokeType::rounded; g.setColour (c.withAlpha (0.10f * strength)); g.strokePath (p, PathStrokeType (w * 6, j, e)); g.setColour (c.withAlpha (0.20f * strength)); g.strokePath (p, PathStrokeType (w * 2.8f, j, e)); g.setColour (c); g.strokePath (p, PathStrokeType (w, j, e)); }
inline void fillUnder (Graphics& g, Path p, Colour c, float top, float bottom, float a = 0.28f) { g.setGradientFill (ColourGradient (c.withAlpha (a), 0, top, c.withAlpha (0.02f), 0, bottom, false)); g.fillPath (p); }

// The glow ramp of the displays: orange at rest, magenta, violet, blue at full energy.
inline Colour ramp (float t) { static const Colour k[5] = { col::orange, Colour (0xffff4a86), Colour (0xffd23cff), Colour (0xff6a2cff), Colour (0xff2f5bff) }; t = jlimit (0.0f, 1.0f, t) * 3.999f; const int i = (int) t; return k[i].interpolatedWith (k[i + 1], t - (float) i); }

struct Ticker { virtual ~Ticker() = default; virtual void tick() = 0; };

// What widgets need from the editor.
struct Host
{
    virtual ~Host() = default;
    virtual Processor& proc() = 0;
    virtual void readout (const String& name, const String& value) = 0;
    virtual void bubble (Component* at, const String& value) = 0;     // value beside a control; nullptr hides it
    virtual void addTicker (Ticker*) = 0;
    virtual void removeTicker (Ticker*) = 0;
    virtual int dragSource() const = 0;                              // modulation source being dragged, or 0
    virtual void beginModDrag (int source, Component* from) = 0;
    virtual void moveModDrag (Point<int> screen) = 0;
    virtual void endModDrag (Point<int> screen) = 0;
    virtual void pickMatter (int corner) = 0;
    virtual void showDesign (int page) = 0;
    virtual void changed() = 0;                                      // structure changed: refresh everything
    virtual bool calm() const = 0;                                   // reduced motion
};

// Menus and text boxes attach to the plug-in window, so they take its look and scale.
inline Component* editorOf (Component* c) { auto* e = c->findParentComponentOfClass<AudioProcessorEditor>(); return e != nullptr ? static_cast<Component*> (e) : c->getTopLevelComponent(); }

struct Look : LookAndFeel_V4
{
    Look()
    {
        setColour (PopupMenu::backgroundColourId, Colour (0xff1d2239)); setColour (PopupMenu::textColourId, col::lit); setColour (PopupMenu::highlightedBackgroundColourId, col::violet); setColour (PopupMenu::highlightedTextColourId, Colours::white); setColour (PopupMenu::headerTextColourId, col::dim);
        setColour (TextEditor::backgroundColourId, col::darker); setColour (TextEditor::textColourId, col::lit); setColour (TextEditor::highlightColourId, col::violet.withAlpha (0.6f)); setColour (TextEditor::highlightedTextColourId, Colours::white); setColour (TextEditor::outlineColourId, col::line); setColour (TextEditor::focusedOutlineColourId, col::violet); setColour (CaretComponent::caretColourId, col::teal);
        setColour (ScrollBar::thumbColourId, col::dim);
    }
    Font getPopupMenuFont() override { return text (13); }
    void drawPopupMenuBackground (Graphics& g, int w, int h) override { g.fillAll (Colour (0xff1d2239)); g.setColour (col::line); g.drawRect (0, 0, w, h, 1); }
};
} // namespace prism::ui
