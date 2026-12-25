#include "UI.h"
#include "PluginProcessor.h"
#include "BinaryData.h"

namespace hg::ui
{
//==============================================================================
namespace
{
    juce::Typeface::Ptr typeface (Weight w)
    {
        static juce::Typeface::Ptr medium = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedMedium_ttf, BinaryData::BarlowSemiCondensedMedium_ttfSize);
        static juce::Typeface::Ptr semi   = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize);
        static juce::Typeface::Ptr bold   = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedBold_ttf, BinaryData::BarlowSemiCondensedBold_ttfSize);
        switch (w)
        {
            case Weight::Bold:     return bold;
            case Weight::SemiBold: return semi;
            case Weight::Medium:
            default:               return medium;
        }
    }

    float stringWidth (const juce::Font& f, const juce::String& s)
    {
        return juce::GlyphArrangement::getStringWidth (f, s);
    }
}

juce::Font font (Weight w, float height, float kerning)
{
    return juce::Font (juce::FontOptions (typeface (w)).withHeight (height).withKerningFactor (kerning));
}

void drawSpaced (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                 juce::Justification just, const juce::Font& f)
{
    g.setFont (f);
    g.drawText (text, area, just, false);
}

//==============================================================================
namespace
{
    // dark brushed metal (anodised aluminium): horizontal brush strokes, tiles seamlessly.
    // Made at double resolution so it stays sharp on Retina displays. (Same as outSIDer.)
    const juce::Image& brushedTile()
    {
        static juce::Image tile = []
        {
            constexpr int W = 1024, H = 512, blurR = 48;
            juce::Image img (juce::Image::ARGB, W, H, true);
            juce::Random rnd (0xB125);
            std::vector<float> noise ((size_t) W), streak ((size_t) W);

            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            float rowDrift = 0.0f;
            for (int y = 0; y < H; ++y)
            {
                rowDrift = rowDrift * 0.85f + (rnd.nextFloat() * 2.0f - 1.0f) * 0.15f;
                const float rowBase = rowDrift + (rnd.nextFloat() * 2.0f - 1.0f) * 0.35f;
                const bool scratch = rnd.nextFloat() < 0.04f;

                for (auto& n : noise) n = rnd.nextFloat() * 2.0f - 1.0f;

                float acc = 0.0f;
                for (int k = -blurR; k <= blurR; ++k) acc += noise[(size_t) ((k + W) % W)];
                for (int x = 0; x < W; ++x)
                {
                    streak[(size_t) x] = acc / (float) (2 * blurR + 1);
                    acc += noise[(size_t) ((x + blurR + 1) % W)] - noise[(size_t) ((x - blurR + W) % W)];
                }

                for (int x = 0; x < W; ++x)
                {
                    float v = rowBase * 0.55f + streak[(size_t) x] * 9.0f + (rnd.nextFloat() * 2.0f - 1.0f) * 0.18f;
                    if (scratch) v += 0.55f;
                    const float a = juce::jlimit (0.0f, 1.0f, std::abs (v) * 0.055f);
                    const juce::uint8 c = v > 0.0f ? 255 : 0;
                    bd.setPixelColour (x, y, juce::Colour (c, c, c, a));
                }
            }
            return img;
        }();
        return tile;
    }
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle)
{
    auto body = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3a), c.x, body.getY(), juce::Colour (0xff161616), c.x, body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (juce::Colour (0xff0a0a0a));
    g.drawEllipse (body, 0.8f);
    g.setColour (juce::Colour (0xff0b0b0b));
    const auto t = juce::AffineTransform::rotation (angle).translated (c);
    juce::Path p;
    p.addRectangle (-r * 0.62f, -0.6f, r * 1.24f, 1.2f);
    p.addRectangle (-0.6f, -r * 0.62f, 1.2f, r * 1.24f);
    g.fillPath (p, t);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (body.reduced (0.9f).translated (0.0f, -0.3f), 0.6f);
}

void drawInset (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    juce::Graphics::ScopedSaveState s (g);
    juce::Path clip;
    clip.addRoundedRectangle (r, corner);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), r.getX(), r.getY(),
                                             juce::Colours::transparentBlack, r.getX(), r.getY() + 5.0f, false));
    g.fillRect (r.withHeight (6.0f));
}

void drawWell (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (col::well);
    g.fillRoundedRectangle (r, corner);
    drawInset (g, r, corner);
    g.setColour (col::pillBorder);
    g.drawRoundedRectangle (r, corner, 1.0f);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool screws)
{
    r = r.reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1d1e), r.getX(), r.getY(), juce::Colour (0xff121213), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, radius);
        g.reduceClipRegion (clip);

        g.setFillType (juce::FillType (brushedTile(), juce::AffineTransform::scale (0.5f).translated (r.getX(), r.getY())));
        g.fillRect (r);

        juce::ColourGradient fade (juce::Colour (0xff171718).withAlpha (0.0f), r.getCentreX(), r.getCentreY(),
                                   juce::Colour (0xff171718).withAlpha (0.75f), r.getX(), r.getY(), true);
        fade.addColour (0.55, juce::Colour (0xff171718).withAlpha (0.0f));
        g.setFillType (juce::FillType (fade).transformed (juce::AffineTransform::scale (1.0f, r.getHeight() / r.getWidth(), r.getCentreX(), r.getCentreY())));
        g.fillRect (r);

        juce::ColourGradient sheen (juce::Colours::transparentWhite, r.getX(), r.getY(), juce::Colours::transparentWhite, r.getRight(), r.getBottom(), false);
        sheen.addColour (0.30, juce::Colours::white.withAlpha (0.000f));
        sheen.addColour (0.46, juce::Colours::white.withAlpha (0.045f));
        sheen.addColour (0.62, juce::Colours::white.withAlpha (0.000f));
        g.setGradientFill (sheen);
        g.fillRect (r);

        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), r.getX(), r.getY(),
                                                 juce::Colours::transparentWhite, r.getX(), r.getY() + 18.0f, false));
        g.fillRect (r.withHeight (18.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, r.getX(), r.getBottom() - 24.0f,
                                                 juce::Colours::black.withAlpha (0.25f), r.getX(), r.getBottom(), false));
        g.fillRect (r.withTop (r.getBottom() - 24.0f));
    }
    g.setColour (col::border);
    g.drawRoundedRectangle (r, radius, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawLine (r.getX() + radius, r.getY() + 1.0f, r.getRight() - radius, r.getY() + 1.0f, 1.0f);

    if (screws && r.getWidth() > 120.0f && r.getHeight() > 60.0f)
    {
        const float m = 9.0f, sr = 3.6f;
        drawScrew (g, { r.getX() + m, r.getY() + m }, sr, 0.35f);
        drawScrew (g, { r.getRight() - m, r.getY() + m }, sr, 1.10f);
        drawScrew (g, { r.getX() + m, r.getBottom() - m }, sr, 0.80f);
        drawScrew (g, { r.getRight() - m, r.getBottom() - m }, sr, 0.15f);
    }
}

void drawSectionLabel (juce::Graphics& g, const juce::String& t, float x, float y, float w, juce::Justification just)
{
    g.setColour (col::label);
    drawSpaced (g, t.toUpperCase(), { x, y, w, 16.0f }, just, captionFont());
}

