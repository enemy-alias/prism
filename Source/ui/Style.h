#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "../PluginProcessor.h"

namespace prism::ui
{
using namespace juce;
constexpr int W = 1180, H = 760;

namespace col
{
const Colour ink { 0xff2b2350 }, soft { 0xff625b8c }, faint { 0xffa8a3cc }, white { 0xffffffff }, mod { 0xffa53df5 }, ground { 0xffe7eafb };
const Colour layer[kColumns] = { Colour (0xffff4f9e), Colour (0xffff8a3c), Colour (0xff4f6bff), Colour (0xff12bfe0), Colour (0xff1fc98a), Colour (0xfff0b800) };
const Colour matter { 0xff7f8bff }, fx { 0xffe05bd0 }, chord { 0xff7a55f0 };
}

struct Fonts
{
    Typeface::Ptr text = Typeface::createSystemTypefaceFor (BinaryData::PrismText_ttf, (size_t) BinaryData::PrismText_ttfSize), bold = Typeface::createSystemTypefaceFor (BinaryData::PrismBold_ttf, (size_t) BinaryData::PrismBold_ttfSize), display = Typeface::createSystemTypefaceFor (BinaryData::PrismDisplay_ttf, (size_t) BinaryData::PrismDisplay_ttfSize);
};
inline Fonts& fonts() { static SharedResourcePointer<Fonts> f; return *f; }
inline Font text (float h) { return Font (FontOptions (fonts().text).withHeight (h * 1.22f)); }
inline Font bold (float h) { return Font (FontOptions (fonts().bold).withHeight (h * 1.22f)); }
inline Font display (float h) { return Font (FontOptions (fonts().display).withHeight (h * 1.22f)); }

// Reflected colour of a thin transparent film: the interference that makes soap and foil iridescent.
struct Film
{
    std::array<uint8, 1024 * 3> c {};
    Film()
    {
        for (int i = 0; i < 1024; ++i)
        {
            const float d = 330.0f + 270.0f * (0.5f - 0.5f * std::cos (kTwoPi * (float) i / 1024.0f));      // optical thickness in nm, there and back so the table wraps
            const float wl[3] = { 640, 535, 445 };
            float v[3]; for (int k = 0; k < 3; ++k) { const float s = std::sin (kTwoPi * d / wl[k]); v[k] = 0.16f + 0.84f * s * s; }
            v[2] = jmax (v[2], v[1] * 0.70f); v[0] = jmax (v[0], v[1] * 0.42f);                 // sugar palette: no olive, no brown
            const float top = jmax (v[0], v[1], v[2]); for (int k = 0; k < 3; ++k) c[(size_t) (i * 3 + k)] = (uint8) jlimit (0.0f, 255.0f, 255.0f * v[k] / top);
        }
    }
    Colour at (float t, float pastel = 0.45f) const { t -= std::floor (t); const int i = (int) (t * 1023) * 3; auto m = [&] (int k) { return (uint8) (c[(size_t) (i + k)] + pastel * (float) (255 - c[(size_t) (i + k)])); }; return Colour (m (0), m (1), m (2)); }
};
inline const Film& film() { static const Film f; return f; }

inline ColourGradient iridescent (Rectangle<float> r, float phase, float alpha, float pastel = 0.2f)
{
    ColourGradient g (film().at (phase, pastel).withAlpha (alpha), r.getTopLeft(), film().at (phase + 0.62f, pastel).withAlpha (alpha), r.getBottomRight(), false);
    for (int i = 1; i < 6; ++i) g.addColour (i / 6.0, film().at (phase + 0.62f * (float) i / 6.0f, pastel).withAlpha (alpha)); return g;
}

// A pane of frosted glass: translucent fill, bright upper edge, dispersion along the rim.
inline void glass (Graphics& g, Rectangle<float> r, float radius, float phase = 0.1f, float fill = 0.56f)
{
    Path p; p.addRoundedRectangle (r, radius);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (std::min (1.0f, fill + 0.20f)), r.getTopLeft(), Colours::white.withAlpha (fill - 0.12f), r.getBottomLeft(), false)); g.fillPath (p);
    g.setGradientFill (iridescent (r, phase, 0.75f, 0.15f)); g.strokePath (p, PathStrokeType (1.2f));
    Path q; q.addRoundedRectangle (r.reduced (1.3f), radius - 1.3f); g.setGradientFill (ColourGradient (Colours::white, r.getTopLeft(), Colours::white.withAlpha (0.0f), r.getTopLeft().translated (0, std::min (60.0f, r.getHeight() * 0.7f)), false)); g.strokePath (q, PathStrokeType (1.2f));
}

