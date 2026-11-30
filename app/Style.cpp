#include "Style.h"

#include <cmath>

namespace swtd::r3w1nd
{
    // ---------------------------------------------------------------------------------------
    // Surfaces

    const juce::Image& grain()
    {
        static const juce::Image img = []
        {
            const int n = 256;
            juce::Image im (juce::Image::ARGB, n, n, true);
            juce::Random rnd (4141);
            juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    // Two octaves: fine grain plus a softer mottle, so it reads as material, not as noise.
                    const float fine = rnd.nextFloat();
                    const float soft = 0.5f + 0.5f * std::sin ((float) x * 0.11f + std::sin ((float) y * 0.07f) * 2.0f)
                                              * std::cos ((float) y * 0.09f + (float) x * 0.013f);
                    const float v = fine * 0.75f + soft * 0.25f;
                    const auto c = v > 0.5f ? juce::Colours::white : juce::Colours::black;
                    bd.setPixelColour (x, y, c.withAlpha (std::abs (v - 0.5f) * 2.0f));
                }
            return im;
        }();
        return img;
    }

    void drawGrain (juce::Graphics& g, juce::Rectangle<float> area, float alpha)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (area.toNearestInt());
        g.setTiledImageFill (grain(), 0, 0, alpha);
        g.fillRect (area);
    }

    void drawBackdrop (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (background);
        g.fillRect (r);
        // A little light falls on the desk from above the screen; it fades out well before the bottom.
        juce::ColourGradient top (juce::Colour (0x0dffd9a0), r.getCentreX(), r.getY() - r.getHeight() * 0.2f,
                                  juce::Colours::transparentBlack, r.getCentreX(), r.getY() + r.getHeight() * 0.75f, true);
        g.setGradientFill (top);
        g.fillRect (r);
        drawGrain (g, r, 0.035f);
    }

    void drawCard (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, const juce::String& hint)
    {
        // Soft shadow: three widening, fading layers.
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.16f));
            g.fillRoundedRectangle (r.translated (0.0f, (float) i * 1.5f).expanded ((float) i * 1.2f), 6.0f + (float) i);
        }
        drawPanel (g, r, 7.0f);
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path clip;
            clip.addRoundedRectangle (r.reduced (1.0f), 6.0f);
            g.reduceClipRegion (clip);
            drawGrain (g, r, 0.045f);
            // Light from the top left: a faint sheen on the first third of the card only.
            juce::ColourGradient sheen (juce::Colour (0x09ffffff), r.getX(), r.getY(), juce::Colours::transparentWhite,
                                        r.getX() + r.getWidth() * 0.45f, r.getY() + r.getHeight() * 0.35f, false);
            g.setGradientFill (sheen);
            g.fillRect (r);
        }
        if (title.isNotEmpty())
        {
            auto head = r.reduced (16.0f, 0.0f).withHeight (40.0f).toNearestInt();
            drawLabel (g, title, head.withTrimmedTop (4));
            if (hint.isNotEmpty())
            {
                g.setColour (textOff);
                g.setFont (fonts::ui (11.5f));
                g.drawText (hint, head.withTrimmedTop (4), juce::Justification::centredRight, true);
            }
        }
    }

    // ---------------------------------------------------------------------------------------
    // Reels

    namespace
    {
        void reel (juce::Graphics& g, juce::Point<float> c, float R, float angle, float pack, int seed)
        {
            const float hubR = R * 0.27f;
            const float packR = hubR + (R * 0.94f - hubR) * juce::jlimit (0.0f, 1.0f, pack);

            // Shadow on the card.
            juce::ColourGradient sh (juce::Colours::black.withAlpha (0.55f), c.x + 3, c.y + 6, juce::Colours::transparentBlack, c.x + 3 + R * 1.12f, c.y + 6, true);
            g.setGradientFill (sh);
            g.fillEllipse (c.x + 3 - R * 1.12f, c.y + 6 - R * 1.12f, R * 2.24f, R * 2.24f);

            // Tape pack: amber-brown, darker towards the outside, with the wound layers as fine rings.
            juce::ColourGradient pk (acc::tape.brighter (0.25f), c.x, c.y, acc::tape.darker (0.9f), c.x + packR, c.y, true);
            pk.addColour (0.82, acc::tape.darker (0.2f));
            g.setGradientFill (pk);
            g.fillEllipse (c.x - packR, c.y - packR, packR * 2, packR * 2);
            for (float rr = hubR + 2.5f; rr < packR - 0.5f; rr += 1.6f)
            {
                const float j = 0.5f + 0.5f * std::sin (rr * 2.3f + (float) seed);
                g.setColour (juce::Colours::black.withAlpha (0.06f + 0.07f * j));
                g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, 0.5f);
            }
            // The lamp catches the edge of the pack.
            g.setColour (acc::soft.withAlpha (0.25f));
            juce::Path packEdge;
            packEdge.addCentredArc (c.x, c.y, packR - 0.8f, packR - 0.8f, 0.0f, -2.2f, -0.6f, true);
            g.strokePath (packEdge, juce::PathStrokeType (0.9f));

            // Flange: smoked dark polymer with three windows.
            juce::Path flange, windows;
            flange.addEllipse (c.x - R, c.y - R, R * 2, R * 2);
            for (int i = 0; i < 3; ++i)
            {
                const float a0 = angle + (float) i * juce::MathConstants<float>::twoPi / 3.0f;
                juce::Path w;
                w.addCentredArc (c.x, c.y, R * 0.86f, R * 0.86f, 0.0f, a0 + 0.24f, a0 + 1.86f, true);
                w.addCentredArc (c.x, c.y, R * 0.40f, R * 0.40f, 0.0f, a0 + 1.55f, a0 + 0.55f, false);
                w.closeSubPath();
                windows.addPath (w);
            }
            juce::Path solid (flange);
            solid.setUsingNonZeroWinding (false);
            solid.addPath (windows);

            juce::ColourGradient body (juce::Colour (0xff34373b), c.x - R * 0.6f, c.y - R * 0.7f, juce::Colour (0xff111214), c.x + R * 0.7f, c.y + R * 0.8f, false);
            body.addColour (0.5, juce::Colour (0xff1d1f22));
            g.setGradientFill (body);
            g.fillPath (solid);
            {
                // Glass-like see-through: the pack shows a little through the flange.
                g.setColour (acc::tape.withAlpha (0.10f));
                g.fillPath (solid);
            }
            // Turned rings in the flange, very faint.
            for (float rr = R * 0.92f; rr > R * 0.32f; rr -= 2.4f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.012f + 0.01f * (0.5f + 0.5f * std::sin (rr * 1.7f))));
                g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, 0.5f);
            }
            // Window edges: dark cut with a light chamfer on one side.
            g.setColour (juce::Colours::black.withAlpha (0.8f));
            g.strokePath (windows, juce::PathStrokeType (1.4f));
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.strokePath (windows, juce::PathStrokeType (0.7f), juce::AffineTransform::translation (0.5f, 0.7f));

            // Rim.
            g.setColour (juce::Colour (0xff070708));
            g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 1.6f);
            juce::Path rim;
            rim.addCentredArc (c.x, c.y, R - 1.4f, R - 1.4f, 0.0f, -2.6f, -0.3f, true);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.strokePath (rim, juce::PathStrokeType (1.0f));
            // Specular sheen of the lamp, only on one part of the flange.
            juce::Path spec;
            spec.addCentredArc (c.x, c.y, R * 0.66f, R * 0.66f, 0.0f, -1.9f, -1.0f, true);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.strokePath (spec, juce::PathStrokeType (R * 0.42f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // Hub: brushed metal with three drive dogs and the spindle.
            juce::ColourGradient hub (juce::Colour (0xffc9ccd0), c.x - hubR, c.y - hubR, juce::Colour (0xff4b4e53), c.x + hubR, c.y + hubR, false);
            hub.addColour (0.45, juce::Colour (0xff8d9096));
            g.setGradientFill (hub);
            g.fillEllipse (c.x - hubR, c.y - hubR, hubR * 2, hubR * 2);
            for (float rr = hubR - 1.5f; rr > hubR * 0.35f; rr -= 1.3f)
            {
                g.setColour (juce::Colours::black.withAlpha (0.05f));
                g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, 0.4f);
            }
            g.setColour (juce::Colour (0xff0d0e10));
            g.drawEllipse (c.x - hubR, c.y - hubR, hubR * 2, hubR * 2, 1.2f);
            for (int i = 0; i < 3; ++i)
            {
                const float a = angle + 0.95f + (float) i * juce::MathConstants<float>::twoPi / 3.0f;
                const auto p = c + juce::Point<float> (std::cos (a), std::sin (a)) * hubR * 0.6f;
                g.setColour (juce::Colour (0xff1a1b1e));
                g.fillEllipse (p.x - 2.6f, p.y - 2.6f, 5.2f, 5.2f);
                g.setColour (juce::Colours::white.withAlpha (0.25f));
                g.drawEllipse (p.x - 2.6f, p.y - 2.2f, 5.2f, 5.2f, 0.5f);
            }
            g.setColour (juce::Colour (0xff0d0e10));
            g.fillEllipse (c.x - hubR * 0.28f, c.y - hubR * 0.28f, hubR * 0.56f, hubR * 0.56f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillEllipse (c.x - hubR * 0.14f, c.y - hubR * 0.2f, hubR * 0.14f, hubR * 0.12f);
        }

        void tapeStrip (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b)
        {
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawLine ({ a.translated (1.5f, 2.5f), b.translated (1.5f, 2.5f) }, 3.0f);
            g.setColour (acc::tape.darker (0.15f));
            g.drawLine ({ a, b }, 2.6f);
            g.setColour (acc::soft.withAlpha (0.18f));
            g.drawLine ({ a.translated (0, -0.8f), b.translated (0, -0.8f) }, 0.6f);
        }

        void roller (juce::Graphics& g, juce::Point<float> p, float r)
        {
            juce::ColourGradient cg (juce::Colour (0xffd6d8dc), p.x - r, p.y - r, juce::Colour (0xff3e4146), p.x + r, p.y + r, false);
            g.setGradientFill (cg);
            g.fillEllipse (p.x - r, p.y - r, r * 2, r * 2);
            g.setColour (juce::Colour (0xff0d0e10));
            g.drawEllipse (p.x - r, p.y - r, r * 2, r * 2, 1.0f);
            g.fillEllipse (p.x - r * 0.3f, p.y - r * 0.3f, r * 0.6f, r * 0.6f);
        }
    }

    void drawReels (juce::Graphics& g, juce::Rectangle<float> r, float turnLeft, float turnRight, float fill, float rec)
    {
        const float R = juce::jmin (r.getHeight() * 0.44f, r.getWidth() * 0.22f);
        const juce::Point<float> lc (r.getX() + R + 4.0f, r.getY() + R + 2.0f), rc (r.getRight() - R - 4.0f, r.getY() + R + 2.0f);
        const float lPack = 0.95f - 0.72f * fill, rPack = 0.23f + 0.72f * fill;
        const float hubR = R * 0.27f;
        const float lr = hubR + (R * 0.94f - hubR) * lPack, rr = hubR + (R * 0.94f - hubR) * rPack;

        const float baseY = r.getBottom() - 9.0f;
        const juce::Point<float> gl (lc.x + R * 0.55f, baseY), gr (rc.x - R * 0.55f, baseY);
        const auto head = juce::Rectangle<float> (26.0f, 15.0f).withCentre ({ r.getCentreX(), baseY - 1.0f });

        // Tape path first, so the reels sit on top of it.
        tapeStrip (g, { lc.x - lr * 0.1f, lc.y + lr }, { gl.x - 4.0f, gl.y + 4.0f });
        tapeStrip (g, { gl.x, gl.y + 5.0f }, { gr.x, gr.y + 5.0f });
        tapeStrip (g, { gr.x + 4.0f, gr.y + 4.0f }, { rc.x + rr * 0.1f, rc.y + rr });

        // The head: a small chrome block, glowing amber while it records.
        if (rec > 0.01f)
        {
            juce::ColourGradient glow (acc::accent.withAlpha (0.35f * rec), head.getCentreX(), head.getCentreY(),
                                       acc::accent.withAlpha (0.0f), head.getCentreX() + 34.0f, head.getCentreY(), true);
            g.setGradientFill (glow);
            g.fillEllipse (head.expanded (30.0f, 18.0f));
        }
        juce::ColourGradient chrome (juce::Colour (0xffe3e5e8), head.getX(), head.getY(), juce::Colour (0xff4a4d52), head.getX(), head.getBottom(), false);
        g.setGradientFill (chrome);
        g.fillRoundedRectangle (head, 3.0f);
        g.setColour (juce::Colour (0xff0d0e10));
        g.drawRoundedRectangle (head, 3.0f, 1.0f);
        g.setColour (rec > 0.01f ? acc::accent.withAlpha (0.4f + 0.6f * rec) : juce::Colour (0xff222428));
        g.fillRect (head.getCentreX() - 0.75f, head.getY() + 3.0f, 1.5f, head.getHeight() - 6.0f);

        roller (g, gl, 5.5f);
        roller (g, gr, 5.5f);
        reel (g, lc, R, turnLeft, lPack, 3);
        reel (g, rc, R, turnRight, rPack, 7);
    }

    // ---------------------------------------------------------------------------------------
    // Controls

    Segmented::Segmented (juce::StringArray items) : names (std::move (items))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    void Segmented::setSelected (int i, bool notify)
    {
        i = juce::jlimit (0, juce::jmax (0, names.size() - 1), i);
        if (i == selected) return;
        selected = i;
        repaint();
        if (notify && onChange) onChange (i);
    }

    int Segmented::indexAt (int x) const
    {
        return names.isEmpty() ? -1 : juce::jlimit (0, names.size() - 1, x * names.size() / juce::jmax (1, getWidth()));
    }

    void Segmented::mouseDown (const juce::MouseEvent& e) { setSelected (indexAt (e.x), true); }
    void Segmented::mouseMove (const juce::MouseEvent& e) { const int h = indexAt (e.x); if (h != hover) { hover = h; repaint(); } }
    void Segmented::mouseExit (const juce::MouseEvent&) { hover = -1; repaint(); }

    void Segmented::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (inset);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (border);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        const float w = r.getWidth() / (float) juce::jmax (1, names.size());
        for (int i = 0; i < names.size(); ++i)
        {
            auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.5f);
            if (i == selected)
            {
                g.setGradientFill (juce::ColourGradient (acc::well.brighter (0.15f), 0, cell.getY(), acc::well, 0, cell.getBottom(), false));
                g.fillRoundedRectangle (cell, 3.5f);
                g.setColour (acc::edge);
                g.drawRoundedRectangle (cell, 3.5f, 1.0f);
                g.setColour (juce::Colours::white.withAlpha (0.06f));
                g.drawHorizontalLine ((int) cell.getY() + 1, cell.getX() + 3, cell.getRight() - 3);
            }
            else if (i == hover)
            {
                g.setColour (key);
                g.fillRoundedRectangle (cell, 3.5f);
            }
            else if (i > 0 && i - 1 != selected)
            {
                g.setColour (border);
                g.fillRect (cell.getX() - 2.5f, cell.getY() + 6.0f, 1.0f, cell.getHeight() - 12.0f);
            }
            g.setColour (i == selected ? acc::soft : (i == hover ? text : textMuted));
            g.setFont (fonts::mono (13.0f, i == selected));
            g.drawText (names[i], cell, juce::Justification::centred, false);
        }
    }

    SwitchRow::SwitchRow (juce::String t, juce::String s) : title (std::move (t)), sub (std::move (s))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void SwitchRow::mouseUp (const juce::MouseEvent& e)
    {
        if (! getLocalBounds().contains (e.getPosition())) return;
        on = ! on;
        repaint();
        if (onChange) onChange (on);
    }

    void SwitchRow::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        if (isMouseOver())
        {
            g.setColour (juce::Colours::white.withAlpha (0.025f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        auto sw = r.removeFromRight (40.0f).withSizeKeepingCentre (36.0f, 20.0f);
        knob += ((on ? 1.0f : 0.0f) - knob) * 0.6f;
        if (std::abs (knob - (on ? 1.0f : 0.0f)) > 0.01f) repaint();
        g.setColour (on ? acc::well.brighter (0.2f) : inset);
        g.fillRoundedRectangle (sw, 10.0f);
        g.setColour (on ? acc::edge : borderHi);
        g.drawRoundedRectangle (sw.reduced (0.5f), 10.0f, 1.0f);
        const auto kc = juce::Point<float> (sw.getX() + 10.0f + knob * 16.0f, sw.getCentreY());
        if (on)
        {
            g.setColour (acc::accent.withAlpha (0.25f));
            g.fillEllipse (kc.x - 10, kc.y - 10, 20, 20);
        }
        juce::ColourGradient kg (on ? acc::soft : juce::Colour (0xff9aa1a9), kc.x, kc.y - 7, on ? acc::accent : juce::Colour (0xff5e656d), kc.x, kc.y + 7, false);
        g.setGradientFill (kg);
        g.fillEllipse (kc.x - 7, kc.y - 7, 14, 14);

        r.removeFromLeft (8.0f);
        g.setColour (text);
        g.setFont (fonts::ui (13.5f, true));
        if (sub.isEmpty()) g.drawText (title, r, juce::Justification::centredLeft, true);
        else
        {
            g.drawText (title, r.removeFromTop (r.getHeight() * 0.55f), juce::Justification::bottomLeft, true);
            g.setColour (label);
            g.setFont (fonts::ui (11.5f));
            g.drawText (sub, r, juce::Justification::topLeft, true);
        }
    }

    SaveKey::SaveKey() : juce::Button ("SAVE")
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    void SaveKey::setLines (const juce::String& m, const juce::String& s)
    {
        if (m == mainText && s == subText) return;
        mainText = m;
        subText = s;
        repaint();
    }

    void SaveKey::tick()
    {
        flashLevel *= 0.88f;
        breathe = 0.5f + 0.5f * (float) std::sin (juce::Time::getMillisecondCounterHiRes() * 0.0025);
        repaint();
    }

    void SaveKey::paintButton (juce::Graphics& g, bool over, bool down)
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        // Glow around the key: breathes slowly, flares when pressed by MIDI.
        const float glow = 0.10f + 0.06f * breathe + 0.5f * flashLevel + (over ? 0.06f : 0.0f);
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (acc::accent.withAlpha (glow * 0.18f));
            g.fillRoundedRectangle (r.expanded ((float) i * 1.6f), 9.0f + (float) i);
        }
        auto key = r.translated (0.0f, down ? 1.5f : 0.0f);
        juce::ColourGradient body (acc::soft.interpolatedWith (acc::accent, 0.35f), 0, key.getY(), acc::deep, 0, key.getBottom(), false);
        body.addColour (0.5, acc::accent);
        g.setGradientFill (body);
        g.fillRoundedRectangle (key, 8.0f);
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path clip;
            clip.addRoundedRectangle (key, 8.0f);
            g.reduceClipRegion (clip);
            drawGrain (g, key, 0.06f);
            if (flashLevel > 0.01f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.35f * flashLevel));
                g.fillRect (key);
            }
            // Progress: the key fills dark from left to right while the take is written.
            if (progress >= 0.0f)
            {
                g.setColour (juce::Colours::black.withAlpha (0.28f));
                g.fillRect (key.withWidth (key.getWidth() * (1.0f - progress)).withRightX (key.getRight()));
            }
        }
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawHorizontalLine ((int) key.getY() + 1, key.getX() + 8, key.getRight() - 8);
        g.setColour (juce::Colour (0xff3a2408).withAlpha (0.9f));
        g.drawRoundedRectangle (key.reduced (0.5f), 8.0f, 1.0f);

        // Icon: a small "rewind into the folder" mark – a down arrow into a tray.
        auto content = key.reduced (18.0f, 10.0f);
        auto icon = content.removeFromLeft (30.0f).withSizeKeepingCentre (26.0f, 26.0f);
        const auto ink = juce::Colour (0xff1c1206);
        juce::Path p;
        p.startNewSubPath (icon.getCentreX(), icon.getY() + 2);
        p.lineTo (icon.getCentreX(), icon.getY() + 15);
        p.startNewSubPath (icon.getCentreX() - 6, icon.getY() + 9);
        p.lineTo (icon.getCentreX(), icon.getY() + 15.5f);
        p.lineTo (icon.getCentreX() + 6, icon.getY() + 9);
        p.startNewSubPath (icon.getX() + 2, icon.getY() + 16);
        p.lineTo (icon.getX() + 2, icon.getBottom() - 2);
        p.lineTo (icon.getRight() - 2, icon.getBottom() - 2);
        p.lineTo (icon.getRight() - 2, icon.getY() + 16);
        g.setColour (ink);
        g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        content.removeFromLeft (12.0f);
        g.setColour (ink);
        g.setFont (fonts::ui (24.0f, true).withExtraKerningFactor (0.16f));
        g.drawText (mainText, content.removeFromTop (content.getHeight() * 0.58f), juce::Justification::bottomLeft, false);
        g.setColour (ink.withAlpha (0.72f));
        g.setFont (fonts::mono (12.5f));
        g.drawText (subText, content, juce::Justification::topLeft, true);

        if (! isEnabled())
        {
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillRoundedRectangle (r, 8.0f);
        }
    }

    Look::Look() : swtd::LookAndFeel (acc::accent)
    {
        setColour (juce::TextButton::buttonOnColourId, acc::well);
        setColour (juce::TextButton::textColourOnId, acc::soft);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, acc::well);
        setColour (juce::PopupMenu::highlightedTextColourId, acc::soft);
        setColour (juce::PopupMenu::headerTextColourId, label);
        setColour (juce::TextEditor::backgroundColourId, inset);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, borderHi);
        setColour (juce::TextEditor::focusedOutlineColourId, acc::edge);
        setColour (juce::TextEditor::highlightColourId, acc::well.brighter (0.3f));
        setColour (juce::CaretComponent::caretColourId, acc::accent);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ToggleButton::tickColourId, acc::accent);
        setColour (juce::Slider::thumbColourId, acc::accent);
        setColour (juce::ListBox::textColourId, text);
    }

    void Look::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
        g.setGradientFill (juce::ColourGradient (panelTop.brighter (0.04f), 0, 0, panel, 0, (float) h, false));
        g.fillAll();
        drawGrain (g, r, 0.04f);
        g.setColour (borderHi);
        g.drawRect (r, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine (1, 1.0f, (float) w - 1.0f);
    }

    juce::Font Look::getPopupMenuFont() { return fonts::ui (14.5f); }

    void Look::getIdealPopupMenuItemSize (const juce::String& txt, bool isSeparator, int, int& idealWidth, int& idealHeight)
    {
        if (isSeparator) { idealWidth = 60; idealHeight = 11; return; }
        idealHeight = 32;
        idealWidth = (int) juce::GlyphArrangement::getStringWidth (getPopupMenuFont(), txt) + 74;
    }

    void Look::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
    {
        swtd::drawLabel (g, name, area.withTrimmedLeft (14).withTrimmedTop (6), juce::Justification::centredLeft, label);
    }

    void Look::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                  bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& txt,
                                  const juce::String& shortcut, const juce::Drawable*, const juce::Colour* textColour)
    {
        auto r = area.toFloat();
        if (isSeparator)
        {
            g.setColour (border);
            g.fillRect (r.reduced (12.0f, 0.0f).withSizeKeepingCentre (r.getWidth() - 24.0f, 1.0f));
            return;
        }
        auto row = r.reduced (5.0f, 2.0f);
        if (isHighlighted && isActive)
        {
            g.setColour (acc::well);
            g.fillRoundedRectangle (row, 5.0f);
            g.setColour (acc::edge);
            g.drawRoundedRectangle (row.reduced (0.5f), 5.0f, 1.0f);
        }
        // Left: a check mark for what is switched on.
        auto tick = row.removeFromLeft (30.0f);
        if (isTicked)
        {
            const auto c = tick.getCentre();
            juce::Path p;
            p.startNewSubPath (c.x - 5.0f, c.y + 0.5f);
            p.lineTo (c.x - 1.5f, c.y + 4.0f);
            p.lineTo (c.x + 5.5f, c.y - 4.5f);
            g.setColour (isActive ? acc::accent : textOff);
            g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (hasSubMenu)
        {
            auto arrow = row.removeFromRight (20.0f);
            const auto c = arrow.getCentre();
            juce::Path p;
            p.startNewSubPath (c.x - 2.5f, c.y - 5.0f);
            p.lineTo (c.x + 2.5f, c.y);
            p.lineTo (c.x - 2.5f, c.y + 5.0f);
            g.setColour (isHighlighted ? acc::soft : textMuted);
            g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (shortcut.isNotEmpty())
        {
            g.setColour (textOff);
            g.setFont (fonts::mono (12.0f));
            g.drawText (shortcut, row.removeFromRight (90.0f), juce::Justification::centredRight);
        }
        auto col = textColour != nullptr ? *textColour : (isHighlighted ? acc::soft : text);
        if (! isActive) col = textOff;
        g.setColour (col);
        g.setFont (getPopupMenuFont());
        g.drawFittedText (txt, row.toNearestInt(), juce::Justification::centredLeft, 1, 0.9f);
    }

    // ---------------------------------------------------------------------------------------
    // Menus that close cleanly

    void showMenu (juce::PopupMenu& m, juce::Component& owner, juce::PopupMenu::Options options, std::function<void (int)> done)
    {
        // JUCE lets the click that closes a menu fall through to whatever lies underneath - except on the
        // component the menu belongs to: there the click only closes it. So the menu belongs to the whole
        // window, and is placed where it was asked for.
        auto area = options.getTargetScreenArea();
        if (area.isEmpty())
            area = options.getTargetComponent() != nullptr ? options.getTargetComponent()->getScreenBounds() : owner.getScreenBounds();
        auto* top = owner.getTopLevelComponent();
        options = options.withTargetComponent (top != nullptr ? top : &owner)
                         .withTargetScreenArea (area)
                         .withMinimumWidth (juce::jmax (220, options.getMinimumWidth()))
                         .withStandardItemHeight (32);
        m.setLookAndFeel (&owner.getLookAndFeel());
        m.showMenuAsync (options, [done = std::move (done)] (int result) { if (done) done (result); });
    }
}