void drawProductName (juce::Graphics& g, juce::Rectangle<float> area, float height, juce::Justification just, bool withVersion)
{
    const auto f = font (Weight::Bold, height, 0.06f);
    juce::AttributedString a;
    a.append ("heisen", f, col::text);
    a.append ("BOX", f, col::accent);
    if (withVersion)   // version number: smaller and darker, so it stays in the background
        a.append (juce::String ("  v") + JucePlugin_VersionString,
                  font (Weight::SemiBold, height * 0.42f, 0.08f), col::text.withAlpha (0.38f));
    a.setJustification (just);
    a.setWordWrap (juce::AttributedString::none);
    a.draw (g, area);
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    using namespace juce;
    setColour (ResizableWindow::backgroundColourId, col::bg);
    setColour (Label::textColourId, col::text);
    setColour (Slider::textBoxTextColourId, col::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, col::accent.withAlpha (0.35f));
    setColour (TextButton::buttonColourId, col::segBg);
    setColour (TextButton::buttonOnColourId, col::segSel);
    setColour (TextButton::textColourOffId, col::label);
    setColour (TextButton::textColourOnId, col::text);
    setColour (ComboBox::backgroundColourId, col::segBg);
    setColour (ComboBox::textColourId, col::text);
    setColour (ComboBox::outlineColourId, col::pillBorder);
    setColour (ComboBox::arrowColourId, col::label);
    setColour (PopupMenu::backgroundColourId, Colour (0xff161616));
    setColour (PopupMenu::textColourId, col::text);
    setColour (PopupMenu::headerTextColourId, col::accent);
    setColour (PopupMenu::highlightedBackgroundColourId, col::segSel);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TextEditor::backgroundColourId, col::segBg);
    setColour (TextEditor::textColourId, col::text);
    setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    setColour (TextEditor::focusedOutlineColourId, Colours::transparentBlack);
    setColour (TextEditor::highlightColourId, col::accent.withAlpha (0.35f));
    setColour (CaretComponent::caretColourId, col::accent);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff1c1c1c));
    setColour (TooltipWindow::textColourId, col::text);
    setColour (TooltipWindow::outlineColourId, col::pillBorder);
    setColour (HyperlinkButton::textColourId, col::accent);
    setColour (ScrollBar::thumbColourId, Colours::white.withAlpha (0.18f));

    setDefaultSansSerifTypeface (typeface (Weight::Medium));
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float start, float end, juce::Slider& s)
{
    // Geraendelter Metallknopf (aus dem Entwurf "Sonnenfinsternis") mit LED-Kranz,
    // dunkle Kappe mit Licht von oben links, leuchtende Zeigerlinie in der Akzentfarbe.
    using namespace juce;
    const auto accent = col::accent, accentHi = col::accentHi, faint = col::dim;
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (1.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const auto ac = s.isEnabled() ? accent : faint;

    // --- LED-Kranz. Leuchtet vom Startwert (bei +/- Reglern von 0) bis zum Wert.
    //     "glow" (0..1, vom Editor gesetzt) laesst die leuchtenden LEDs mit dem Klang aufgluehen,
    //     ausgeschaltete LEDs glimmen kurz nach.
    const bool rangeBipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const bool bipolar = rangeBipolar || (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float zeroPos = ! bipolar ? 0.0f
                        : (rangeBipolar ? (float) ((0.0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) : 0.5f);
    const float lo = jmin (zeroPos, pos), hi = jmax (zeroPos, pos);
    const float glow = jlimit (0.0f, 1.0f, (float) s.getProperties().getWithDefault ("glow", 0.5));
    // kleine Regler (outSIDer): weniger und kleinere LEDs, damit sie sich nicht beruehren
    const bool small = r < 30.0f;
    const int n = r > 50.0f ? 31 : (small ? 15 : 21);
    const float lr = r > 50.0f ? 2.6f : (small ? 1.6f : 2.2f);
    const float ringR = small ? r - 3.0f : r - 4.5f;


    const int tip = roundToInt (pos * (float) (n - 1));
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        const bool on = s.isEnabled() && t >= lo - 0.0001f && t <= hi + 0.0001f;
        const float lv = on ? 1.0f : 0.0f;

        const float a = start + (end - start) * t;
        const auto p = c + Point<float> (std::sin (a), -std::cos (a)) * ringR;
        const auto led = Rectangle<float> (lr * 2.0f, lr * 2.0f).withCentre (p);
        g.setColour (Colours::black.withAlpha (0.85f));
        g.fillEllipse (led.expanded (1.0f));
        g.setColour (Colour (0xff1c1c1c));
        g.fillEllipse (led);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawEllipse (led, 0.6f);

        if (lv > 0.0f)
        {
            // leuchtende LED: Grundhelligkeit, mit dem Klang heller; die Spitze etwas mehr
            // Verlauf: je weiter eine LED vom Start entfernt ist, desto staerker reagiert sie
            const float span = jmax (0.0001f, hi - lo);
            const float w = jlimit (0.0f, 1.0f, std::abs (t - (zeroPos >= pos ? hi : lo)) / span);
            const float wg = glow * (0.15f + 0.85f * w * w);
            const float boost = on ? (0.42f + 0.58f * wg + (i == tip ? 0.10f : 0.0f)) : 0.40f;
            const float k = jmin (1.0f, lv * boost);
            g.setColour (ac.withAlpha (k * (0.04f + 0.30f * wg)));
            g.fillEllipse (led.withSizeKeepingCentre (lr * (3.6f + 2.6f * wg), lr * (3.6f + 2.6f * wg)));
            g.setColour (ac.withAlpha (k));
            g.fillEllipse (led);
            g.setColour (accentHi.withAlpha (k * (0.40f + 0.6f * wg)));
            g.fillEllipse (Rectangle<float> (lr * 0.9f, lr * 0.9f).withCentre (p.translated (-0.3f, -0.3f)));
        }
    }

    const float kr = small ? r - 7.0f : r - 12.0f;   // Aussenradius des Knopfs
    if (kr < 6.0f)
        return;

    // --- weicher Schatten nach unten
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (Colours::black.withAlpha (0.10f));
        g.fillEllipse (Rectangle<float> ((kr + (float) i * 1.6f) * 2.0f, (kr + (float) i * 1.6f) * 2.0f).withCentre (c.translated (1.0f, 3.5f)));
    }

    // --- Raendelrand
    g.setGradientFill (ColourGradient (Colour (0xff3a3a3c), c.x - kr, c.y - kr, Colour (0xff101011), c.x + kr, c.y + kr, false));
    g.fillEllipse (Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c));
    const int notches = kr > 30.0f ? 60 : 44;
    const float lightAngle = -2.3f;        // Licht von oben links
    for (int i = 0; i < notches; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) notches;
        const float lit = 0.5f + 0.5f * std::cos (a - lightAngle - MathConstants<float>::halfPi);
        const Point<float> d (std::cos (a), std::sin (a));
        g.setColour (Colour (0xffbdbdbd).withAlpha (0.10f + 0.45f * lit));
        g.drawLine ({ c + d * (kr * 0.84f), c + d * (kr - 0.8f) }, 1.0f);
    }
    g.setColour (Colours::black);
    g.drawEllipse (Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c), 1.0f);

    // --- Kappe
    const float cr = kr * 0.80f;
    auto cap = Rectangle<float> (cr * 2.0f, cr * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xff3d3d40), c.x - cr * 0.45f, c.y - cr * 0.55f,
                                       Colour (0xff0e0e0f), c.x + cr * 0.6f, c.y + cr * 0.9f, true));
    g.fillEllipse (cap);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), c.x - cr * 0.3f, c.y - cr * 0.6f,
                                       Colours::transparentWhite, c.x - cr * 0.3f, c.y + cr * 0.1f, false));
    g.fillEllipse (cap.reduced (cr * 0.12f).translated (-cr * 0.08f, -cr * 0.10f));
    g.setColour (Colours::black.withAlpha (0.9f));
    g.drawEllipse (cap, 1.0f);
    g.setColour (Colours::white.withAlpha (0.07f));
    g.drawEllipse (cap.reduced (1.2f).translated (0.0f, -0.4f), 0.8f);

    // --- leuchtende Zeigerlinie (eingravierte Rille)
    const Point<float> d (std::sin (angle), -std::cos (angle));
    const Line<float> ptr (c + d * (cr * 0.30f), c + d * (cr * 0.88f));
    g.setColour (Colours::black.withAlpha (0.8f));
    g.drawLine (ptr, 4.0f);
    g.setColour (ac.withAlpha (0.22f));
    g.drawLine (ptr, 6.5f);
    g.setColour (ac);
    g.drawLine (ptr, 2.4f);
    g.setColour (accentHi.withAlpha (s.isEnabled() ? 0.8f : 0.0f));
    g.drawLine (ptr, 0.9f);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto track = r.withSizeKeepingCentre (r.getWidth(), (float) s.getProperties().getWithDefault ("track", 4.0f));
    g.setColour (col::track);
    g.fillRoundedRectangle (track, track.getHeight() * 0.5f);
    const bool enabled = s.isEnabled();
    g.setColour (enabled ? col::accent : col::dim);
    if ((bool) s.getProperties().getWithDefault ("bipolar", false))
    {
        const float c = track.getCentreX();
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (c, pos), track.getY(), juce::jmax (c, pos), track.getBottom()), track.getHeight() * 0.5f);
    }
    else
        g.fillRoundedRectangle (track.withRight (pos), track.getHeight() * 0.5f);
    const float d = (float) s.getProperties().getWithDefault ("thumb", 14.0f);
    auto thumb = juce::Rectangle<float> (d, d).withCentre ({ pos, r.getCentreY() });
    g.setColour (enabled ? juce::Colours::white : col::label);
    g.fillEllipse (thumb);
    g.setColour (juce::Colour (0xff0a0a0a));
    g.drawEllipse (thumb, 1.0f);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float rad = r.getHeight() * 0.5f;
    auto c = b.getToggleState() ? col::segSel : col::segBg;
    if (down) c = c.brighter (0.12f);
    else if (over) c = c.brighter (0.06f);
    g.setColour (c);
    g.fillRoundedRectangle (r, rad);
    g.setColour (col::pillBorder);
    g.drawRoundedRectangle (r, rad, 1.0f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const bool on = b.getToggleState();
    g.setFont (font (on ? Weight::Bold : Weight::SemiBold, 12.0f, 0.08f));
    g.setColour (b.isEnabled() ? (on || over ? col::text : col::label) : col::dim);
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), juce::Justification::centred, false);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&)  { return font (Weight::SemiBold, 13.0f, 0.06f); }
juce::Font LookAndFeel::getLabelFont (juce::Label& l)      { return font (Weight::SemiBold, l.getFont().getHeight(), 0.04f); }
juce::Font LookAndFeel::getPopupMenuFont()                 { return font (Weight::Medium, 14.0f, 0.03f); }
juce::Font LookAndFeel::getSliderPopupFont (juce::Slider&) { return valueFont(); }

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (col::segBg);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (col::pillBorder);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 18.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.0f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (col::label);
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (12, 1, box.getWidth() - 32, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centred);
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
    g.setColour (col::pillBorder);
    g.drawRect (0, 0, w, h, 1);
}

void LookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    auto r = juce::Rectangle<int> (w, h).toFloat();
    g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::pillBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    g.setColour (col::text);
    g.setFont (font (Weight::Medium, 12.5f, 0.02f));
    g.drawFittedText (text, juce::Rectangle<int> (w, h).reduced (10, 6), juce::Justification::centredLeft, 4);
}

juce::Rectangle<int> LookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    const auto f = font (Weight::Medium, 12.5f, 0.02f);
    const int w = juce::jmin (380, (int) juce::GlyphArrangement::getStringWidth (f, text) + 24);
    const int lines = (int) std::ceil ((juce::GlyphArrangement::getStringWidth (f, text) + 24) / 380.0f);
    const int h = 14 + lines * 17;
    return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 18,
                                 pos.y > parent.getCentreY() ? pos.y - (h + 12) : pos.y + 18, w, h)
               .constrainedWithin (parent);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineWhenEditingColourId, col::accent);
    l->setColour (juce::Label::backgroundWhenEditingColourId, col::segBg);
    l->setFont (valueFont());
    return l;
}

//==============================================================================
void FineSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onContextMenu) onContextMenu();
        return;
    }
    juce::Slider::mouseDown (e);   // starts the host gesture, handles double-click reset
    dragProportion = valueToProportionOfLength (getValue());
    lastPos = e.position;
}

void FineSlider::mouseDrag (const juce::MouseEvent& e)
{
    if (! isEnabled() || e.mods.isPopupMenu() || getSliderStyle() != juce::Slider::RotaryHorizontalVerticalDrag)
    {
        juce::Slider::mouseDrag (e);
        return;
    }
    const auto delta = e.position - lastPos;
    lastPos = e.position;
    const double pixelsForFullRange = e.mods.isShiftDown() ? 1000.0 : 200.0;
    dragProportion = juce::jlimit (0.0, 1.0, dragProportion + (delta.x - delta.y) / pixelsForFullRange);
    setValue (proportionOfLengthToValue (dragProportion), juce::sendNotificationSync);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& label, bool bipolar)
    : state (s), paramId (id), param (*s.getParameter (id)), labelText (label.toUpperCase())
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setMouseDragSensitivity (200);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, col::text);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setPopupMenuEnabled (false);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    slider.onContextMenu = [this] { showMenu(); };
    slider.setTooltip (param.getName (64) + juce::String::fromUTF8 (" \xe2\x80\x93 drag (Shift = fine), double-click = default, "
                                                                     "click the value to type it, right-click = lock for the dice"));
    setName (id);
    addAndMakeVisible (slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (16);
    slider.setBounds (r.withTrimmedTop (4));
}

juce::Rectangle<float> Knob::knobCircle() const
{
    auto layout = slider.getLookAndFeel().getSliderLayout (const_cast<FineSlider&> (slider));
    auto b = layout.sliderBounds.toFloat().translated ((float) slider.getX(), (float) slider.getY()).reduced (2.0f);
    const float d = juce::jmin (b.getWidth(), b.getHeight());
    return b.withSizeKeepingCentre (d, d);
}

void Knob::refreshMod()
{
    if (! getModOffset) return;
    const float v = getModOffset();
    if (std::abs (v - shownMod) > 0.002f) { shownMod = v; repaint(); }
}