inline Image makeGround (int w, int h)
{
    Image im (Image::RGB, w, h, false); Image::BitmapData b (im, Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
    {
        const float u = (float) x / (float) w, v = (float) y / (float) h;
        // creased foil: folded sines give soft facets rather than a smooth wash
        const float f1 = std::abs (std::sin (u * 3.1f + v * 2.3f + 0.7f * std::sin (v * 3.7f))), f2 = std::abs (std::sin (u * 5.3f - v * 3.9f + 1.3f + 0.9f * std::sin (u * 2.1f + 1))), f3 = std::abs (std::sin ((u + v) * 7.9f + 2 * std::sin (u * 3 - v * 2)));
        const Colour c = film().at (0.30f + 0.20f * f1 + 0.17f * f2 + 0.05f * f3, 0.0f); const float s = 0.07f + 0.13f * f2 * f1, l = 0.985f - 0.04f * f1 * f3;
        auto m = [&] (float base, float ch) { return (uint8) jlimit (0.0f, 255.0f, 255.0f * (lerp (base * l, ch, s))); };
        b.setPixelColour (x, y, Colour (m (0.935f, c.getFloatRed()), m (0.945f, c.getFloatGreen()), m (1.0f, c.getFloatBlue())));
    }
    return im;
}

struct Ticker { virtual ~Ticker() = default; virtual void tick() = 0; };

// What widgets need from the editor.
struct Host
{
    virtual ~Host() = default;
    virtual Processor& proc() = 0;
    virtual void readout (const String& name, const String& value) = 0;
    virtual void addTicker (Ticker*) = 0;
    virtual void removeTicker (Ticker*) = 0;
    virtual int dragSource() const = 0;                              // modulation source being dragged, or 0
    virtual void beginModDrag (int source, Component* from) = 0;
    virtual void moveModDrag (Point<int> screen) = 0;
    virtual void endModDrag (Point<int> screen) = 0;
    virtual void pickMatter (int corner) = 0;
    virtual void showDesign (int page) = 0;
    virtual void changed() = 0;                                      // structure changed: refresh everything
};

// Menus and text boxes attach to the plug-in window, so they take its look and scale.
inline Component* editorOf (Component* c) { auto* e = c->findParentComponentOfClass<AudioProcessorEditor>(); return e != nullptr ? static_cast<Component*> (e) : c->getTopLevelComponent(); }

struct Look : LookAndFeel_V4
{
    Look()
    {
        setColour (PopupMenu::backgroundColourId, Colour (0xfff6f7ff)); setColour (PopupMenu::textColourId, col::ink); setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xffd9d6ff)); setColour (PopupMenu::highlightedTextColourId, col::ink); setColour (PopupMenu::headerTextColourId, col::soft);
        setColour (TextEditor::backgroundColourId, Colours::white); setColour (TextEditor::textColourId, col::ink); setColour (TextEditor::highlightColourId, Colour (0xffd9d6ff)); setColour (TextEditor::highlightedTextColourId, col::ink); setColour (TextEditor::outlineColourId, col::faint); setColour (TextEditor::focusedOutlineColourId, col::mod); setColour (CaretComponent::caretColourId, col::ink);
    }
    Font getPopupMenuFont() override { return text (13); }
    void drawPopupMenuBackground (Graphics& g, int w, int h) override { g.fillAll (Colour (0xfff6f7ff)); g.setGradientFill (iridescent ({ 0, 0, (float) w, (float) h }, 0.2f, 0.9f)); g.drawRect (0, 0, w, h, 1); }
};
} // namespace prism::ui
