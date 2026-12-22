#include "Theme.h"
#include "../Core/Common.h"
#include "BinaryData.h"

namespace theme
{
static juce::Typeface::Ptr face (bool bold)
{
    static const auto m = juce::Typeface::createSystemTypefaceFor (BinaryData::SilenceSansMedium_ttf, BinaryData::SilenceSansMedium_ttfSize);
    static const auto b = juce::Typeface::createSystemTypefaceFor (BinaryData::SilenceSansBold_ttf, BinaryData::SilenceSansBold_ttfSize);
    return bold ? b : m;
}
juce::Font font (float size, bool bold) { return juce::Font (juce::FontOptions (face (bold)).withHeight (size)); }

// ---- wood ------------------------------------------------------------------------------------------------------------
static float noise2 (float x, float y, uint32_t s)
{
    const float fx = std::floor (x), fy = std::floor (y); float u = x - fx, v = y - fy; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    const auto h = [&] (int a, int b) { return xahax::hash01 (s, (uint32_t) ((int) fx + a), (uint32_t) ((int) fy + b)); };
    return juce::jmap (v, juce::jmap (u, h (0, 0), h (1, 0)), juce::jmap (u, h (0, 1), h (1, 1)));
}
// u runs along the grain, v across it. Smoked walnut: slow figure, growth rings, open pores.
static juce::Colour wood (float u, float v, uint32_t s)
{
    const float warp = 7.f * noise2 (u * 0.0045f, v * 0.022f, s) + 1.6f * noise2 (u * 0.02f, v * 0.08f, s + 1);
    const float ring = 0.5f + 0.5f * std::sin ((v * 0.085f + warp) * 4.3f);
    const float fibre = noise2 (u * 0.03f, v * 1.4f, s + 2) * 0.6f + noise2 (u * 0.12f, v * 2.6f, s + 3) * 0.4f;
    const float figure = noise2 (u * 0.009f, v * 0.05f, s + 5);
    const float pore = noise2 (u * 0.055f, v * 2.1f, s + 4);
    float t = 0.36f * std::pow (ring, 1.6f) + 0.40f * fibre + 0.28f * figure;
    if (pore > 0.74f) t -= (pore - 0.74f) * 2.0f;
    t = juce::jlimit (0.f, 1.f, t);
    const juce::Colour a (0xff1d110a), b (0xff5a3520), c (0xff9a6a42);
    return t < 0.5f ? a.interpolatedWith (b, t * 2.f) : b.interpolatedWith (c, t * 2.f - 1.f);
}

juce::Image makeBackground (float scale)
{
    const int W = juce::roundToInt (baseW * scale), H = juce::roundToInt (baseH * scale);
    juce::Image img (juce::Image::RGB, W, H, false);
    const auto photo = juce::ImageCache::getFromMemory (BinaryData::surface_png, BinaryData::surface_pngSize);
    {
        juce::Graphics g (img); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        // Crop so that the slate mist sits behind the engines and the teal light behind the lower sections.
        const auto r = juce::Rectangle<float> ((float) woodX, (float) woodY, baseW - 2.f * woodX, baseH - 2.f * woodY) * scale;
        const int top = photo.getHeight() * 22 / 100, h = photo.getHeight() * 72 / 100;
        g.drawImage (photo, juce::roundToInt (r.getX()), juce::roundToInt (r.getY()), juce::roundToInt (r.getWidth()), juce::roundToInt (r.getHeight()), 0, top, photo.getWidth(), h);
    }
    juce::Image::BitmapData px (img, juce::Image::BitmapData::readWrite);
    const float inv = 1.f / scale;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
    {
        const float fx = ((float) x + 0.5f) * inv, fy = ((float) y + 0.5f) * inv;
        const float dx = std::min (fx, baseW - fx), dy = std::min (fy, baseH - fy);
        const float ax = dx / woodX, ay = dy / woodY;                       // 0 at the outer edge, 1 at the inner edge
        if (ax >= 1.f && ay >= 1.f)
        {
            // Matte surface: the photograph with a fine horizontal brushing.
            const float n = noise2 (fx * 0.035f, fy * 1.9f, 71) * 0.6f + noise2 (fx * 0.3f, fy * 2.7f, 72) * 0.4f;
            const float edge = juce::jlimit (0.f, 1.f, std::min (dx - woodX, (dy - woodY)) / 13.f);
            const float shade = (0.45f + 0.55f * edge) * (0.86f + 0.28f * n);
            auto c = px.getPixelColour (x, y);
            px.setPixelColour (x, y, juce::Colour::fromFloatRGBA (std::min (1.f, c.getFloatRed() * shade * 1.12f + 0.006f), std::min (1.f, c.getFloatGreen() * shade * 1.12f + 0.008f), std::min (1.f, c.getFloatBlue() * shade * 1.12f + 0.010f), 1.f));
            continue;
        }
        // Four boards, joined with mitres at the corners. Each board has its own cut of wood.
        const bool side = ax < ay; const float a = side ? ax : ay; const int board = side ? (fx < baseW / 2 ? 0 : 1) : (fy < baseH / 2 ? 2 : 3);
        auto c = side ? wood (fy, fx - (board ? baseW : 0) + 400.f, 11u + (uint32_t) board * 7u) : wood (fx, fy - (board == 3 ? baseH : 0) + 300.f, 11u + (uint32_t) board * 7u);
        // Light from above: rounded profile, lit outer lip, dark inner lip.
        const float slope = std::cos (a * 3.1415927f);                       // +1 at the outer edge, -1 at the inner edge
        const float facing = board == 2 ? 1.f : board == 3 ? -1.f : board == 0 ? 0.35f : -0.35f;
        float l = 1.f + 0.20f * slope * facing + 0.10f * std::sin (a * 3.1415927f);
        const float edgePx = std::min (dx, dy); if (edgePx < 2.f) l *= 0.55f + 0.2f * edgePx;
        const float innerPx = (1.f - a) * (side ? (float) woodX : (float) woodY); if (innerPx < 2.2f) l *= 0.42f + 0.22f * innerPx;
        const float mitre = std::abs (dx * woodY - dy * woodX) / std::hypot ((float) woodX, (float) woodY); if (mitre < 0.8f) l *= 0.5f + 0.6f * mitre;
        px.setPixelColour (x, y, juce::Colour::fromFloatRGBA (std::min (1.f, c.getFloatRed() * l), std::min (1.f, c.getFloatGreen() * l), std::min (1.f, c.getFloatBlue() * l), 1.f));
    }
    return img;
}

// ---- knob ------------------------------------------------------------------------------------------------------------
static const juce::Image& knobBody()
{
    static const juce::Image img = []
    {
        constexpr int S = 192; juce::Image i (juce::Image::ARGB, S, S, true); juce::Image::BitmapData px (i, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x)
        {
            const float dx = ((float) x + .5f) / S * 2.f - 1.f, dy = ((float) y + .5f) / S * 2.f - 1.f, r = std::hypot (dx, dy); if (r > 1.f) continue;
            const float ang = std::atan2 (dy, dx), alpha = juce::jlimit (0.f, 1.f, (1.f - r) * S * 0.5f); float v; float tint = 0.f;
            if (r > 0.80f)      // knurled anthracite skirt
            {
                const float ridge = 0.5f + 0.5f * std::sin (ang * 48.f); v = 0.085f + 0.055f * ridge + 0.075f * std::max (0.f, -dy) * (0.6f + 0.4f * ridge);
                v *= 1.f - 0.5f * juce::jlimit (0.f, 1.f, (r - 0.93f) / 0.07f);
            }
            else                // turned metal cap: circular brushing with two opposite highlights
            {
                const float n = noise2 (r * 110.f, ang * 1.2f + 9.f, 5) - 0.5f, hl = std::pow (std::abs (std::cos (ang + 1.05f)), 6.f);
                v = 0.150f + 0.135f * hl + 0.05f * n + 0.05f * -dy; tint = 1.f;
                if (r > 0.755f) v += dy < 0 ? 0.10f : -0.07f;
            }
            v = juce::jlimit (0.f, 1.f, v);
            px.setPixelColour (x, y, juce::Colour::fromFloatRGBA (v * (tint > 0 ? .92f : .95f), v, std::min (1.f, v * 1.09f + .008f), alpha));
        }
        return i;
    }();
    return img;
}
void drawKnob (juce::Graphics& g, juce::Rectangle<float> b, float value, float live, bool bipolar, bool active)
{
    const float d = std::min (b.getWidth(), b.getHeight()); b = b.withSizeKeepingCentre (d, d);
    const auto c = b.getCentre(); const float r = d * 0.5f - 2.f, a0 = -2.36f, a1 = 2.36f, a = a0 + (a1 - a0) * value;
    const auto arc = [&] (float from, float to, juce::Colour col, float w, float rad)
    {
        juce::Path p; p.addCentredArc (c.x, c.y, rad, rad, 0, std::min (from, to), std::max (from, to), true);
        g.setColour (col); g.strokePath (p, { w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    };
    const float w = std::max (2.f, d * 0.045f);
    arc (a0, a1, black.withAlpha (0.85f), w + 1.2f, r); arc (a0, a1, slate.withAlpha (0.55f), w * 0.6f, r);
    const float zero = bipolar ? 0.f : a0;
    if (std::abs (a - zero) > 0.01f) { arc (zero, a, foam.withAlpha (active ? 0.28f : 0.1f), w * 2.4f, r); arc (zero, a, active ? light : mist, w, r); }
    if (live >= 0.f && std::abs (live - value) > 0.004f)        // where modulation has actually moved the parameter
    {
        const float m = a0 + (a1 - a0) * live; const auto p = c.getPointOnCircumference (r, m);
        g.setColour (warm); g.fillEllipse (juce::Rectangle<float> (w * 1.9f, w * 1.9f).withCentre (p));
    }
    const float br = r * 0.80f; const auto body = juce::Rectangle<float> (br * 2, br * 2).withCentre (c);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.75f), c.x, c.y + br * 0.6f, juce::Colours::transparentBlack, c.x, c.y + br * 1.45f, true));
    g.fillEllipse (body.translated (0, br * 0.18f).expanded (br * 0.12f));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.setOpacity (1.f); g.drawImage (knobBody(), body);
    g.setColour (active ? text : muted);
    g.drawLine ({ c.getPointOnCircumference (br * 0.34f, a), c.getPointOnCircumference (br * 0.72f, a) }, std::max (1.6f, d * 0.04f));
}