void Knob::updateValueColour()
{
    juce::Colour c = col::text;
    if (lockStep >= 0)
        c = std::isnan (lockProc->getLock (lockStep, lockSlot)) ? col::dim.brighter (0.4f) : col::accent;
    // colour the value label directly: changing the slider's colour would rebuild its text box
    for (auto* ch : slider.getChildren())
        if (auto* l = dynamic_cast<juce::Label*> (ch))
            if (l->findColour (juce::Label::textColourId) != c)
            {
                l->setColour (juce::Label::textColourId, c);
                l->repaint();
            }
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    const auto circle = knobCircle();
    const auto c = circle.getCentre();
    const float r = circle.getWidth() * 0.5f;
    const float start = juce::degreesToRadians (225.0f), end = juce::degreesToRadians (495.0f);

    if (lockStep >= 0)
    {
        // P-lock edit: orange ring marks the knobs that edit the selected step
        g.setColour (col::accent.withAlpha (0.55f));
        g.drawEllipse (circle.expanded (3.0f), 1.2f);
    }
    else if (std::abs (shownMod) > 0.002f)
    {
        const float base = param.getValue();
        const float to   = juce::jlimit (0.0f, 1.0f, base + shownMod);
        const float rr = r + 3.0f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, start + juce::jmin (base, to) * (end - start),
                           start + juce::jmax (base, to) * (end - start), true);
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.strokePath (arc, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float a = start + to * (end - start);
        g.fillEllipse (c.x + rr * std::sin (a) - 2.5f, c.y - rr * std::cos (a) - 2.5f, 5.0f, 5.0f);
    }
    if (dragHover)
    {
        g.setColour (col::accent);
        g.drawEllipse (circle.expanded (5.0f), 1.8f);
    }
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return onModDrop != nullptr && d.description.toString().startsWith ("mod:");
}

void Knob::itemDropped (const SourceDetails& d)
{
    dragHover = false;
    if (onModDrop) onModDrop (d.description.toString().fromFirstOccurrenceOf ("mod:", false, false).getIntValue());
    repaint();
}

void Knob::refreshLock()
{
    if (lockProc == nullptr || lockSlot < 0) return;
    const int st = lockProc->getLockEditStep();
    if (st == lockStep) { if (st >= 0) updateValueColour(); return; }
    lockStep = st;

    if (st >= 0)
    {
        attachment.reset();                                    // the knob now edits the step's lock
        const float v = lockProc->getLock (st, lockSlot);
        slider.setValue (std::isnan (v) ? param.convertFrom0to1 (param.getValue()) : v, juce::dontSendNotification);
        slider.onValueChange = [this]
        {
            if (lockStep >= 0) lockProc->setLock (lockStep, lockSlot, (float) slider.getValue());
            updateValueColour();
            repaint();
        };
    }
    else
    {
        slider.onValueChange = [this] { repaint(); };
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
    }
    updateValueColour();
    repaint();
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu();
}

void Knob::showMenu()
{
    juce::PopupMenu m;
    if (lockStep >= 0)
    {
        const bool has = ! std::isnan (lockProc->getLock (lockStep, lockSlot));
        m.addItem (3, "Clear P-lock on step " + juce::String (lockStep + 1), has);
        m.addSeparator();
    }
    if (toggleLock)
    {
        const bool locked = isLocked && isLocked();
        m.addItem (1, locked ? "Unlock (Dice changes it)" : "Lock (Dice keeps it)");
    }
    if (lockStep < 0) m.addItem (2, "Reset to default");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r)
    {
        if (r == 1 && toggleLock) { toggleLock(); repaint(); }
        if (r == 2) param.setValueNotifyingHost (param.getDefaultValue());
        if (r == 3 && lockStep >= 0)
        {
            lockProc->clearLock (lockStep, lockSlot);
            slider.setValue (param.convertFrom0to1 (param.getValue()), juce::dontSendNotification);
            updateValueColour();
            repaint();
        }
    });
}

void Knob::paint (juce::Graphics& g)
{
    auto cap = getLocalBounds().toFloat().removeFromTop (16.0f).expanded (2.0f, 0.0f);
    const bool editing = lockStep >= 0;
    auto f = captionFont();
    const float w = juce::GlyphArrangement::getStringWidth (f, labelText);
    if (w > cap.getWidth() && w > 0.0f)
        f = font (Weight::SemiBold, juce::jmax (7.5f, f.getHeight() * cap.getWidth() / w), 0.10f);
    g.setColour (editing ? col::accent : col::label);
    drawSpaced (g, labelText, cap, juce::Justification::centred, f);

    if (isLocked && isLocked())
    {
        // small lock symbol at the top right (locked for the dice)
        auto lk = juce::Rectangle<float> (cap.getRight() - 9.0f, cap.getBottom() + 3.0f, 8.0f, 6.5f);
        g.setColour (col::accent);
        g.fillRoundedRectangle (lk, 1.2f);
        juce::Path shackle;
        shackle.addCentredArc (lk.getCentreX(), lk.getY(), 2.6f, 3.0f, 0.0f, -juce::MathConstants<float>::halfPi,
                               juce::MathConstants<float>::halfPi, true);
        g.strokePath (shackle, juce::PathStrokeType (1.2f));
    }
}

//==============================================================================
Segmented::Segmented (juce::RangedAudioParameter& p, juce::StringArray l) : labels (std::move (l))
{
    attachment = std::make_unique<juce::ParameterAttachment> (p, [this] (float v)
    {
        selected = juce::jlimit (0, labels.size() - 1, juce::roundToInt (v));
        repaint();
    });
    attachment->sendInitialUpdate();
}

Segmented::Segmented (juce::StringArray l, std::function<void (int)> cb) : labels (std::move (l)), onSelect (std::move (cb)) {}

juce::Rectangle<float> Segmented::itemBounds (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (4.0f);
    const float w = r.getWidth() / (float) juce::jmax (1, labels.size());
    return { r.getX() + (float) i * w, r.getY(), w, r.getHeight() };
}

int Segmented::itemAt (juce::Point<float> p) const
{
    for (int i = 0; i < labels.size(); ++i)
        if (itemBounds (i).expanded (2.0f).contains (p)) return i;
    return -1;
}

void Segmented::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::segBg);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (col::pillBorder);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);

    for (int i = 0; i < labels.size(); ++i)
    {
        auto ib = itemBounds (i);
        const bool on = i == selected;
        if (on)
        {
            g.setColour (col::segSel);
            g.fillRoundedRectangle (ib, ib.getHeight() * 0.5f);
        }
        auto f = font (on ? Weight::Bold : Weight::SemiBold, 12.0f, 0.08f);
        const float tw = juce::GlyphArrangement::getStringWidth (f, labels[i]);
        const float avail = ib.getWidth() - 8.0f;
        if (tw > avail && tw > 0.0f)
            f = font (on ? Weight::Bold : Weight::SemiBold, juce::jmax (8.0f, 12.0f * avail / tw), 0.02f);
        g.setFont (f);
        g.setColour (on ? col::text : (i == hover ? col::text.withAlpha (0.8f) : col::label));
        g.drawText (labels[i], ib, juce::Justification::centred, false);
    }
}

void Segmented::mouseDown (const juce::MouseEvent& e)
{
    const int i = itemAt (e.position);
    if (i < 0) return;
    if (attachment) attachment->setValueAsCompleteGesture ((float) i);
    else { selected = i; repaint(); if (onSelect) onSelect (i); }
}

void Segmented::mouseMove (const juce::MouseEvent& e)
{
    const int i = itemAt (e.position);
    if (i != hover) { hover = i; repaint(); }
}

void Segmented::mouseExit (const juce::MouseEvent&) { hover = -1; repaint(); }

void PillButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    auto c = on ? col::segSel : col::segBg;
    if (down) c = c.brighter (0.12f);
    else if (over) c = c.brighter (0.06f);
    g.setColour (c);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? col::accent.withAlpha (0.7f) : col::pillBorder);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    g.setColour (isEnabled() ? (on ? col::accent : (over ? col::text : col::label)) : col::dim);
    drawSpaced (g, getButtonText(), r, juce::Justification::centred, font (on ? Weight::Bold : Weight::SemiBold, 11.5f, 0.08f));
}

//==============================================================================
Toggle::Toggle (juce::RangedAudioParameter& p)
    : attachment (p, [this] (float v) { on = v > 0.5f; repaint(); })
{
    attachment.sendInitialUpdate();
}

void Toggle::paint (juce::Graphics& g)
{
    // outSIDer pill switch: 22 px high, 1.85 x as wide, centred
    auto b = getLocalBounds().toFloat();
    const float h = juce::jmin (22.0f, b.getHeight());
    const float w = h * 1.85f;
    auto sw = juce::Rectangle<float> (w, h).withCentre (b.getCentre());
    g.setColour (on ? col::accent : juce::Colour (0xff262626));
    g.fillRoundedRectangle (sw, h / 2.0f);
    if (! on)
    {
        g.setColour (col::pillBorder);
        g.drawRoundedRectangle (sw.reduced (0.5f), h / 2.0f, 1.0f);
    }
    const float kd = h - 6.0f;
    auto knob = juce::Rectangle<float> (kd, kd).withCentre ({ on ? sw.getRight() - h / 2.0f : sw.getX() + h / 2.0f, sw.getCentreY() });
    g.setColour (on ? juce::Colours::white : (isMouseOver() ? juce::Colour (0xffaaaaaa) : juce::Colour (0xff8a8a8a)));
    g.fillEllipse (knob);
}

void Toggle::mouseDown (const juce::MouseEvent&) { attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

//==============================================================================
BufferView::BufferView (HeisenBoxProcessor& p) : proc (p)
{
    startTimerHz (40);
    setMouseCursor (juce::MouseCursor::IBeamCursor);
    setTooltip ("Click or drag in the buffer to move the play position");
}

void BufferView::timerCallback()
{
    if (proc.consumeOnsetFlash()) flash = 1.0f;
    else flash *= 0.85f;
    if (dragX >= 0.0f) scrubTo (dragX);   // hold position while the mouse is down
    repaint();
}

void BufferView::scrubTo (float x)
{
    if (waveArea.getWidth() <= 0.0f) return;
    proc.requestAnchor ((double) ((x - waveArea.getX()) / waveArea.getWidth()));
}

void BufferView::mouseDown (const juce::MouseEvent& e)
{
    if (! waveArea.expanded (0.0f, 10.0f).contains (e.position)) return;
    dragX = juce::jlimit (waveArea.getX(), waveArea.getRight(), e.position.x);
    scrubTo (dragX);
}

void BufferView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragX < 0.0f) return;
    dragX = juce::jlimit (waveArea.getX(), waveArea.getRight(), e.position.x);
    scrubTo (dragX);
}

void BufferView::mouseUp (const juce::MouseEvent&) { dragX = -1.0f; }

void BufferView::mouseMove (const juce::MouseEvent& e)
{
    hoverX = waveArea.contains (e.position) ? e.position.x : -1.0f;
}

