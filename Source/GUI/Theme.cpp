#include "GUI/Theme.h"
#include "Utilities/Dsp.h"

using namespace juce;

namespace theme {

Font font(float h, bool bold) { return Font(FontOptions(h, bold ? Font::bold : Font::plain)); }
Font mono(float h) { return Font(FontOptions(Font::getDefaultMonospacedFontName(), h, Font::bold)); }

static float valueNoise(float x, float y, int seed) {
    const int xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(xi), fy = y - static_cast<float>(yi);
    auto n = [seed](int a, int b) { return static_cast<float>(polar::hashNoise(static_cast<std::uint32_t>(a + 7919 * seed), static_cast<std::uint32_t>(b + 131 * seed))); };
    const float u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
    return jmap(v, jmap(u, n(xi, yi), n(xi + 1, yi)), jmap(u, n(xi, yi + 1), n(xi + 1, yi + 1)));
}

Image makeWood(int w, int h, bool vertical, int seed) {
    Image image(Image::RGB, w, h, false);
    Image::BitmapData data(image, Image::BitmapData::writeOnly);
    const Colour dark(0xff4a2614), light(0xffa9683a);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float along = static_cast<float>(vertical ? y : x), across = static_cast<float>(vertical ? x : y);
            // Growth rings: slow waves along the plank bend a fine pattern across it.
            const float bend = 9.0f * valueNoise(along * 0.004f, across * 0.02f, seed) + 2.0f * valueNoise(along * 0.015f, across * 0.05f, seed + 1);
            const float ring = 0.5f + 0.5f * std::sin((across + 4.0f * bend) * 0.33f);
            const float fibre = valueNoise(along * 0.03f, across * 1.9f, seed + 2), pore = valueNoise(along * 0.09f, across * 1.1f, seed + 3);
            float t = 0.36f + 0.34f * ring + 0.16f * fibre;
            if (pore > 0.55f) t -= 0.55f * (pore - 0.55f);
            data.setPixelColour(x, y, dark.interpolatedWith(light, jlimit(0.0f, 1.0f, t)));
        }
    return image;
}

Image makePanel(int w, int h) {
    Image image(Image::RGB, w, h, false);
    Image::BitmapData data(image, Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y) {
        const float t = static_cast<float>(y) / static_cast<float>(h);
        for (int x = 0; x < w; ++x) {
            const float fx = static_cast<float>(x), sheen = std::exp(-std::pow((fx / static_cast<float>(w) - 0.32f - 0.25f * t) * 2.6f, 2.0f));
            const float brush = 0.65f * valueNoise(fx * 0.012f, static_cast<float>(y) * 1.0f, 3) + 0.35f * valueNoise(fx * 0.05f, static_cast<float>(y) * 1.7f, 4);
            data.setPixelColour(x, y, pineTop.interpolatedWith(pineBottom, t).brighter(0.10f * sheen).brighter(jmax(0.0f, brush) * 0.045f).darker(jmax(0.0f, -brush) * 0.06f));
        }
    }
    return image;
}

void engravedLine(Graphics& g, const Path& p, float thickness) {
    g.setColour(pineLight.withAlpha(0.40f)); g.strokePath(p, PathStrokeType(thickness), AffineTransform::translation(0.0f, 1.1f));
    g.setColour(pineDark.withAlpha(0.95f));  g.strokePath(p, PathStrokeType(thickness));
}

void section(Graphics& g, Rectangle<float> r, const String& title) {
    r = r.reduced(1.0f).withTrimmedTop(6.0f);
    const float c = 12.0f, half = title.isEmpty() ? 0.0f : 0.5f * GlyphArrangement::getStringWidth(font(12.5f, true), title) + 9.0f, mid = r.getCentreX();
    Path p;
    p.startNewSubPath(mid + half, r.getY());
    p.lineTo(r.getRight() - 5, r.getY()); p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + 5);
    p.lineTo(r.getRight(), r.getBottom() - c); p.lineTo(r.getRight() - c, r.getBottom());
    p.lineTo(r.getX() + 5, r.getBottom()); p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - 5);
    p.lineTo(r.getX(), r.getY() + c); p.lineTo(r.getX() + c, r.getY()); p.lineTo(mid - half, r.getY());
    engravedLine(g, p);
    if (title.isNotEmpty()) label(g, title, { mid - half, r.getY() - 8.0f, 2 * half, 16.0f }, 12.5f, text, Justification::centred, true);
}