// ---- look and feel ---------------------------------------------------------------------------------------------------
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, night); setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, teal); setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, light);
    setColour (juce::ComboBox::textColourId, text); setColour (juce::Label::textColourId, text);
    setColour (juce::Label::textWhenEditingColourId, juce::Colours::white); setColour (juce::Label::backgroundWhenEditingColourId, night);
    setColour (juce::TextEditor::backgroundColourId, night); setColour (juce::TextEditor::highlightColourId, teal); setColour (juce::TextEditor::focusedOutlineColourId, foam);
    setColour (juce::AlertWindow::backgroundColourId, night); setColour (juce::AlertWindow::textColourId, text); setColour (juce::AlertWindow::outlineColourId, slate);
    setColour (juce::TooltipWindow::backgroundColourId, night); setColour (juce::TooltipWindow::textColourId, text); setColour (juce::TooltipWindow::outlineColourId, slate);
}
juce::Typeface::Ptr Look::getTypefaceForFont (const juce::Font& f) { return face (f.isBold()); }
void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.75f); const bool on = b.getToggleState();
    g.setColour (black.withAlpha (0.75f)); g.fillRoundedRectangle (r, 3.f);
    const auto in = r.reduced (1.2f); auto c1 = on ? foam : juce::Colour (0xff26313a), c2 = on ? teal : juce::Colour (0xff151d24);
    if (over) { c1 = c1.brighter (0.15f); c2 = c2.brighter (0.15f); } if (down) std::swap (c1, c2);
    g.setGradientFill (juce::ColourGradient::vertical (c1, in.getY(), c2, in.getBottom())); g.fillRoundedRectangle (in, 2.2f);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.30f : 0.10f)); g.drawHorizontalLine (juce::roundToInt (in.getY()), in.getX() + 2, in.getRight() - 2);
    if (b.hasKeyboardFocus (true)) { g.setColour (light); g.drawRoundedRectangle (r, 3.f, 1.2f); }
}
void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (font (b.getHeight() < 19 ? 11.5f : 13.f, true)); g.setColour (b.getToggleState() ? juce::Colours::white : text.withAlpha (b.isEnabled() ? 0.92f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.8f);
}
void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.75f);
    g.setColour (black.withAlpha (0.8f)); g.fillRoundedRectangle (r, 3.f); g.setColour (b.hasKeyboardFocus (true) ? light : slate); g.drawRoundedRectangle (r, 3.f, 1.f);
    juce::Path p; const float x = (float) w - 11.f, y = (float) h * 0.5f; p.addTriangle (x - 3.5f, y - 2.f, x + 3.5f, y - 2.f, x, y + 2.8f); g.setColour (light); g.fillPath (p);
}
void Look::positionComboBoxText (juce::ComboBox& b, juce::Label& l) { l.setBounds (4, 0, b.getWidth() - 20, b.getHeight()); l.setFont (font (13.f)); l.setMinimumHorizontalScale (0.75f); }
}