void BufferView::paint (juce::Graphics& g)
{
    auto& eng = proc.engine;
    auto bounds = getLocalBounds().toFloat();
    drawPanel (g, bounds);

    auto header = bounds.reduced (22.0f, 0.0f).withTrimmedTop (6.0f).removeFromTop (40.0f);
    drawSectionLabel (g, "Buffer", header.getX(), header.getCentreY() - 8.0f, 200.0f);

    // transient indicator
    {
        auto dot = juce::Rectangle<float> (header.getX() + 84.0f, header.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (col::track);
        g.fillEllipse (dot);
        if (flash > 0.02f)
        {
            g.setColour (col::accent.withAlpha (flash));
            g.fillEllipse (dot);
            g.setColour (col::accent.withAlpha (flash * 0.25f));
            g.fillEllipse (dot.expanded (5.0f));
        }
    }

    g.setColour (col::label);
    drawSpaced (g, "FREEZE AT", { header.getX() + 130.0f, header.getCentreY() - 9.0f, 110.0f, 18.0f },
                juce::Justification::centredLeft, captionFont());

    const bool frozen = proc.apvts.getRawParameterValue (pid::freeze)->load() > 0.5f && ! proc.isFreezeArmed();
    const bool armed  = proc.isFreezeArmed();
    const double win = juce::jmax (64.0, eng.getDisplayWindow());
    const double sr  = juce::jmax (1.0, proc.getSampleRate());
    const auto grid = proc.getGridInfo();
    {
        juce::String info = juce::String (win / sr, 2) + " s";
        if (proc.apvts.getRawParameterValue (pid::sync)->load() > 0.5f && grid.bpm > 0.0)
        {
            const double beats = win / (sr * 60.0 / grid.bpm);
            info = beats >= 4.0 ? juce::String (beats / 4.0, beats >= 8.0 ? 0 : 0) + (beats >= 8.0 ? " BARS" : " BAR")
                                : juce::String (beats, 0) + (beats > 1.5 ? " BEATS" : " BEAT");
        }
        if (frozen) info = juce::String::fromUTF8 ("FROZEN  \xc2\xb7  ") + info;
        if (armed)  info = juce::String::fromUTF8 ("ARMED  \xc2\xb7  ") + info;
        const bool blinkOn = ! armed || (juce::Time::getMillisecondCounter() / 250) % 2 == 0;
        g.setColour (frozen || armed ? col::accent.withAlpha (blinkOn ? 1.0f : 0.35f) : col::label);
        drawSpaced (g, info, header, juce::Justification::centredRight, captionFont());
    }

    auto area = bounds.reduced (20.0f, 0.0f).withTrimmedTop (48.0f).withTrimmedBottom (18.0f);
    drawWell (g, area, 10.0f);

    auto wave = area.reduced (10.0f, 8.0f);
    waveArea = wave;
    const float mid = wave.getCentreY();
    const float halfH = wave.getHeight() * 0.5f;

    g.setColour (col::border);
    g.drawHorizontalLine ((int) mid, wave.getX(), wave.getRight());

    const auto writeNow = (double) eng.getDisplayWrite();
    const double startS = writeNow - win;
    const int cols = (int) wave.getWidth();
    const double spp = win / (double) juce::jmax (1, cols);

    // waveform as mirrored bars
    juce::Path wf;
    for (int x = 0; x < cols; x += 2)
    {
        const double s0 = startS + spp * x;
        const double s1 = s0 + spp * 2.0;
        auto b0 = (juce::int64) std::floor (s0 / (double) (1 << hg::GrainEngine::kPeakShift));
        auto b1 = juce::jmax (b0 + 1, (juce::int64) std::floor (s1 / (double) (1 << hg::GrainEngine::kPeakShift)));
        float pk = 0.0f;
        for (auto b = b0; b < b1; ++b) pk = juce::jmax (pk, eng.getPeak (b));
        const float hgt = juce::jmax (0.75f, juce::jmin (1.0f, std::sqrt (pk)) * halfH);
        wf.addRectangle (wave.getX() + (float) x, mid - hgt, 1.4f, hgt * 2.0f);
    }
    g.setColour (frozen ? col::accent.withAlpha (0.4f) : juce::Colour (0xff474747));
    g.fillPath (wf);

    auto xFor = [&] (double pos) { return wave.getX() + (float) ((pos - startS) / win) * wave.getWidth(); };

    // beat / bar grid while synced to a playing host
    if (grid.visible && grid.bpm > 0.0)
    {
        const double spb = sr * 60.0 / grid.bpm;
        const double beatEnd = grid.ppqAtWrite, beatStart = beatEnd - win / spb;
        if (win / spb < 256.0)
            for (double b = std::ceil (beatStart); b <= beatEnd; b += 1.0)
            {
                const double rel = (b - grid.barStart) / (double) juce::jmax (1, grid.beatsPerBar);
                const bool isBar = std::abs (rel - std::round (rel)) < 1e-6;
                const float x = xFor (writeNow - (beatEnd - b) * spb);
                if (isBar)
                {
                    g.setColour (col::text.withAlpha (0.38f));
                    g.fillRect (x - 0.75f, area.getY() + 2.0f, 1.5f, area.getHeight() - 4.0f);
                }
                else
                {
                    g.setColour (col::text.withAlpha (0.10f));
                    g.fillRect (x - 0.5f, wave.getY(), 1.0f, wave.getHeight());
                    g.setColour (col::text.withAlpha (0.45f));
                    g.fillRect (x - 0.5f, area.getY() + 2.0f, 1.0f, 7.0f);
                    g.fillRect (x - 0.5f, area.getBottom() - 9.0f, 1.0f, 7.0f);
                }
            }
    }

    // hover / scrub cursor
    const float cursorX = dragX >= 0.0f ? dragX : hoverX;
    if (cursorX >= 0.0f)
    {
        g.setColour (col::text.withAlpha (dragX >= 0.0f ? 0.5f : 0.15f));
        g.fillRect (cursorX - 0.5f, wave.getY(), 1.0f, wave.getHeight());
    }

    // anchor marker
    const double anchor = eng.getDisplayAnchor();
    if (anchor >= startS && anchor <= writeNow)
    {
        const float ax = xFor (anchor);
        juce::Path tri;
        tri.addTriangle (ax - 6.0f, area.getY() + 2.0f, ax + 6.0f, area.getY() + 2.0f, ax, area.getY() + 10.0f);
        g.setColour (col::accent);
        g.fillPath (tri);
        g.setColour (col::accent.withAlpha (0.25f));
        g.fillRect (ax - 0.5f, wave.getY(), 1.0f, wave.getHeight());
    }

    // grains as glowing particles: x = read position, y = stereo position, size = envelope
    for (int i = 0; i < hg::GrainEngine::kVoices; ++i)
    {
        const double p = eng.getDisplayVoicePos (i);
        if (p < 0.0 || p < startS || p > writeNow) continue;
        const float lvl = juce::jlimit (0.0f, 1.0f, eng.getDisplayVoiceLevel (i));
        const float px = xFor (p);
        const float py = mid - eng.getDisplayVoicePan (i) * halfH * 0.75f;
        const float rad = 2.5f + 5.5f * lvl;

        g.setColour (col::accent.withAlpha (0.12f * lvl));
        g.fillRect (px - 0.75f, wave.getY(), 1.5f, wave.getHeight());
        g.setColour (col::accent.withAlpha (0.18f * lvl + 0.04f));
        g.fillEllipse (px - rad * 2.4f, py - rad * 2.4f, rad * 4.8f, rad * 4.8f);
        g.setColour (col::accent.withAlpha (0.45f + 0.55f * lvl));
        g.fillEllipse (px - rad, py - rad, rad * 2.0f, rad * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.6f * lvl));
        g.fillEllipse (px - rad * 0.35f, py - rad * 0.35f, rad * 0.7f, rad * 0.7f);
    }

    // write head ("now")
    g.setColour (frozen ? col::dim : col::text.withAlpha (0.8f));
    g.fillRect (wave.getRight() - 1.0f, wave.getY(), 2.0f, wave.getHeight());
}

//==============================================================================
void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    // outSIDer: round pill, thin border, icon in text colour (accent on hover)
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? col::segSel : (over ? col::segBg.brighter (0.06f) : col::segBg));
    g.fillEllipse (r);
    g.setColour (col::pillBorder);
    g.drawEllipse (r, 1.0f);

    const auto c = r.getCentre();
    const float s = r.getWidth() * 0.44f;
    const auto ink = ! isEnabled() ? col::dim : (over ? col::accent : col::text.withAlpha (0.85f));
    g.setColour (ink);
    const juce::PathStrokeType stroke (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    if (icon == Icon::Save)
    {
        auto d = juce::Rectangle<float> (s, s).withCentre (c);
        const float cut = s * 0.22f;
        juce::Path body;
        body.startNewSubPath (d.getX(), d.getY());
        body.lineTo (d.getRight() - cut, d.getY());
        body.lineTo (d.getRight(), d.getY() + cut);
        body.lineTo (d.getRight(), d.getBottom());
        body.lineTo (d.getX(), d.getBottom());
        body.closeSubPath();
        g.strokePath (body, stroke);
        g.drawRect (juce::Rectangle<float> (d.getX() + s * 0.24f, d.getY(), s * 0.44f, s * 0.30f), 1.2f);
        g.fillRoundedRectangle (juce::Rectangle<float> (d.getX() + s * 0.18f, d.getY() + s * 0.56f, s * 0.64f, s * 0.30f), 1.0f);
    }
    else if (icon == Icon::Undo || icon == Icon::Redo)
    {
        const float dir = icon == Icon::Undo ? 1.0f : -1.0f;
        const float rr = s * 0.42f;
        juce::Path p;
        p.addCentredArc (c.x, c.y + 0.5f, rr, rr * 0.9f, 0.0f, -2.2f * dir, 1.3f * dir, true);
        g.strokePath (p, stroke);
        const auto tip = p.getPointAlongPath (0.0f);
        juce::Path head;
        head.addTriangle (tip.x - 3.0f * dir, tip.y - 0.5f, tip.x + 2.0f * dir, tip.y - 3.5f, tip.x + 1.6f * dir, tip.y + 2.8f);
        g.fillPath (head);
    }
    else if (icon == Icon::Dice)
    {
        auto d = juce::Rectangle<float> (s, s).withCentre (c);
        g.drawRoundedRectangle (d, 2.5f, 1.3f);
        for (auto pt : { juce::Point<float> (0.28f, 0.28f), { 0.72f, 0.28f }, { 0.5f, 0.5f }, { 0.28f, 0.72f }, { 0.72f, 0.72f } })
            g.fillEllipse (d.getX() + d.getWidth() * pt.x - 1.2f, d.getY() + d.getHeight() * pt.y - 1.2f, 2.4f, 2.4f);
    }
    else
    {
        // like outSIDer's "‹" / "›" buttons
        const float dir = icon == Icon::Prev ? -1.0f : 1.0f;
        juce::Path p;
        p.startNewSubPath (c.x - 1.8f * dir, c.y - 3.6f);
        p.lineTo (c.x + 1.8f * dir, c.y);
        p.lineTo (c.x - 1.8f * dir, c.y + 3.6f);
        g.setColour (over ? col::text : col::label);
        g.strokePath (p, stroke);
    }
}