void screw(Graphics& g, float x, float y, float r, float angle) {
    g.setColour(Colours::black.withAlpha(0.35f)); g.fillEllipse(x - r, y - r + 1.2f, 2 * r, 2 * r + 0.6f);
    g.setGradientFill({ Colour(0xffd6d8d4), x - r, y - r, Colour(0xff6b716d), x + r, y + r, false }); g.fillEllipse(x - r, y - r, 2 * r, 2 * r);
    g.setColour(Colour(0xff2b2f2d));
    for (int k = 0; k < 2; ++k) {
        const float a = angle + static_cast<float>(k) * MathConstants<float>::halfPi;
        g.drawLine(x - r * 0.6f * std::cos(a), y - r * 0.6f * std::sin(a), x + r * 0.6f * std::cos(a), y + r * 0.6f * std::sin(a), 1.4f);
    }
}

void led(Graphics& g, Point<float> c, float r, Colour colour, bool on) {
    if (on) { g.setGradientFill({ colour.withAlpha(0.65f), c.x, c.y, colour.withAlpha(0.0f), c.x + 3.2f * r, c.y, true }); g.fillEllipse(Rectangle<float>(6.4f * r, 6.4f * r).withCentre(c)); }
    g.setColour(pineDark); g.fillEllipse(Rectangle<float>(2 * r + 3, 2 * r + 3).withCentre(c));
    g.setColour(on ? colour.brighter(0.4f) : Colour(0xff6d8c83)); g.fillEllipse(Rectangle<float>(2 * r, 2 * r).withCentre(c));
    g.setColour(Colours::white.withAlpha(on ? 0.9f : 0.25f)); g.fillEllipse(Rectangle<float>(0.8f * r, 0.6f * r).withCentre(c.translated(-0.25f * r, -0.35f * r)));
}

void displayGlass(Graphics& g, Rectangle<float> r) {
    g.setColour(pineLight.withAlpha(0.45f)); g.drawRoundedRectangle(r.expanded(1.2f).translated(0, 0.8f), 4.0f, 1.2f);
    g.setColour(pineDark); g.fillRoundedRectangle(r.expanded(1.5f), 4.0f);
    g.setGradientFill({ display.darker(0.25f), 0, r.getY(), display, 0, r.getBottom(), false }); g.fillRoundedRectangle(r, 3.0f);
}

void label(Graphics& g, const String& s, Rectangle<float> r, float height, Colour c, Justification j, bool bold) {
    g.setFont(font(height, bold)); g.setColour(c);
    g.drawFittedText(s, r.toNearestInt(), j, 1, 0.75f);
}

Look::Look() {
    setColour(PopupMenu::backgroundColourId, Colour(0xff1d3d36));
    setColour(PopupMenu::textColourId, text);
    setColour(PopupMenu::headerTextColourId, amber);
    setColour(PopupMenu::highlightedBackgroundColourId, display);
    setColour(PopupMenu::highlightedTextColourId, Colours::white);
    setColour(TextEditor::backgroundColourId, Colour(0xff14302a));
    setColour(TextEditor::textColourId, text);
    setColour(TextEditor::outlineColourId, pineDark);
    setColour(TextEditor::focusedOutlineColourId, amber);
    setColour(TextEditor::highlightColourId, display);
    setColour(CaretComponent::caretColourId, amber);
    setColour(ListBox::backgroundColourId, Colour(0xff14302a));
    setColour(ScrollBar::thumbColourId, pineLight.withAlpha(0.6f));
}
void Look::drawPopupMenuBackground(Graphics& g, int w, int h) { g.fillAll(findColour(PopupMenu::backgroundColourId)); g.setColour(pineLight.withAlpha(0.5f)); g.drawRect(0, 0, w, h); }

} // namespace theme
