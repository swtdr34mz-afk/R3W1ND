#include "Look.h"

#include "BinaryData.h"

#include <cmath>
#include <vector>

namespace swtd::r3w1nd
{
    const Fonts& Fonts::get()
    {
        static const Fonts f = []
        {
            Fonts x;
            x.mono = juce::Typeface::createSystemTypefaceFor (BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
            x.sans = juce::Typeface::createSystemTypefaceFor (BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
            return x;
        }();
        return f;
    }

    juce::String upper (const juce::String& s)
    {
        juce::String out;
        for (auto p = s.getCharPointer(); ! p.isEmpty(); ++p)
        {
            auto c = *p;
            if (c >= 0x430 && c <= 0x44F) c -= 0x20;
            else if (c >= 0x450 && c <= 0x45F) c -= 0x50;
            else c = juce::CharacterFunctions::toUpperCase (c);
            out += juce::String::charToString (c);
        }
        return out;
    }

    float jit (int i)
    {
        auto h = (juce::uint32) i * 2654435761u;
        h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        return (float) ((h ^ (h >> 16)) & 0xffff) / 65535.0f - 0.5f;
    }

    // ---------------------------------------------------------------------------------------
    // Surfaces

    namespace
    {
        // Dust: tiny light specks and a few fibres. Kept faint: dust lies on the surface, it does not glow.
        void dust (juce::Graphics& g, float w, float h, juce::Random& rnd, int count, juce::Colour light, float alpha)
        {
            for (int i = 0; i < count; ++i)
            {
                const float x = rnd.nextFloat() * w, y = rnd.nextFloat() * h;
                g.setColour (light.withAlpha (alpha * (0.3f + 0.7f * rnd.nextFloat())));
                if (rnd.nextFloat() < 0.06f)
                {
                    juce::Path p;
                    p.startNewSubPath (x, y);
                    const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, len = 3.0f + rnd.nextFloat() * 9.0f;
                    p.quadraticTo (x + std::cos (a) * len * 0.5f + rnd.nextFloat() * 2.0f, y + std::sin (a) * len * 0.5f,
                                   x + std::cos (a) * len, y + std::sin (a) * len);
                    g.strokePath (p, juce::PathStrokeType (0.45f));
                }
                else
                {
                    const float r = 0.35f + rnd.nextFloat() * (rnd.nextFloat() < 0.1f ? 1.1f : 0.5f);
                    g.fillEllipse (x - r, y - r, r * 2, r * 2);
                }
            }
        }

        // The lamp over the desk: its sheen shows only in a few soft patches, never as an even wash.
        void lampSheen (juce::Graphics& g, float w, float h, juce::Random& rnd, float strength)
        {
            for (int i = 0; i < 3; ++i)
            {
                const float x = w * (0.15f + 0.7f * rnd.nextFloat()), y = h * (0.1f + 0.5f * rnd.nextFloat());
                const float r = juce::jmin (w, h) * (0.25f + 0.35f * rnd.nextFloat());
                juce::ColourGradient cg (juce::Colours::white.withAlpha (strength * (0.4f + 0.6f * rnd.nextFloat())), x, y,
                                         juce::Colours::transparentWhite, x + r, y, true);
                g.setGradientFill (cg);
                g.fillEllipse (x - r, y - r * 0.55f, r * 2, r * 1.1f);
            }
        }
    }

    juce::Image makeDeck (int w, int h, float scale, juce::uint32 seed)
    {
        const int pw = juce::jmax (1, juce::roundToInt (w * scale)), ph = juce::jmax (1, juce::roundToInt (h * scale));
        juce::Image img (juce::Image::RGB, pw, ph, true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (scale));
        juce::Random rnd ((juce::int64) seed);
        const float fw = (float) w, fh = (float) h;

        g.setGradientFill (juce::ColourGradient (col::deckHi, 0, 0, col::deck, 0, fh, false));
        g.fillAll();

        // Anodised grain: very fine noise in the pixels.
        {
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
            for (int y = 0; y < ph; ++y)
                for (int x = 0; x < pw; ++x)
                {
                    auto c = bd.getPixelColour (x, y);
                    const float n = (rnd.nextFloat() - 0.5f) * 0.035f;
                    bd.setPixelColour (x, y, c.withBrightness (juce::jlimit (0.0f, 1.0f, c.getBrightness() + n)));
                }
        }

        lampSheen (g, fw, fh, rnd, 0.045f);
        // A worn patch where hands rest, a faint ring from a cup that once stood on the deck.
        {
            const float x = fw * (0.35f + 0.3f * rnd.nextFloat()), y = fh * 0.8f;
            juce::ColourGradient cg (juce::Colour (0x10ffffff), x, y, juce::Colours::transparentWhite, x + fw * 0.12f, y, true);
            g.setGradientFill (cg);
            g.fillEllipse (x - fw * 0.12f, y - fh * 0.2f, fw * 0.24f, fh * 0.4f);
            const float cx = fw * (0.55f + 0.2f * rnd.nextFloat()), cy = fh * (0.25f + 0.4f * rnd.nextFloat()), cr = 26.0f;
            g.setColour (juce::Colour (0x0cffffff));
            g.drawEllipse (cx - cr, cy - cr, cr * 2, cr * 2, 2.2f);
            g.setColour (juce::Colour (0x07ffffff));
            g.drawEllipse (cx - cr + 1.5f, cy - cr + 0.5f, cr * 2 - 2, cr * 2 - 1, 1.0f);
        }
        dust (g, fw, fh, rnd, (int) (fw * fh / 700.0f), juce::Colour (0xffd8d2c8), 0.16f);
        return img;
    }

    juce::Image makeBrushed (int w, int h, float scale, juce::uint32 seed)
    {
        const int pw = juce::jmax (1, juce::roundToInt (w * scale)), ph = juce::jmax (1, juce::roundToInt (h * scale));
        juce::Image img (juce::Image::RGB, pw, ph, true);
        juce::Random rnd ((juce::int64) seed);

        // Brushing: every row has its own brightness, and along the row it drifts slowly.
        {
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            std::vector<float> row ((size_t) ph);
            float v = 0.0f;
            for (int y = 0; y < ph; ++y) { v = v * 0.55f + (rnd.nextFloat() - 0.5f) * 0.09f; row[(size_t) y] = v; }
            const auto top = col::alu.brighter (0.06f), bottom = col::aluDark;
            for (int y = 0; y < ph; ++y)
            {
                const auto base = top.interpolatedWith (bottom, (float) y / (float) ph);
                float drift = 0.0f;
                for (int x = 0; x < pw; ++x)
                {
                    if ((x & 7) == 0) drift = drift * 0.8f + (rnd.nextFloat() - 0.5f) * 0.03f;
                    const float n = row[(size_t) y] + drift + (rnd.nextFloat() - 0.5f) * 0.025f;
                    bd.setPixelColour (x, y, base.withBrightness (juce::jlimit (0.0f, 1.0f, base.getBrightness() + n)));
                }
            }
        }

        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (scale));
        const float fw = (float) w, fh = (float) h;
        lampSheen (g, fw, fh, rnd, 0.10f);
        // Edges a little darker, like a plate that has been handled for years.
        juce::ColourGradient vg (juce::Colours::transparentBlack, fw * 0.5f, fh * 0.45f, juce::Colour (0x30000000), 0, 0, true);
        g.setGradientFill (vg);
        g.fillAll();
        // Fine scratches across the brushing.
        for (int i = 0; i < 14; ++i)
        {
            const float x = rnd.nextFloat() * fw, y = rnd.nextFloat() * fh, len = 8.0f + rnd.nextFloat() * 40.0f;
            const float a = (rnd.nextFloat() - 0.5f) * 1.2f;
            g.setColour (juce::Colours::white.withAlpha (0.08f + 0.08f * rnd.nextFloat()));
            g.drawLine (x, y, x + std::cos (a) * len, y + std::sin (a) * len, 0.5f);
        }
        dust (g, fw, fh, rnd, (int) (fw * fh / 900.0f), juce::Colour (0xff3a3530), 0.12f);
        return img;
    }

    juce::Image makeTape (int w, int h, float scale, juce::uint32 seed)
    {
        const int pw = juce::jmax (1, juce::roundToInt (w * scale)), ph = juce::jmax (1, juce::roundToInt (h * scale));
        juce::Image img (juce::Image::RGB, pw, ph, true);
        juce::Random rnd ((juce::int64) seed);
        {
            // Oxide: long fine streaks along the tape, the coating never quite even.
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            std::vector<float> row ((size_t) ph);
            float v = 0.0f;
            for (int y = 0; y < ph; ++y) { v = v * 0.7f + (rnd.nextFloat() - 0.5f) * 0.05f; row[(size_t) y] = v; }
            for (int y = 0; y < ph; ++y)
            {
                const float t = (float) y / (float) ph;
                // Satin sheen: the tape is lit from above, brightest a third of the way down.
                const float sheen = 0.07f * std::exp (-std::pow ((t - 0.3f) / 0.22f, 2.0f));
                const auto base = col::oxide.interpolatedWith (col::oxideDark, t * 0.6f);
                float drift = 0.0f;
                for (int x = 0; x < pw; ++x)
                {
                    if ((x % 23) == 0) drift = drift * 0.9f + (rnd.nextFloat() - 0.5f) * 0.012f;
                    const float n = row[(size_t) y] + drift + sheen + (rnd.nextFloat() - 0.5f) * 0.02f;
                    bd.setPixelColour (x, y, base.withBrightness (juce::jlimit (0.0f, 1.0f, base.getBrightness() + n)));
                }
            }
        }
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (scale));
        // The edges of the tape: a thin lighter backing showing at top and bottom.
        g.setColour (juce::Colour (0x40d8b48a));
        g.fillRect (0.0f, 0.0f, (float) w, 1.0f);
        g.fillRect (0.0f, (float) h - 1.0f, (float) w, 1.0f);
        dust (g, (float) w, (float) h, rnd, (int) ((float) w * (float) h / 1400.0f), juce::Colour (0xffe9dcc6), 0.12f);
        return img;
    }