//==============================================================================
PresetBar::PresetBar (PresetManager& m, std::function<void()> open, std::function<void()> saveFn)
    : pm (m), openBrowser (std::move (open))
{
    for (auto* b : { &prev, &next, &save }) addAndMakeVisible (b);
    prev.onClick = [this] { pm.step (-1); };
    next.onClick = [this] { pm.step (+1); };
    save.onClick = std::move (saveFn);
    prev.setTooltip ("Previous preset");
    next.setTooltip ("Next preset");
    save.setTooltip ("Save preset");
    pm.addChangeListener (this);
}

PresetBar::~PresetBar() { pm.removeChangeListener (this); }

void PresetBar::resized()
{
    // outSIDer: ‹ [category  name ⌄] ›  (save) - 34 px high pills
    auto r = getLocalBounds();
    const int h = r.getHeight();
    prev.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (6);
    save.setBounds (r.removeFromRight (h));
    r.removeFromRight (12);
    next.setBounds (r.removeFromRight (h));
    r.removeFromRight (6);
    boxArea = r;
}

void PresetBar::paint (juce::Graphics& g)
{
    const bool over = isMouseOver (true) && boxArea.contains (getMouseXYRelative());
    auto r = boxArea.toFloat().reduced (0.5f);
    g.setColour (over ? col::segBg.brighter (0.06f) : col::segBg);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (over ? col::dim : col::pillBorder);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);

    auto inner = boxArea.reduced (18, 0);
    const float ax = (float) inner.getRight() - 4.0f, ay = r.getCentreY();
    juce::Path arrow;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.0f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (over ? col::text : col::label);
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    inner.removeFromRight (18);

    const auto catFont = font (Weight::SemiBold, 9.5f, 0.14f);
    const auto cat = pm.getCurrentCategory().toUpperCase();
    const int cw = (int) stringWidth (catFont, cat) + 4;
    g.setColour (col::label);
    drawSpaced (g, cat, inner.removeFromLeft (cw).toFloat(), juce::Justification::centredLeft, catFont);
    g.setColour (col::text);
    g.setFont (font (Weight::SemiBold, 13.0f, 0.04f));
    g.drawText (pm.getCurrentName(), inner.withTrimmedRight (cw), juce::Justification::centred, true);
}

void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    if (boxArea.contains (e.getPosition()) && openBrowser) openBrowser();
}

//==============================================================================
class PresetBrowser::Grid : public juce::Component
{
public:
    explicit Grid (PresetBrowser& o) : owner (o) {}
    static constexpr int rowH = 40, gap = 10;

    juce::Array<PresetInfo> items;
    int hover = -1;

    void layout (const juce::Array<PresetInfo>& newItems, int width)
    {
        items = newItems;
        setSize (width, juce::jmax (1, ((items.size() + 1) / 2) * (rowH + 6)));
        repaint();
    }

    juce::Rectangle<int> cell (int n) const
    {
        const int w = (getWidth() - gap) / 2;
        return { (n % 2) * (w + gap), (n / 2) * (rowH + 6), w, rowH };
    }

    int cellAt (juce::Point<int> p) const
    {
        for (int n = 0; n < items.size(); ++n) if (cell (n).contains (p)) return n;
        return -1;
    }

    void paint (juce::Graphics& g) override
    {
        auto& pm = owner.pm;
        if (items.isEmpty())
        {
            g.setColour (col::label);
            drawSpaced (g, "NO PRESETS FOUND", getLocalBounds().withHeight (80).toFloat(), juce::Justification::centred, captionFont());
            return;
        }
        for (int n = 0; n < items.size(); ++n)
        {
            const auto& e = items.getReference (n);
            auto r = cell (n).toFloat();
            const bool cur = e.name == pm.getCurrentName() && e.isFactory == ! pm.isCurrentUser();

            g.setColour (cur ? col::segSel : (n == hover ? col::segBg.brighter (0.05f) : col::segBg));
            g.fillRoundedRectangle (r, 10.0f);
            g.setColour (cur ? col::accent.withAlpha (0.7f) : col::pillBorder);
            g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

            auto inner = cell (n).reduced (16, 0);
            auto tags = inner.removeFromRight (130);
            const auto tagFont = font (Weight::SemiBold, 9.5f, 0.14f);
            g.setColour (col::label);
            drawSpaced (g, e.category.toUpperCase(), tags.toFloat(), juce::Justification::centredRight, tagFont);
            if (! e.isFactory)
            {
                const int tw = (int) stringWidth (tagFont, e.category.toUpperCase());
                auto ut = tags.withTrimmedRight (tw + 10).removeFromRight (40).withSizeKeepingCentre (40, 18).toFloat();
                g.setColour (col::accent.withAlpha (0.18f));
                g.fillRoundedRectangle (ut, 9.0f);
                g.setColour (col::accent);
                drawSpaced (g, "USER", ut, juce::Justification::centred, tagFont);
            }

            const auto weight = cur ? Weight::Bold : Weight::SemiBold;
            float size = 13.5f;
            auto f = font (weight, size, 0.02f);
            const float room = (float) inner.getWidth() - 4.0f;
            const float w = stringWidth (f, e.name);
            if (w > room) { size = juce::jmax (10.0f, size * room / w); f = font (weight, size, 0.0f); }
            g.setFont (f);
            g.setColour (cur ? col::accent : col::text);
            g.drawText (e.name, inner, juce::Justification::centredLeft, true);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { auto h = cellAt (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override   { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int n = cellAt (e.getPosition());
        if (n < 0) return;
        owner.pm.load (items.getReference (n));
        repaint();
        if (e.getNumberOfClicks() >= 2 && owner.onClose) owner.onClose();
    }

private:
    PresetBrowser& owner;
};

PresetBrowser::PresetBrowser (PresetManager& m)
    : pm (m), source (juce::StringArray { "All", "Factory", "User" }, [this] (int) { rebuild(); })
{
    setWantsKeyboardFocus (true);
    grid = std::make_unique<Grid> (*this);
    viewport.setViewedComponent (grid.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (6);
    viewport.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, juce::Colours::white.withAlpha (0.18f));

    search.setFont (font (Weight::Medium, 13.5f, 0.02f));
    search.setIndents (16, 0);
    search.setJustification (juce::Justification::centredLeft);
    search.setColour (juce::TextEditor::backgroundColourId, col::segBg);
    search.setColour (juce::TextEditor::outlineColourId, col::pillBorder);
    search.setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
    search.setTextToShowWhenEmpty ("Search", col::dim);
    search.onTextChange = [this] { rebuild(); };
    search.onEscapeKey = [this] { if (search.isEmpty()) { if (onClose) onClose(); } else { search.clear(); rebuild(); } };

    showFolder.onClick = [] { auto f = PresetManager::userPresetFolder(); f.createDirectory(); f.startAsProcess(); };
    close.onClick = [this] { if (onClose) onClose(); };
    close.setToggleState (true, juce::dontSendNotification);

    for (auto* c : std::initializer_list<juce::Component*> { &source, &search, &viewport, &showFolder, &close })
        addAndMakeVisible (c);
}

PresetBrowser::~PresetBrowser() = default;

juce::Rectangle<int> PresetBrowser::card() const          { return getLocalBounds().withSizeKeepingCentre (920, 680); }
juce::Rectangle<int> PresetBrowser::categoryArea() const
{
    auto c = card();
    return { c.getX() + 24, c.getY() + 84, 180, c.getHeight() - 84 - 80 };
}
juce::Rectangle<int> PresetBrowser::categoryRow (int i) const
{
    auto a = categoryArea();
    return { a.getX(), a.getY() + i * 40, a.getWidth(), 34 };
}

int PresetBrowser::countFor (int ci) const
{
    int n = 0;
    for (auto& e : all)
    {
        if (source.getSelected() == 1 && ! e.isFactory) continue;
        if (source.getSelected() == 2 && e.isFactory) continue;
        if (ci == 0 || e.category == PresetManager::categories()[ci - 1]) ++n;
    }
    return n;
}

void PresetBrowser::refresh()
{
    all = pm.getAllPresets();
    rebuild();
}

void PresetBrowser::rebuild()
{
    juce::Array<PresetInfo> items;
    const auto q = search.getText().trim();
    for (auto& p : all)
    {
        if (category > 0 && p.category != PresetManager::categories()[category - 1]) continue;
        if (source.getSelected() == 1 && ! p.isFactory) continue;
        if (source.getSelected() == 2 && p.isFactory) continue;
        if (q.isNotEmpty() && ! p.name.containsIgnoreCase (q) && ! p.category.containsIgnoreCase (q)) continue;
        items.add (p);
    }
    visibleCount = items.size();
    grid->layout (items, juce::jmax (100, viewport.getWidth() - 12));
    repaint();
}

void PresetBrowser::resized()
{
    auto c = card();
    search.setBounds (c.getRight() - 30 - 280, c.getY() + 24, 280, 36);
    const int lx = categoryArea().getRight() + 24;
    source.setBounds (lx, c.getY() + 84, 300, 34);
    viewport.setBounds (lx, c.getY() + 134, c.getRight() - 30 - lx, c.getHeight() - 134 - 80);
    const int by = c.getBottom() - 58;
    showFolder.setBounds (c.getX() + 30, by, 140, 34);
    close.setBounds (c.getRight() - 30 - 120, by, 120, 34);
    rebuild();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto c = card().toFloat();
    g.setColour (juce::Colour (0xff0d0d0d));
    g.fillRoundedRectangle (c, 16.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (c.reduced (0.5f), 16.0f, 1.0f);

    g.setColour (col::text);
    drawSpaced (g, "PRESETS", { c.getX() + 30.0f, c.getY() + 26.0f, 300.0f, 32.0f }, juce::Justification::centredLeft,
                font (Weight::Bold, 15.0f, 0.18f));

    const int sx = categoryArea().getRight() + 12;
    g.setColour (col::border);
    g.drawVerticalLine (sx, (float) categoryArea().getY(), (float) categoryArea().getBottom());

    for (int i = 0; i <= PresetManager::categories().size(); ++i)
    {
        auto r = categoryRow (i);
        const bool sel = i == category;
        if (sel || i == hoverCategory)
        {
            g.setColour (sel ? col::segSel : col::segBg);
            g.fillRoundedRectangle (r.toFloat(), r.getHeight() * 0.5f);
        }
        auto t = r.reduced (16, 0).toFloat();
        const juce::String name = i == 0 ? juce::String ("ALL") : PresetManager::categories()[i - 1];
        g.setColour (sel ? col::accent : (i == hoverCategory ? col::text : col::label));
        drawSpaced (g, name.toUpperCase(), t, juce::Justification::centredLeft, font (sel ? Weight::Bold : Weight::SemiBold, 12.0f, 0.12f));
        g.setColour (col::dim.brighter (0.3f));
        drawSpaced (g, juce::String (countFor (i)), t, juce::Justification::centredRight, font (Weight::Medium, 11.0f, 0.02f));
    }

    g.setColour (col::label);
    drawSpaced (g, juce::String (visibleCount) + (visibleCount == 1 ? " preset" : " presets"),
                source.getBounds().withX (source.getRight() + 16).withWidth (200).toFloat(), juce::Justification::centredLeft,
                font (Weight::Medium, 11.0f, 0.04f));

    g.setColour (col::dim.brighter (0.3f));
    drawSpaced (g, juce::String::fromUTF8 ("Click to load  \xc2\xb7  double-click to load and close"),
                juce::Rectangle<int> (showFolder.getRight() + 16, (int) c.getBottom() - 58,
                                      close.getX() - 32 - showFolder.getRight(), 34).toFloat(),
                juce::Justification::centred, font (Weight::Medium, 11.0f, 0.03f));
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i <= PresetManager::categories().size(); ++i)
        if (categoryRow (i).contains (e.getPosition())) { category = i; rebuild(); return; }
}

void PresetBrowser::mouseUp (const juce::MouseEvent& e)
{
    if (! card().contains (e.getPosition()) && e.mouseWasClicked() && onClose) onClose();
}

void PresetBrowser::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i <= PresetManager::categories().size(); ++i)
        if (categoryRow (i).contains (e.getPosition())) h = i;
    if (h != hoverCategory) { hoverCategory = h; repaint(); }
}

void PresetBrowser::mouseExit (const juce::MouseEvent&)
{
    if (hoverCategory != -1) { hoverCategory = -1; repaint(); }
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    return false;
}

//==============================================================================
ModSource::ModSource (HeisenBoxProcessor& p, int src, juce::String n, bool bi)
    : proc (p), source (src), name (std::move (n)), bipolar (bi)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag onto any knob to modulate it");
    startTimerHz (30);
}

void ModSource::timerCallback()
{
    history[(size_t) writePos] = proc.getSourceValue (source);
    writePos = (writePos + 1) % (int) history.size();
    repaint();
}

void ModSource::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto top = r.removeFromTop (30.0f);
    g.setColour (col::text);
    drawSpaced (g, name.toUpperCase(), top.withTrimmedRight (40.0f), juce::Justification::centredLeft, font (Weight::Bold, 12.0f, 0.14f));

    // drag handle
    auto h = top.removeFromRight (26.0f).withSizeKeepingCentre (24.0f, 24.0f);
    g.setColour (col::accent.withAlpha (dragStarted ? 1.0f : 0.85f));
    g.fillEllipse (h);
    g.setColour (juce::Colour (0xff0a0a0a));
    const auto c = h.getCentre();
    for (int k = 0; k < 4; ++k)
    {
        const float a = juce::MathConstants<float>::halfPi * (float) k;
        const juce::Point<float> tip (c.x + 7.0f * std::cos (a), c.y + 7.0f * std::sin (a));
        g.drawLine ({ c, tip }, 1.5f);
    }

    // scope
    auto scope = r.reduced (0.0f, 4.0f);
    drawWell (g, scope, 8.0f);
    juce::Path line;
    for (int i = 0; i < (int) history.size(); ++i)
    {
        const float v = history[(size_t) ((writePos + i) % (int) history.size())];
        const float y = bipolar ? scope.getCentreY() - v * scope.getHeight() * 0.42f
                                : scope.getBottom() - 4.0f - juce::jlimit (0.0f, 1.0f, v) * (scope.getHeight() - 8.0f);
        const float x = scope.getX() + 4.0f + (scope.getWidth() - 8.0f) * (float) i / (float) (history.size() - 1);
        if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }
    g.setColour (col::accent);
    g.strokePath (line, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void ModSource::mouseDown (const juce::MouseEvent&) { dragStarted = false; }

void ModSource::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 4) return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        juce::Image img (juce::Image::ARGB, 26, 26, true);
        {
            juce::Graphics g (img);
            g.setColour (col::accent);
            g.fillEllipse (1.0f, 1.0f, 24.0f, 24.0f);
        }
        dragStarted = true;
        container->startDragging ("mod:" + juce::String (source), this, juce::ScaledImage (img));
    }
}

//==============================================================================
ModSlotRow::ModSlotRow (HeisenBoxProcessor& p, int s)
    : proc (p), slot (s), amountAttachment (p.apvts, pid::modAmt (s), amount)
{
    amount.setSliderStyle (juce::Slider::LinearHorizontal);
    amount.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    amount.getProperties().set ("bipolar", true);
    amount.getProperties().set ("thumb", 12.0f);
    amount.getProperties().set ("track", 4.0f);
    amount.setDoubleClickReturnValue (true, 50.0);
    amount.onValueChange = [this] { repaint(); };
    remove.onClick = [this]
    {
        if (auto* prm = proc.apvts.getParameter (pid::modSrc (slot))) prm->setValueNotifyingHost (0.0f);
    };
    remove.setTooltip ("Remove modulation");
    addChildComponent (amount);
    addChildComponent (remove);
    startTimerHz (8);
}

void ModSlotRow::timerCallback()
{
    const int src = (int) proc.apvts.getRawParameterValue (pid::modSrc (slot))->load();
    const int dst = (int) proc.apvts.getRawParameterValue (pid::modDst (slot))->load();
    if (src != lastSrc || dst != lastDst)
    {
        lastSrc = src; lastDst = dst;
        amount.setVisible (src > 0);
        remove.setVisible (src > 0);
        repaint();
    }
}

void ModSlotRow::resized()
{
    auto r = getLocalBounds().reduced (12, 4);
    auto top = r.removeFromTop (20);
    remove.setBounds (top.removeFromRight (26).withSizeKeepingCentre (26, 20));
    r.removeFromRight (40);
    amount.setBounds (r.removeFromTop (18));
}

void ModSlotRow::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (lastSrc > 0 ? col::segBg : col::well);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (col::pillBorder);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    auto inner = getLocalBounds().toFloat().reduced (12.0f, 4.0f);
    auto top = inner.removeFromTop (20.0f);
    if (lastSrc <= 0)
    {
        g.setColour (col::dim);
        drawSpaced (g, "EMPTY SLOT", getLocalBounds().toFloat(), juce::Justification::centred, captionFont());
        return;
    }
    const auto text = mod::sourceNames[lastSrc].toUpperCase() + juce::String::fromUTF8 ("  \xe2\x86\x92  ")
                    + juce::String (mod::targets[(size_t) juce::jlimit (0, (int) mod::targets.size() - 1, lastDst)].name).toUpperCase();
    g.setColour (col::text);
    drawSpaced (g, text, top.withTrimmedRight (26.0f), juce::Justification::centredLeft, font (Weight::SemiBold, 11.0f, 0.10f));
    g.setColour (col::label);
    const float amt = proc.apvts.getRawParameterValue (pid::modAmt (slot))->load();
    drawSpaced (g, (amt > 0 ? "+" : "") + juce::String (juce::roundToInt (amt)) + "%",
                inner.removeFromTop (18.0f).removeFromRight (38.0f), juce::Justification::centredRight, font (Weight::SemiBold, 10.5f, 0.04f));
}

//==============================================================================
namespace
{
    constexpr float kLabelW = 70.0f, kGap = 6.0f;
    constexpr float laneH[4] = { 38.0f, 44.0f, 44.0f, 28.0f };
    const char* laneNames[4] = { "TRIG", "REPEAT", "PITCH", "REV" };
}

StepGrid::StepGrid (HeisenBoxProcessor& p) : proc (p) { startTimerHz (25); }

void StepGrid::timerCallback()
{
    const int st = proc.getCurrentStep() * 100 + proc.getLockEditStep();
    if (st != lastStep) { lastStep = st; repaint(); }
}

juce::Rectangle<float> StepGrid::laneArea (int lane) const
{
    float y = 0.0f;
    for (int i = 0; i < lane; ++i) y += laneH[i] + kGap;
    return { kLabelW, y, (float) getWidth() - kLabelW, laneH[lane] };
}

juce::Rectangle<float> StepGrid::cell (int lane, int step) const
{
    auto a = laneArea (lane);
    const float w = a.getWidth() / (float) HeisenBoxProcessor::kSteps;
    const float groupGap = (step % 4 == 0 && step > 0) ? 4.0f : 1.5f;
    return { a.getX() + w * (float) step + groupGap, a.getY(), w - groupGap - 1.5f, a.getHeight() };
}

void StepGrid::paint (juce::Graphics& g)
{
    const int numSteps = 4 * (1 + (int) proc.apvts.getRawParameterValue (pid::seqSteps)->load());
    const bool on = proc.apvts.getRawParameterValue (pid::seqOn)->load() > 0.5f;
    const int current = proc.getCurrentStep();

    for (int lane = 0; lane < 4; ++lane)
    {
        auto la = laneArea (lane);
        g.setColour (col::label);
        drawSpaced (g, laneNames[lane], { 0.0f, la.getY(), kLabelW - 8.0f, la.getHeight() }, juce::Justification::centredLeft,
                    captionFont());

        for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st)
        {
            auto c = cell (lane, st);
            const float alpha = st < numSteps ? 1.0f : 0.3f;
            const int v = proc.getStep (st, lane);
            const bool isCurrent = on && st == current;

            g.setColour ((isCurrent ? col::segSel : ((st / 4) % 2 == 0 ? col::well : col::wellAlt)).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (c, 5.0f);
            g.setColour (col::pillBorder.withMultipliedAlpha (alpha * 0.7f));
            g.drawRoundedRectangle (c.reduced (0.5f), 5.0f, 1.0f);

            switch (lane)
            {
                case HeisenBoxProcessor::Trig:
                case HeisenBoxProcessor::Rev:
                    if (v != 0)
                    {
                        g.setColour (col::accent.withMultipliedAlpha (alpha * (lane == 0 ? 1.0f : 0.8f)));
                        if (lane == 0) g.fillRoundedRectangle (c.reduced (3.0f), 4.0f);
                        else
                        {
                            juce::Path tri;
                            const auto m = c.getCentre();
                            tri.addTriangle (m.x - 6.0f, m.y, m.x + 5.0f, m.y - 6.0f, m.x + 5.0f, m.y + 6.0f);
                            g.fillPath (tri);
                        }
                    }
                    break;
                case HeisenBoxProcessor::Reps:
                {
                    if (v > 0)
                    {
                        auto bar = c.reduced (3.0f);
                        bar = bar.withTop (bar.getBottom() - bar.getHeight() * (float) v / 8.0f);
                        g.setColour (col::accent.withMultipliedAlpha (alpha * 0.85f));
                        g.fillRoundedRectangle (bar, 3.0f);
                    }
                    g.setColour ((v > 0 ? col::text : col::dim).withMultipliedAlpha (alpha));
                    drawSpaced (g, v > 0 ? juce::String (v) : juce::String::fromUTF8 ("\xe2\x80\x93"), c, juce::Justification::centred,
                                font (Weight::Bold, 12.0f));
                    break;
                }
                case HeisenBoxProcessor::Pitch:
                {
                    const float mid = c.getCentreY();
                    if (v != 0)
                    {
                        const float hgt = (c.getHeight() * 0.5f - 3.0f) * (float) std::abs (v) / 12.0f;
                        auto bar = juce::Rectangle<float> (c.getX() + 3.0f, v > 0 ? mid - hgt : mid, c.getWidth() - 6.0f, hgt);
                        g.setColour (col::accent.withMultipliedAlpha (alpha * 0.85f));
                        g.fillRoundedRectangle (bar, 2.0f);
                    }
                    g.setColour (col::track.withMultipliedAlpha (alpha));
                    g.drawHorizontalLine ((int) mid, c.getX() + 3.0f, c.getRight() - 3.0f);
                    if (v != 0)
                    {
                        g.setColour (col::text.withMultipliedAlpha (alpha));
                        drawSpaced (g, (v > 0 ? "+" : "") + juce::String (v), c, juce::Justification::centred, font (Weight::Bold, 11.0f));
                    }
                    break;
                }
                default: break;
            }

            if (lane == 0 && proc.stepHasLocks (st))
            {
                g.setColour (juce::Colours::white.withMultipliedAlpha (alpha));
                g.fillEllipse (c.getRight() - 9.0f, c.getY() + 4.0f, 5.0f, 5.0f);
            }
            if (lane == 0 && st == proc.getLockEditStep())
            {
                auto col_ = cell (0, st).getUnion (cell (3, st)).expanded (2.0f, 3.0f);
                g.setColour (col::accent);
                g.drawRoundedRectangle (col_, 6.0f, 2.0f);
            }

            if (isCurrent && lane == 0)
            {
                g.setColour (col::text);
                g.fillRoundedRectangle (c.getX() + 4.0f, c.getY() - 5.0f, c.getWidth() - 8.0f, 2.5f, 1.0f);
            }
        }
    }
}