    // ---------------------------------------------------------------------------------------
    // Parts

    void drawReel (juce::Graphics& g, juce::Point<float> c, float R, float angle, float pack, int seed)
    {
        const float hubR = R * 0.24f;
        // Shadow on the deck.
        g.setColour (juce::Colour (0x70000000));
        g.fillEllipse (c.x - R + 4, c.y - R + 6, R * 2, R * 2);

        // Tape pack (behind the flange windows): brown, with the wound edge rings.
        const float packR = hubR + (R * 0.93f - hubR) * juce::jlimit (0.0f, 1.0f, pack);
        juce::ColourGradient pk (col::oxide.brighter (0.35f), c.x - packR * 0.4f, c.y - packR * 0.5f, col::oxideDark, c.x + packR, c.y + packR, true);
        g.setGradientFill (pk);
        g.fillEllipse (c.x - packR, c.y - packR, packR * 2, packR * 2);
        for (float r = hubR + 3; r < packR; r += 2.3f)
        {
            g.setColour (col::oxideDark.withAlpha (0.35f + 0.25f * (jit ((int) (r * 7) + seed) + 0.5f)));
            g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 0.6f);
        }

        // Flange: aluminium disc with three windows (drawn as a path with holes).
        juce::Path flange;
        flange.addEllipse (c.x - R, c.y - R, R * 2, R * 2);
        juce::Path windows;
        for (int i = 0; i < 3; ++i)
        {
            const float a0 = angle + (float) i * juce::MathConstants<float>::twoPi / 3.0f;
            juce::Path w;
            w.addCentredArc (c.x, c.y, R * 0.86f, R * 0.86f, 0.0f, a0 + 0.22f, a0 + 1.88f, true);
            w.addCentredArc (c.x, c.y, R * 0.36f, R * 0.36f, 0.0f, a0 + 1.6f, a0 + 0.5f, false);
            w.closeSubPath();
            windows.addPath (w);
        }
        flange.setUsingNonZeroWinding (false);
        flange.addPath (windows);