void StepGrid::edit (juce::Point<float> p, bool isDown)
{
    int lane = -1;
    for (int l = 0; l < 4; ++l)
        if (laneArea (l).expanded (0.0f, kGap * 0.5f).contains (p.withX (kLabelW + 1.0f))) lane = l;
    if (isDown) dragLane = lane;
    lane = dragLane;
    if (lane < 0 || p.x < kLabelW) return;

    auto la = laneArea (lane);
    const int st = juce::jlimit (0, HeisenBoxProcessor::kSteps - 1,
                                 (int) ((p.x - la.getX()) / (la.getWidth() / (float) HeisenBoxProcessor::kSteps)));
    const float yRel = juce::jlimit (0.0f, 1.0f, (p.y - la.getY()) / la.getHeight());

    int value = 0;
    switch (lane)
    {
        case HeisenBoxProcessor::Trig:
        case HeisenBoxProcessor::Rev:
            if (isDown) paintValue = proc.getStep (st, lane) != 0 ? 0 : 1;
            value = paintValue;
            break;
        case HeisenBoxProcessor::Reps:  value = juce::roundToInt ((1.0f - yRel) * 8.0f); break;
        case HeisenBoxProcessor::Pitch: value = juce::jlimit (-12, 12, juce::roundToInt ((0.5f - yRel) * 26.0f)); break;
        default: break;
    }
    if (proc.getStep (st, lane) != value)
    {
        proc.setStep (st, lane, value);
        if (lane == HeisenBoxProcessor::Trig && value == 0 && proc.getLockEditStep() == st)
            proc.setLockEditStep (-1);                                    // no locks on steps without TRIG
        repaint();
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    auto trigLane = laneArea (0);
    const int st = juce::jlimit (0, HeisenBoxProcessor::kSteps - 1,
                                 (int) ((e.position.x - trigLane.getX()) / (trigLane.getWidth() / (float) HeisenBoxProcessor::kSteps)));
    const bool onTrig = e.position.x >= kLabelW && trigLane.expanded (0.0f, kGap * 0.5f).contains (e.position.withX (kLabelW + 1.0f));

    if (e.mods.isPopupMenu() && onTrig)
    {
        juce::PopupMenu m;
        m.addItem (1, "Clear P-locks on step " + juce::String (st + 1), proc.stepHasLocks (st));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, st] (int r)
        {
            if (r == 1) { proc.clearStepLocks (st); repaint(); }
        });
        return;
    }

    // P-LOCK mode: clicking a step with TRIG on selects (or deselects) it for locking
    if (onTrig && isLockMode && isLockMode())
    {
        dragLane = -1;
        if (proc.getStep (st, HeisenBoxProcessor::Trig) == 0) return;   // locks only on TRIG steps
        proc.setLockEditStep (proc.getLockEditStep() == st ? -1 : st);
        repaint();
        return;
    }
    edit (e.position, true);
}
void StepGrid::mouseDrag (const juce::MouseEvent& e) { if (dragLane >= 0) edit (e.position, false); }

//==============================================================================
namespace
{
    constexpr float kFxLabelW = 96.0f, kFxRowH = 28.0f, kFxGap = 6.0f;
}

FxGrid::FxGrid (HeisenBoxProcessor& p) : proc (p) { startTimerHz (25); }

juce::Rectangle<float> FxGrid::cell (int f, int step) const
{
    const float w = ((float) getWidth() - kFxLabelW) / (float) HeisenBoxProcessor::kSteps;
    const float groupGap = (step % 4 == 0 && step > 0) ? 4.0f : 1.5f;
    return { kFxLabelW + w * (float) step + groupGap, (float) f * (kFxRowH + kFxGap), w - groupGap - 1.5f, kFxRowH };
}

int FxGrid::rowAt (float y) const
{
    const int r = (int) (y / (kFxRowH + kFxGap));
    return juce::isPositiveAndBelow (r, (int) hg::NumFx) ? r : -1;
}

void FxGrid::paint (juce::Graphics& g)
{
    const int numSteps = 4 * (1 + (int) proc.apvts.getRawParameterValue (pid::seqSteps)->load());
    const int current = proc.getFxCurrentStep();

    for (int f = 0; f < (int) hg::NumFx; ++f)
    {
        const float y = (float) f * (kFxRowH + kFxGap);
        const bool sel = f == selectedFx;
        auto label = juce::Rectangle<float> (0.0f, y, kFxLabelW - 10.0f, kFxRowH);
        if (sel)
        {
            g.setColour (col::segSel);
            g.fillRoundedRectangle (label, kFxRowH * 0.5f);
        }
        g.setColour (sel ? col::accent : col::label.brighter (0.3f));
        drawSpaced (g, fx::names[f].toUpperCase(), label.reduced (12.0f, 0.0f), juce::Justification::centredLeft,
                    font (sel ? Weight::Bold : Weight::SemiBold, 11.0f, 0.12f));

        // activity meter next to the name
        const float amt = juce::jlimit (0.0f, 1.0f, proc.getFxAmount (f));
        if (amt > 0.01f)
        {
            g.setColour (col::accent.withAlpha (0.25f + 0.75f * amt));
            g.fillEllipse (label.getRight() - 14.0f, label.getCentreY() - 3.0f, 6.0f, 6.0f);
        }

        for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st)
        {
            auto c = cell (f, st);
            const float alpha = st < numSteps ? 1.0f : 0.3f;
            const bool isCurrent = st == current;
            g.setColour ((isCurrent ? col::segSel : ((st / 4) % 2 == 0 ? col::well : col::wellAlt)).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (c, 5.0f);
            g.setColour (col::pillBorder.withMultipliedAlpha (alpha * 0.7f));
            g.drawRoundedRectangle (c.reduced (0.5f), 5.0f, 1.0f);
            const int v = proc.getFx (f, st);
            if (v > 0)
            {
                auto inner = c.reduced (3.0f);
                if (v == 1) inner = inner.withTop (inner.getCentreY());           // half
                g.setColour (col::accent.withMultipliedAlpha (alpha * (sel ? 1.0f : 0.8f)));
                g.fillRoundedRectangle (inner, 3.0f);
            }
            if (isCurrent)
            {
                g.setColour (col::text.withAlpha (0.55f));
                g.drawRoundedRectangle (c.reduced (0.5f), 5.0f, 1.0f);
            }
        }
    }
}

void FxGrid::mouseDown (const juce::MouseEvent& e)
{
    const int r = rowAt (e.position.y);
    dragRow = -1;
    if (r < 0) return;
    if (e.position.x < kFxLabelW)
    {
        selectedFx = r;
        if (onSelectFx) onSelectFx (r);
        repaint();
        return;
    }
    const float w = ((float) getWidth() - kFxLabelW) / (float) HeisenBoxProcessor::kSteps;
    const int st = juce::jlimit (0, HeisenBoxProcessor::kSteps - 1, (int) ((e.position.x - kFxLabelW) / w));
    paintValue = (proc.getFx (r, st) + 1) % 3;                            // off -> half -> full -> off
    dragRow = r;
    proc.setFx (r, st, paintValue);
    if (selectedFx != r) { selectedFx = r; if (onSelectFx) onSelectFx (r); }
    repaint();
}

void FxGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragRow < 0 || e.position.x < kFxLabelW) return;
    const float w = ((float) getWidth() - kFxLabelW) / (float) HeisenBoxProcessor::kSteps;
    const int st = juce::jlimit (0, HeisenBoxProcessor::kSteps - 1, (int) ((e.position.x - kFxLabelW) / w));
    if (proc.getFx (dragRow, st) != paintValue) { proc.setFx (dragRow, st, paintValue); repaint(); }
}

//==============================================================================
HoldPad::HoldPad (HeisenBoxProcessor& p, int f) : proc (p), fx (f)
{
    setTooltip ("Hold: " + fx::names[f] + " at full strength while pressed");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    startTimerHz (25);
}

void HoldPad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool held = proc.isFxHeld (fx);
    g.setColour (held ? col::accent : (isMouseOver() ? col::segBg.brighter (0.06f) : col::segBg));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (held ? col::accent : col::pillBorder);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    g.setColour (held ? juce::Colour (0xff0a0a0a) : col::label);
    drawSpaced (g, "HOLD", r, juce::Justification::centred, font (Weight::Bold, 10.5f, 0.14f));
}

void HoldPad::mouseDown (const juce::MouseEvent&) { proc.setFxHold (fx, true); repaint(); }
void HoldPad::mouseUp (const juce::MouseEvent&)   { proc.setFxHold (fx, false); repaint(); }

//==============================================================================
CreditsOverlay::CreditsOverlay (juce::Image img) : logo (std::move (img))
{
    for (auto* l : { &website, &github })
    {
        l->setFont (font (Weight::SemiBold, 15.0f, 0.04f), false, juce::Justification::centred);
        l->setColour (juce::HyperlinkButton::textColourId, col::accent);
        addAndMakeVisible (l);
    }
    setWantsKeyboardFocus (true);
}

juce::Rectangle<int> CreditsOverlay::card() const { return getLocalBounds().withSizeKeepingCentre (640, 530); }

void CreditsOverlay::resized()
{
    auto c = card();
    website.setBounds (c.getX(), c.getY() + 284, c.getWidth(), 24);
    github.setBounds  (c.getX(), c.getY() + 400, c.getWidth(), 22);
}

void CreditsOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto c = card().toFloat();
    g.setColour (juce::Colour (0xff0d0d0d));
    g.fillRoundedRectangle (c, 16.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (c.reduced (0.5f), 16.0f, 1.0f);

    // close cross
    auto x = juce::Rectangle<float> (c.getRight() - 40.0f, c.getY() + 18.0f, 18.0f, 18.0f);
    g.setColour (col::label);
    g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.5f);
    g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.5f);

    const float cx = c.getX(), cw = c.getWidth();
    float y = c.getY() + 46.0f;
    if (logo.isValid())
        g.drawImage (logo, juce::Rectangle<float> (cx + 110.0f, y, cw - 220.0f, 84.0f), juce::RectanglePlacement::centred);
    y += 118.0f;

    auto line = [&] (const juce::String& t, const juce::Font& f, juce::Colour colour, float h)
    {
        g.setFont (f);
        g.setColour (colour);
        g.drawText (t, juce::Rectangle<float> (cx, y, cw, h), juce::Justification::centred, false);
        y += h;
    };
    drawProductName (g, { cx, y, cw, 34.0f }, 26.0f, juce::Justification::centred, false);
    y += 40.0f;
    line ("A homage to the original Heizenbox plugin (SXP, 2005)", font (Weight::SemiBold, 13.0f, 0.04f), col::label, 22.0f);
    y += 8.0f;
    line ("IDEA, GUI AND CONCEPT BY", font (Weight::Bold, 13.0f, 0.10f), col::text, 22.0f);
    line ("FRANK \"XENOX\" NEUMANN / PARTICULAR-SOUND", font (Weight::Bold, 13.0f, 0.10f), col::text, 26.0f);
    y += 2.0f;   // website link (y = 284)
    y += 30.0f;
    line ("built with Claude", font (Weight::SemiBold, 13.0f, 0.04f), col::text, 22.0f);
    y += 12.0f;

    g.setColour (col::border);
    g.drawHorizontalLine ((int) y, c.getX() + 60.0f, c.getRight() - 60.0f);
    y += 14.0f;

    const auto small = font (Weight::Medium, 11.5f, 0.02f);
    line ("OPEN SOURCE", captionFont(), col::label, 20.0f);
    line ("heisenBOX is free software under the GNU AGPL-3.0", small, col::label, 18.0f);
    y += 22.0f;  // github link (y = 400)
    y += 10.0f;
    line ("POWERED BY", captionFont(), col::label, 20.0f);
    line (juce::String::fromUTF8 ("JUCE 8 \xe2\x80\x93 Raw Material Software (AGPLv3)  \xc2\xb7  clap-juce-extensions (MIT)"), small, col::label, 18.0f);
    line (juce::String::fromUTF8 ("Barlow \xe2\x80\x93 Jeremy Tribby (SIL OFL 1.1)"), small, col::label, 18.0f);
    line (juce::String::fromUTF8 ("VST is a trademark of Steinberg Media Technologies GmbH  \xc2\xb7  v") + JucePlugin_VersionString,
          small, col::dim.brighter (0.2f), 18.0f);
}

void CreditsOverlay::mouseUp (const juce::MouseEvent& e)
{
    const auto c = card();
    const auto cross = juce::Rectangle<int> (c.getRight() - 48, c.getY() + 10, 34, 34);
    if ((! c.contains (e.getPosition()) || cross.contains (e.getPosition())) && onClose) onClose();
}

bool CreditsOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    return false;
}

//==============================================================================
SavePresetOverlay::SavePresetOverlay()
    : categorySel (PresetManager::categories(), [this] (int i) { category = i; nameEditor.grabKeyboardFocus(); })
{
    setWantsKeyboardFocus (true);
    nameEditor.setFont (font (Weight::SemiBold, 15.0f, 0.03f));
    nameEditor.setJustification (juce::Justification::centredLeft);
    nameEditor.setIndents (14, 0);
    nameEditor.setColour (juce::TextEditor::backgroundColourId, col::segBg);
    nameEditor.setColour (juce::TextEditor::outlineColourId, col::pillBorder);
    nameEditor.setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
    nameEditor.setColour (juce::TextEditor::textColourId, col::text);
    nameEditor.setColour (juce::CaretComponent::caretColourId, col::accent);
    nameEditor.setTextToShowWhenEmpty ("Preset name", col::dim);
    nameEditor.setInputRestrictions (48);
    nameEditor.onTextChange = [this] { updateHint(); };
    nameEditor.onReturnKey  = [this] { commit(); };
    nameEditor.onEscapeKey  = [this] { close(); };
    addAndMakeVisible (nameEditor);
    addAndMakeVisible (categorySel);

    saveButton.setToggleState (true, juce::dontSendNotification);   // highlighted pill
    saveButton.onClick   = [this] { commit(); };
    cancelButton.onClick = [this] { close(); };
    folderButton.onClick = [] { auto f = PresetManager::userPresetFolder(); f.createDirectory(); f.startAsProcess(); };
    for (auto* b : { &saveButton, &cancelButton, &folderButton }) addAndMakeVisible (b);
}

juce::Rectangle<int> SavePresetOverlay::card() const { return getLocalBounds().withSizeKeepingCentre (580, 316); }

void SavePresetOverlay::open (const juce::String& suggestedName, const juce::String& suggestedCategory)
{
    const auto cats = PresetManager::categories();
    category = juce::jmax (0, cats.indexOf (suggestedCategory));
    categorySel.setSelected (category);
    nameEditor.setText (suggestedName, false);
    nameEditor.selectAll();
    updateHint();
    setVisible (true);
    toFront (true);
    nameEditor.grabKeyboardFocus();
}

void SavePresetOverlay::close() { setVisible (false); }

void SavePresetOverlay::updateHint()
{
    const auto name = nameEditor.getText().trim();
    hintIsWarning = name.isNotEmpty() && nameExists && nameExists (name);
    hint = hintIsWarning ? "A preset with this name exists and will be replaced" : "Saved to your user presets";
    saveButton.setButtonText (hintIsWarning ? "Replace" : "Save");
    saveButton.setEnabled (name.isNotEmpty());
    repaint();
}

void SavePresetOverlay::commit()
{
    const auto name = nameEditor.getText().trim();
    if (name.isEmpty() || ! save) return;
    if (save (name, PresetManager::categories()[category]))
        close();
    else
    {
        hint = "Could not save the preset";
        hintIsWarning = true;
        repaint();
    }
}

void SavePresetOverlay::resized()
{
    auto c = card();
    nameEditor.setBounds (c.getX() + 30, c.getY() + 70, c.getWidth() - 60, 40);
    categorySel.setBounds (c.getX() + 30, c.getY() + 178, c.getWidth() - 60, 34);
    const int by = c.getBottom() - 56;
    saveButton.setBounds (c.getRight() - 30 - 110, by, 110, 34);
    cancelButton.setBounds (c.getRight() - 30 - 110 - 10 - 110, by, 110, 34);
    folderButton.setBounds (c.getX() + 30, by, 130, 34);
}

void SavePresetOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto c = card().toFloat();
    g.setColour (juce::Colour (0xff0d0d0d));
    g.fillRoundedRectangle (c, 16.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (c.reduced (0.5f), 16.0f, 1.0f);

    g.setColour (col::text);
    drawSpaced (g, "SAVE PRESET", { c.getX() + 30.0f, c.getY() + 24.0f, 300.0f, 30.0f }, juce::Justification::centredLeft,
                font (Weight::Bold, 14.0f, 0.16f));
    g.setColour (hintIsWarning ? col::accent : col::label);
    g.setFont (font (Weight::Medium, 11.5f, 0.03f));
    g.drawText (hint, juce::Rectangle<float> (c.getX() + 32.0f, c.getY() + 116.0f, c.getWidth() - 64.0f, 22.0f),
                juce::Justification::centredLeft, false);
    g.setColour (col::label);
    drawSpaced (g, "CATEGORY", { c.getX() + 32.0f, c.getY() + 152.0f, 200.0f, 18.0f }, juce::Justification::centredLeft, captionFont());
}

void SavePresetOverlay::mouseUp (const juce::MouseEvent& e)
{
    if (! card().contains (e.getPosition()) && e.mouseWasClicked()) close();
}

bool SavePresetOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    if (k == juce::KeyPress::returnKey) { commit(); return true; }
    return false;
}

//==============================================================================
void LogoButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colours::black);          // the logo picture has a black background
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (isMouseOver() ? col::accent.withAlpha (0.6f) : col::pillBorder);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);
    if (logo.isValid())
    {
        juce::Graphics::ScopedSaveState s (g);
        g.setOpacity (isMouseOver() ? 1.0f : 0.92f);
        g.drawImage (logo, r.reduced (14.0f, 6.0f), juce::RectanglePlacement::centred);
    }
    drawScrew (g, { r.getX() + 6.5f, r.getCentreY() }, 2.6f, 0.5f);
    drawScrew (g, { r.getRight() - 6.5f, r.getCentreY() }, 2.6f, 1.2f);
}

//==============================================================================
Scope::Scope (std::function<int (float*, int)> readLatest) : read (std::move (readLatest))
{
    setInterceptsMouseClicks (false, false);
    buf.resize (2048);
    shown.resize (160, 0.0f);
    startTimerHz (30);
}

void Scope::timerCallback()
{
    if (! read || ! isShowing()) return;
    const int n = read (buf.data(), (int) buf.size());
    if (n < 1024) return;
    int start = 0;                                   // trigger on a rising zero crossing
    for (int i = 1; i < n - 640; ++i)
        if (buf[(size_t) i - 1] < 0.0f && buf[(size_t) i] >= 0.0f) { start = i; break; }
    float peak = 0.0f;
    for (int i = 0; i < 640; ++i) peak = juce::jmax (peak, std::abs (buf[(size_t) (start + i)]));
    const float target = 0.85f / juce::jmax (0.04f, peak);
    gain += (target - gain) * 0.2f;                  // smooth auto gain
    for (size_t k = 0; k < shown.size(); ++k)
        shown[k] = buf[(size_t) start + k * 4];
    repaint();
}

void Scope::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float corner = r.getHeight() * 0.5f;
    g.setColour (col::well);
    g.fillRoundedRectangle (r, corner);
    drawInset (g, r, corner);
    g.setColour (col::pillBorder);
    g.drawRoundedRectangle (r, corner, 1.0f);

    auto a = r.reduced (corner * 0.7f, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    juce::Path p;
    for (size_t k = 0; k < shown.size(); ++k)
    {
        const float x = a.getX() + a.getWidth() * (float) k / (float) (shown.size() - 1);
        const float y = a.getCentreY() - juce::jlimit (-1.0f, 1.0f, shown[k] * gain) * a.getHeight() * 0.5f;
        if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (col::accent.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::accent);
    g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

} // namespace hg::ui