        juce::ColourGradient metal (juce::Colour (0xffd6d3cc), c.x - R, c.y - R, juce::Colour (0xff7c7974), c.x + R, c.y + R, false);
        metal.addColour (0.45, juce::Colour (0xffb3b0a9));
        metal.addColour (0.55, juce::Colour (0xffe2dfd8));   // the lamp catches one band
        g.setGradientFill (metal);
        g.fillPath (flange);

        // Turned rings in the metal, the edge, the window edges.
        for (float r = R * 0.9f; r > R * 0.3f; r -= 3.1f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.035f + 0.02f * (jit ((int) r + seed) + 0.5f)));
            g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 0.5f);
        }
        g.setColour (juce::Colour (0x90000000));
        g.strokePath (windows, juce::PathStrokeType (1.2f));
        g.setColour (juce::Colour (0x40ffffff));
        g.strokePath (windows, juce::PathStrokeType (0.5f), juce::AffineTransform::translation (0.6f, 0.8f));
        g.setColour (juce::Colour (0xff4a4844));
        g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 1.4f);
        g.setColour (juce::Colour (0x50ffffff));
        g.drawEllipse (c.x - R + 1.5f, c.y - R + 1.5f, R * 2 - 3, R * 2 - 3, 0.6f);

        // Hub with three dogs and the spindle.
        g.setColour (juce::Colour (0xff2c2b29));
        g.fillEllipse (c.x - hubR, c.y - hubR, hubR * 2, hubR * 2);
        g.setColour (juce::Colour (0xff8f8c86));
        g.drawEllipse (c.x - hubR, c.y - hubR, hubR * 2, hubR * 2, 1.0f);
        for (int i = 0; i < 3; ++i)
        {
            const float a = angle + 0.9f + (float) i * juce::MathConstants<float>::twoPi / 3.0f;
            const auto p = c + juce::Point<float> (std::cos (a), std::sin (a)) * hubR * 0.62f;
            g.setColour (juce::Colour (0xffbdbab3));
            g.fillEllipse (p.x - 2.4f, p.y - 2.4f, 4.8f, 4.8f);
        }
        juce::ColourGradient sp (juce::Colour (0xffeeeae2), c.x - 4, c.y - 4, juce::Colour (0xff6d6a65), c.x + 4, c.y + 4, false);
        g.setGradientFill (sp);
        g.fillEllipse (c.x - hubR * 0.34f, c.y - hubR * 0.34f, hubR * 0.68f, hubR * 0.68f);

        // A small label sticker on the flange (turns with the reel).
        const float la = angle + 2.6f;
        const auto lp = c + juce::Point<float> (std::cos (la), std::sin (la)) * R * 0.6f;
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::rotation (la + juce::MathConstants<float>::halfPi, lp.x, lp.y));
        g.setColour (col::masking.withAlpha (0.9f));
        g.fillRect (lp.x - 13.0f, lp.y - 4.5f, 26.0f, 9.0f);
        g.setColour (col::ink.withAlpha (0.8f));
        g.setFont (Fonts::get().m (7.0f));
        g.drawText (seed % 2 == 0 ? "R3W1ND" : "SWTD", juce::Rectangle<float> (lp.x - 13.0f, lp.y - 4.5f, 26.0f, 9.0f),
                    juce::Justification::centred);
    }

    void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, int seed)
    {
        juce::ColourGradient cg (juce::Colour (0xffe4e1da), c.x - r, c.y - r, juce::Colour (0xff6f6c66), c.x + r, c.y + r, false);
        g.setGradientFill (cg);
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (juce::Colour (0x80000000));
        g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 0.7f);
        const float a = jit (seed) * 3.0f;   // every screw ends up turned a little differently
        const auto d = juce::Point<float> (std::cos (a), std::sin (a)) * r * 0.75f;
        g.setColour (juce::Colour (0xc0302e2a));
        g.drawLine ({ c - d, c + d }, 1.2f);
    }

    void engraved (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float h,
                   juce::Justification j, bool mono)
    {
        const auto& f = Fonts::get();
        g.setFont (mono ? f.m (h) : f.s (h));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText (upper (text), r.translated (0.0f, 0.8f), j, false);
        g.setColour (col::engrave);
        g.drawText (upper (text), r, j, false);
    }

    void printed (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float h, juce::Colour c,
                  juce::Justification j, bool mono)
    {
        const auto& f = Fonts::get();
        g.setFont (mono ? f.m (h) : f.s (h));
        g.setColour (c);
        g.drawText (mono ? text : upper (text), r, j, false);
    }

    void maskingTape (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, int seed, bool faded)
    {
        juce::Graphics::ScopedSaveState s (g);
        const float angle = jit (seed) * 0.05f;
        const auto c = r.getCentre();
        g.addTransform (juce::AffineTransform::rotation (angle, c.x, c.y));
        r = r.withTrimmedRight (jit (seed + 3) * 10.0f + 5.0f).translated (jit (seed + 5) * 4.0f, 0.0f);

        // Torn ends: a few small zigzags instead of a straight cut.
        juce::Path p;
        const int teeth = 5;
        p.startNewSubPath (r.getX(), r.getY());
        p.lineTo (r.getRight(), r.getY());
        for (int i = 1; i <= teeth; ++i)
            p.lineTo (r.getRight() + ((i % 2) ? 1.8f : -0.4f) + jit (seed * 13 + i) * 1.4f, r.getY() + r.getHeight() * (float) i / teeth);
        p.lineTo (r.getX(), r.getBottom());
        for (int i = teeth - 1; i >= 1; --i)
            p.lineTo (r.getX() + ((i % 2) ? -1.6f : 0.5f) + jit (seed * 7 + i) * 1.4f, r.getY() + r.getHeight() * (float) i / teeth);
        p.closeSubPath();

        g.setColour (juce::Colour (0x50000000));
        g.fillPath (p, juce::AffineTransform::translation (0.8f, 1.4f));
        const auto base = col::masking.withMultipliedBrightness (0.94f + 0.08f * jit (seed + 9));
        g.setGradientFill (juce::ColourGradient (base.brighter (0.05f), r.getX(), r.getY(), base.darker (0.08f), r.getX(), r.getBottom(), false));
        g.fillPath (p);
        // Crepe texture: faint vertical crinkles.
        for (float x = r.getX() + 2; x < r.getRight(); x += 2.6f + 1.5f * (jit ((int) x + seed) + 0.5f))
        {
            g.setColour (juce::Colours::black.withAlpha (0.035f));
            g.drawVerticalLine ((int) x, r.getY() + 1, r.getBottom() - 1);
        }

        g.setFont (Fonts::get().s (juce::jmin (15.0f, r.getHeight() * 0.62f)).withExtraKerningFactor (0.02f));
        g.setColour (col::ink.withAlpha (faded ? 0.45f : 0.88f));
        g.drawFittedText (text, r.reduced (5.0f, 1.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

    void drawCounter (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& digits)
    {
        // Bezel.
        g.setColour (juce::Colour (0xff050505));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0x60ffffff));
        g.drawRoundedRectangle (r.translated (0, 0.8f), 3.0f, 0.7f);
        auto inner = r.reduced (4.0f, 4.0f);

        int n = 0;
        for (auto ch : digits) n += (ch == ':') ? 0 : 1;
        const float sepW = inner.getHeight() * 0.25f;
        const int seps = digits.length() - n;
        const float dw = (inner.getWidth() - sepW * (float) seps) / (float) juce::jmax (1, n);
        float x = inner.getX();
        const auto& f = Fonts::get();
        for (int i = 0; i < digits.length(); ++i)
        {
            const auto ch = digits[i];
            if (ch == ':')
            {
                g.setColour (col::cream.withAlpha (0.6f));
                const float cx = x + sepW * 0.5f;
                g.fillEllipse (cx - 1.2f, inner.getCentreY() - 5, 2.4f, 2.4f);
                g.fillEllipse (cx - 1.2f, inner.getCentreY() + 3, 2.4f, 2.4f);
                x += sepW;
                continue;
            }
            auto d = juce::Rectangle<float> (x + 1, inner.getY(), dw - 2, inner.getHeight());
            // The drum: lit in the middle, dark top and bottom.
            juce::ColourGradient drum (juce::Colour (0xff0c0c0c), 0, d.getY(), juce::Colour (0xff0c0c0c), 0, d.getBottom(), false);
            drum.addColour (0.5, juce::Colour (0xff2a2826));
            g.setGradientFill (drum);
            g.fillRect (d);
            g.setColour (col::cream.withAlpha (0.92f));
            g.setFont (f.m (d.getHeight() * 0.78f));
            g.drawText (juce::String::charToString (ch), d.translated (0.0f, jit (i * 31) * 0.8f), juce::Justification::centred);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xa0000000), 0, d.getY(), juce::Colours::transparentBlack, 0,
                                                     d.getY() + d.getHeight() * 0.35f, false));
            g.fillRect (d);
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0, d.getBottom() - d.getHeight() * 0.35f,
                                                     juce::Colour (0xa0000000), 0, d.getBottom(), false));
            g.fillRect (d);
            x += dw;
        }
        // Glass reflection: a single slanted streak.
        g.setColour (juce::Colour (0x10ffffff));
        juce::Path refl;
        refl.addQuadrilateral (r.getX() + r.getWidth() * 0.15f, r.getY(), r.getX() + r.getWidth() * 0.3f, r.getY(),
                               r.getX() + r.getWidth() * 0.2f, r.getBottom(), r.getX() + r.getWidth() * 0.05f, r.getBottom());
        g.fillPath (refl);
    }

    void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float pos, const juce::String& title,
                    const std::vector<std::pair<float, juce::String>>& marks, float redFrom, float light)
    {
        // Bezel and window.
        g.setColour (juce::Colour (0x80000000));
        g.fillRoundedRectangle (r.translated (2, 3), 4.0f);
        g.setColour (juce::Colour (0xff0b0b0b));
        g.fillRoundedRectangle (r, 4.0f);
        auto face = r.reduced (5.0f);
        // Cream face lit from behind: warm in the middle, darker at the edges.
        juce::ColourGradient fg (col::cream.interpolatedWith (col::amber, 0.25f * light), face.getCentreX(), face.getBottom() - 6,
                                 col::cream.darker (0.55f), face.getX(), face.getY(), true);
        g.setGradientFill (fg);
        g.fillRoundedRectangle (face, 2.0f);

        const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.32f);
        const float rad = face.getHeight() * 1.0f;
        const float a0 = -0.82f, a1 = 0.82f;   // radians either side of straight up
        auto at = [&] (float p, float rr)
        {
            const float a = a0 + (a1 - a0) * p;
            return pivot + juce::Point<float> (std::sin (a), -std::cos (a)) * rr;
        };
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (face.toNearestInt());
            juce::Path arc, red;
            arc.addCentredArc (pivot.x, pivot.y, rad * 0.86f, rad * 0.86f, 0.0f, a0, a0 + (a1 - a0) * redFrom, true);
            red.addCentredArc (pivot.x, pivot.y, rad * 0.86f, rad * 0.86f, 0.0f, a0 + (a1 - a0) * redFrom, a1, true);
            g.setColour (col::ink.withAlpha (0.8f));
            g.strokePath (arc, juce::PathStrokeType (1.0f));
            g.setColour (col::red);
            g.strokePath (red, juce::PathStrokeType (3.0f));
            const auto& f = Fonts::get();
            g.setFont (f.m (8.5f));
            for (auto& [p, label] : marks)
            {
                g.setColour (p >= redFrom ? col::red : col::ink.withAlpha (0.85f));
                g.drawLine ({ at (p, rad * 0.86f), at (p, rad * (label.isEmpty() ? 0.80f : 0.77f)) }, label.isEmpty() ? 0.8f : 1.2f);
                if (label.isNotEmpty())
                {
                    const auto c = at (p, rad * 0.97f);
                    g.drawText (label, juce::Rectangle<float> (c.x - 14, c.y - 6, 28, 12), juce::Justification::centred);
                }
            }
            g.setColour (col::ink.withAlpha (0.75f));
            g.setFont (f.s (11.0f));
            g.drawText (upper (title), face.withTrimmedTop (face.getHeight() * 0.52f).withTrimmedBottom (6.0f), juce::Justification::centred);

            // Needle with a soft shadow on the face.
            const auto tip = at (juce::jlimit (-0.02f, 1.03f, pos), rad * 0.9f);
            g.setColour (juce::Colour (0x30000000));
            g.drawLine ({ pivot.translated (3, 2), tip.translated (3, 2) }, 1.6f);
            g.setColour (juce::Colour (0xff141210));
            g.drawLine ({ pivot, tip }, 1.3f);
        }
        // Pivot cover and glass.
        g.setColour (juce::Colour (0xff151515));
        g.fillRect (face.withTop (face.getBottom() - 7.0f));
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        juce::Path glass;
        glass.addQuadrilateral (face.getX(), face.getY(), face.getX() + face.getWidth() * 0.55f, face.getY(),
                                face.getX() + face.getWidth() * 0.35f, face.getBottom(), face.getX(), face.getBottom());
        g.fillPath (glass);
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 0.6f);
    }

    void drawLamp (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float on)
    {
        if (on > 0.01f)
        {
            juce::ColourGradient glow (colour.withAlpha (0.45f * on), c.x, c.y, colour.withAlpha (0.0f), c.x + r * 4.0f, c.y, true);
            g.setGradientFill (glow);
            g.fillEllipse (c.x - r * 4, c.y - r * 4, r * 8, r * 8);
        }
        g.setColour (juce::Colour (0xff0d0d0d));
        g.fillEllipse (c.x - r - 1.2f, c.y - r - 1.2f, r * 2 + 2.4f, r * 2 + 2.4f);
        const auto lens = colour.darker (2.2f).interpolatedWith (colour.brighter (0.3f), on);
        juce::ColourGradient cg (lens.brighter (0.4f), c.x - r * 0.4f, c.y - r * 0.5f, lens.darker (0.4f), c.x + r, c.y + r, true);
        g.setGradientFill (cg);
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (juce::Colours::white.withAlpha (0.35f + 0.3f * on));
        g.fillEllipse (c.x - r * 0.5f, c.y - r * 0.6f, r * 0.5f, r * 0.4f);
    }

    void greaseLine (juce::Graphics& g, float x, float y1, float y2, int seed, float alpha)
    {
        juce::Path p;
        p.startNewSubPath (x + jit (seed) * 1.5f, y1);
        const int steps = juce::jmax (2, (int) ((y2 - y1) / 14.0f));
        for (int i = 1; i <= steps; ++i)
            p.lineTo (x + jit (seed + i) * 1.6f, y1 + (y2 - y1) * (float) i / (float) steps);
        g.setColour (col::grease.withAlpha (0.25f * alpha));
        g.strokePath (p, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::grease.withAlpha (0.75f * alpha));
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // ---------------------------------------------------------------------------------------

    TapeKey::TapeKey (const juce::String& text, const juce::String& subText) : juce::Button (text), main (text), sub (subText)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void TapeKey::setTexts (const juce::String& text, const juce::String& subText)
    {
        if (text == main && subText == sub) return;
        main = text;
        sub = subText;
        repaint();
    }

    void TapeKey::paintButton (juce::Graphics& g, bool over, bool down)
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        const bool on = getToggleState();
        const int seed = (int) (juce::DefaultHashFunctions::generateHash (main, 9973));

        // The slot in the front plate.
        g.setColour (juce::Colour (0xff1a1917));
        g.fillRoundedRectangle (r, 3.5f);

        // The key cap. Pressed or latched keys sit lower in the slot.
        const float depth = (down ? 2.6f : 0.0f) + (on ? 1.6f : 0.0f);
        auto cap = r.reduced (2.0f).withTrimmedBottom (3.6f - depth).withTrimmedTop (depth);
        const auto capBase = red ? juce::Colour (0xffb8302a) : juce::Colour (0xffcfccc5);
        const auto top = capBase.brighter (over ? 0.25f : 0.15f), bottom = capBase.darker (red ? 0.5f : 0.35f);
        juce::ColourGradient cg (top, 0, cap.getY(), bottom, 0, cap.getBottom(), false);
        cg.addColour (0.18, capBase.brighter (0.32f));   // chrome edge catches the lamp
        g.setGradientFill (cg);
        g.fillRoundedRectangle (cap, 2.5f);
        // The front lip of the key (the part you see below the cap).
        g.setColour (capBase.darker (0.9f));
        g.fillRoundedRectangle (cap.withY (cap.getBottom() - 1.0f).withHeight (3.6f - depth + 1.0f), 1.5f);
        g.setColour (juce::Colours::white.withAlpha (red ? 0.18f : 0.5f));
        g.drawHorizontalLine ((int) cap.getY() + 1, cap.getX() + 3, cap.getRight() - 3);
        // Finger wear: a slightly worn, duller spot on the keys that get pressed a lot.
        if (jit (seed) > -0.1f)
        {
            const auto wc = cap.getCentre().translated (jit (seed + 1) * 6.0f, 1.0f);
            juce::ColourGradient wear (juce::Colours::black.withAlpha (red ? 0.10f : 0.07f), wc.x, wc.y, juce::Colours::transparentBlack,
                                       wc.x + cap.getWidth() * 0.3f, wc.y, true);
            g.setGradientFill (wear);
            g.fillEllipse (cap.reduced (cap.getWidth() * 0.15f, cap.getHeight() * 0.15f));
        }

        // Lamp in the key when latched.
        if (on || glow > 0.0f)
            drawLamp (g, { cap.getRight() - 8.0f, cap.getY() + 8.0f }, 2.6f, red ? juce::Colour (0xffffd2b0) : lamp, juce::jmax (on ? 1.0f : 0.0f, glow));

        const auto textCol = red ? juce::Colour (0xfff6e8de) : col::engrave;
        const auto& f = Fonts::get();
        auto tr = cap.reduced (6.0f, 2.0f);
        const float mainH = juce::jmin (sub.isEmpty() ? 15.0f : 16.0f, tr.getHeight() * (sub.isEmpty() ? 0.5f : 0.42f));
        g.setFont (f.s (mainH));
        if (sub.isEmpty())
        {
            if (! red) { g.setColour (juce::Colours::white.withAlpha (0.4f)); g.drawFittedText (upper (main), tr.translated (0, 0.8f).toNearestInt(), juce::Justification::centred, 1, 0.7f); }
            g.setColour (textCol);
            g.drawFittedText (upper (main), tr.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        else
        {
            auto top2 = tr.removeFromTop (tr.getHeight() * 0.58f);
            g.setColour (textCol);
            g.drawFittedText (upper (main), top2.toNearestInt(), juce::Justification::centredBottom, 1, 0.7f);
            g.setFont (f.m (juce::jmin (11.0f, tr.getHeight() * 0.7f)));
            g.setColour (textCol.withAlpha (0.75f));
            g.drawFittedText (sub, tr.toNearestInt(), juce::Justification::centredTop, 1, 0.7f);
        }

        if (! isEnabled())
        {
            g.setColour (juce::Colour (0x701a1917));
            g.fillRoundedRectangle (r, 3.5f);
        }
    }

    // ---------------------------------------------------------------------------------------

    DialogLook::DialogLook()
    {
        const auto bg = juce::Colour (0xff1b1a18), panel = juce::Colour (0xff23211e), text = col::cream, edge = juce::Colour (0xff3b3833);
        setColourScheme ({ bg, panel, panel, edge, text.withAlpha (0.7f), col::amber, juce::Colours::black, panel, text });
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::DocumentWindow::textColourId, text);
        setColour (juce::TextButton::buttonColourId, panel);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::ComboBox::backgroundColourId, panel);
        setColour (juce::ComboBox::outlineColourId, edge);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, col::amber);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff201e1b));
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::headerTextColourId, col::amber);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::oxide);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::ListBox::backgroundColourId, panel);
        setColour (juce::ListBox::textColourId, text);
        setColour (juce::ToggleButton::textColourId, text);
        setColour (juce::ToggleButton::tickColourId, col::amber);
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff121110));
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, edge);
        setColour (juce::TextEditor::focusedOutlineColourId, col::amber);
        setColour (juce::TextEditor::highlightColourId, col::oxide.brighter (0.3f));
        setColour (juce::Label::textColourId, text);
        setColour (juce::AlertWindow::backgroundColourId, bg);
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::AlertWindow::outlineColourId, edge);
        setColour (juce::Slider::thumbColourId, col::amber);
        setColour (juce::Slider::trackColourId, edge);
        setColour (juce::TooltipWindow::backgroundColourId, panel);
        setColour (juce::TooltipWindow::textColourId, text);
    }

    juce::Font DialogLook::getPopupMenuFont() { return Fonts::get().s (15.0f).withExtraKerningFactor (0.02f); }
    juce::Font DialogLook::getComboBoxFont (juce::ComboBox&) { return Fonts::get().s (14.0f).withExtraKerningFactor (0.02f); }
    juce::Font DialogLook::getLabelFont (juce::Label&) { return Fonts::get().s (14.0f).withExtraKerningFactor (0.02f); }
    juce::Font DialogLook::getTextButtonFont (juce::TextButton&, int h) { return Fonts::get().s (juce::jmin (14.0f, (float) h * 0.5f)); }
}
