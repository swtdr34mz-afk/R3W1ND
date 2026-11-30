#include "Lanes.h"
#include "Lang.h"

#include <cmath>

namespace swtd::r3w1nd
{
    namespace
    {
        constexpr float nameW = 168.0f, meterW = 6.0f, rulerH = 26.0f, gapY = 4.0f;

        juce::String clockOf (int64_t ms, bool seconds = false) { return juce::Time (ms).formatted (seconds ? "%H:%M:%S" : "%H:%M"); }

        juce::String lengthOf (double seconds)
        {
            const int s = (int) std::round (juce::jmax (0.0, seconds));
            return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
        }

        const juce::String dot = juce::String::fromUTF8 (" · ");
    }

    Lanes::Lanes (Engine& e) : engine (e)
    {
        levels.assign (64, 0.0f);
        held.assign (64, 0.0f);
    }

    juce::Rectangle<float> Lanes::tapeArea() const
    {
        auto r = getLocalBounds().toFloat().withTrimmedTop (rulerH);
        r.removeFromLeft (nameW + meterW + 10.0f);
        r.removeFromRight (2.0f);
        return r;
    }

    void Lanes::layoutRows (const TapeView& v)
    {
        rows.clear();
        const auto tracks = engine.tracks();
        for (int i = 0; i < v.channels; ++i)
        {
            const bool stereo = i < (int) tracks.size() && tracks[(size_t) i].stereoWithNext && i + 1 < v.channels;
            rows.push_back ({ i, stereo ? 2 : 1, {} });
            if (stereo) ++i;
        }
        const auto t = tapeArea();
        int units = 0;
        for (auto& r : rows) units += r.count;
        const float totalGap = gapY * (float) juce::jmax (0, (int) rows.size() - 1);
        const float unit = units > 0 ? (t.getHeight() - totalGap) / (float) units : 0.0f;
        float y = t.getY();
        for (auto& r : rows)
        {
            r.area = { t.getX(), y, t.getWidth(), unit * (float) r.count };
            y += r.area.getHeight() + gapY;
        }
    }

    double Lanes::viewSpan (const TapeView& v) const
    {
        const double whole = (double) v.shownFrames;
        if (spanSec <= 0 || v.sampleRate <= 0) return whole;
        return juce::jlimit (juce::jmin (whole, 30.0 * v.sampleRate), whole, spanSec * v.sampleRate);
    }

    double Lanes::viewEnd (const TapeView& v) const
    {
        if (follow) return (double) v.total;
        const double span = viewSpan (v);
        return juce::jlimit (juce::jmin ((double) v.total, (double) v.oldest + span), (double) v.total, pinnedEnd);
    }

    double Lanes::frameAt (float x, const TapeView& v) const
    {
        const auto t = tapeArea();
        const double span = viewSpan (v);
        return viewEnd (v) - span + (double) (x - t.getX()) / (double) t.getWidth() * span;
    }

    float Lanes::xOf (double frame, const TapeView& v) const
    {
        const auto t = tapeArea();
        const double span = viewSpan (v);
        return t.getX() + (float) ((frame - (viewEnd (v) - span)) / juce::jmax (1.0, span) * (double) t.getWidth());
    }

    void Lanes::zoomBy (double factor, float anchorX)
    {
        const auto v = last;
        if (v.sampleRate <= 0 || v.shownFrames == 0) return;
        const auto t = tapeArea();
        const double oldSpan = viewSpan (v);
        const double whole = (double) v.shownFrames / v.sampleRate;
        double secs = juce::jlimit (juce::jmin (whole, 30.0), whole, oldSpan / v.sampleRate * factor);
        if (! follow && anchorX >= t.getX())
        {
            // Keep the moment under the mouse where it is.
            const double anchor = frameAt (anchorX, v);
            const double rel = (double) (anchorX - t.getX()) / (double) t.getWidth();
            pinnedEnd = anchor + (1.0 - rel) * secs * v.sampleRate;
            if (pinnedEnd >= (double) v.total) follow = true;
        }
        spanSec = secs >= whole - 0.5 ? 0.0 : secs;
        if (spanSec == 0.0) follow = true;
        repaint();
    }

    void Lanes::zoomFit() { spanSec = 0; follow = true; repaint(); }

    void Lanes::pan (double fraction)
    {
        const auto v = last;
        if (v.sampleRate <= 0) return;
        const double span = viewSpan (v);
        if (span >= (double) v.shownFrames - 1.0) return;   // the whole tape is in view: nothing to scroll
        double end = viewEnd (v) + fraction * span;
        if (end >= (double) v.total) { follow = true; repaint(); return; }
        follow = false;
        pinnedEnd = juce::jmax ((double) v.oldest + span, end);
        repaint();
    }

    void Lanes::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        const float dx = w.deltaX, dy = w.deltaY;
        if (e.mods.isShiftDown() || std::abs (dx) > std::abs (dy))
            pan (-(double) (std::abs (dx) > std::abs (dy) ? dx : dy) * 0.6);
        else if (std::abs (dy) > 0.0001f)
            zoomBy (std::pow (0.8, (double) dy * 4.0), e.position.x);
    }

    int Lanes::rowAt (juce::Point<float> p) const
    {
        for (size_t i = 0; i < rows.size(); ++i)
            if (p.y >= rows[i].area.getY() && p.y < rows[i].area.getBottom() + gapY) return (int) i;
        return -1;
    }

    void Lanes::tick()
    {
        const auto v = engine.view();
        for (int c = 0; c < v.channels && c < (int) levels.size(); ++c)
        {
            const float m = engine.meter (c);
            levels[(size_t) c] = juce::jmax (m, levels[(size_t) c] * 0.84f);
            held[(size_t) c] = m >= held[(size_t) c] ? m : held[(size_t) c] * 0.985f;
        }
        last = v;
        repaint();
    }

    // ---------------------------------------------------------------------------------------

    void Lanes::paint (juce::Graphics& g)
    {
        const auto v = last;
        layoutRows (v);
        const auto t = tapeArea();

        if (v.channels == 0)
        {
            auto box = getLocalBounds().toFloat().withSizeKeepingCentre (juce::jmin (520.0f, (float) getWidth() - 40.0f), 120.0f);
            g.setColour (inset);
            g.fillRoundedRectangle (box, 8.0f);
            g.setColour (border);
            g.drawRoundedRectangle (box, 8.0f, 1.0f);
            g.setColour (text);
            g.setFont (fonts::ui (16.0f, true));
            g.drawText (TR ("Waiting for the interface"), box.removeFromTop (60).withTrimmedTop (16), juce::Justification::centred);
            g.setColour (textMuted);
            g.setFont (fonts::ui (13.0f));
            g.drawFittedText (engine.deviceProblem().isNotEmpty() ? engine.deviceProblem() : TR ("Choose your audio interface under Menu."),
                              box.reduced (20, 0).toNearestInt(), juce::Justification::centredTop, 2);
            return;
        }

        paintRuler (g, v, t);
        const auto tracks = engine.tracks();
        const auto inputs = engine.inputNames();
        for (size_t ri = 0; ri < rows.size(); ++ri)
        {
            const auto& row = rows[ri];
            const bool skip = row.first < (int) tracks.size() && tracks[(size_t) row.first].skip;
            paintLane (g, v, row, skip, t);

            // --- name column
            auto nameArea = juce::Rectangle<float> (0.0f, row.area.getY(), nameW, row.area.getHeight());
            if ((int) ri == hoverRow)
            {
                g.setColour (key);
                g.fillRoundedRectangle (nameArea, 5.0f);
                g.setColour (borderHi);
                g.drawRoundedRectangle (nameArea.reduced (0.5f), 5.0f, 1.0f);
            }
            auto n = nameArea.reduced (10.0f, 0.0f);
            const auto num = juce::String (row.first + 1).paddedLeft ('0', 2) + (row.count == 2 ? "+" + juce::String (row.first + 2).paddedLeft ('0', 2) : juce::String());
            g.setColour (textOff);
            g.setFont (fonts::mono (11.5f));
            g.drawText (num, n.removeFromLeft (row.count == 2 ? 44.0f : 24.0f), juce::Justification::centredLeft, false);

            const bool twoLines = row.area.getHeight() >= 34.0f;
            juce::String sub;
            if (skip) sub = TR ("not saved");
            else if (row.count == 2) sub = TR ("stereo");
            else if (row.first < inputs.size()) sub = inputs[row.first];
            if ((int) ri == hoverRow) n.removeFromRight (16.0f);
            g.setColour (skip ? textOff : text);
            g.setFont (fonts::ui (juce::jlimit (11.5f, 14.0f, row.area.getHeight() * 0.42f), true));
            g.drawText (engine.trackName (row.first), twoLines ? n.withTrimmedBottom (n.getHeight() * 0.45f) : n,
                        twoLines ? juce::Justification::bottomLeft : juce::Justification::centredLeft, true);
            if (twoLines)
            {
                g.setColour (skip ? textOff : label);
                g.setFont (fonts::ui (11.0f));
                g.drawText (sub, n.withTrimmedTop (n.getHeight() * 0.58f), juce::Justification::topLeft, true);
            }
            if ((int) ri == hoverRow)   // a small pencil: names can be changed
            {
                const auto c = juce::Point<float> (nameArea.getRight() - 14.0f, nameArea.getCentreY());
                juce::Path pen;
                pen.startNewSubPath (c.x - 4, c.y + 4);
                pen.lineTo (c.x + 3, c.y - 3);
                g.setColour (acc::accent);
                g.strokePath (pen, juce::PathStrokeType (2.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                g.fillEllipse (c.x - 5.5f, c.y + 3.0f, 2.5f, 2.5f);
            }

            // --- meters (one bar per channel of the row)
            auto m = juce::Rectangle<float> (nameW + 4.0f, row.area.getY() + 2.0f, meterW, row.area.getHeight() - 4.0f);
            for (int k = 0; k < row.count; ++k)
            {
                const int c = row.first + k;
                auto bar = row.count == 2 ? m.withWidth (2.5f).translated ((float) k * 3.5f, 0.0f) : m;
                g.setColour (inset);
                g.fillRoundedRectangle (bar, 1.5f);
                const float lv = level (c);
                const float db = lv > 0 ? 20.0f * std::log10 (lv) : -100.0f;
                const float frac = juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f);
                if (frac > 0.0f)
                {
                    auto fillR = bar.withTop (bar.getBottom() - bar.getHeight() * frac);
                    juce::ColourGradient mg (good, 0, bar.getBottom(), danger, 0, bar.getY(), false);
                    mg.addColour (0.72, warn);
                    g.setGradientFill (mg);
                    g.fillRoundedRectangle (fillR, 1.5f);
                }
                const float hd = held[(size_t) c] > 0 ? juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (held[(size_t) c]) + 54.0f) / 54.0f) : 0.0f;
                if (hd > 0.02f)
                {
                    g.setColour (hd > 0.97f ? danger : textMuted);
                    g.fillRect (bar.getX(), bar.getBottom() - bar.getHeight() * hd, bar.getWidth(), 1.2f);
                }
            }
        }

        // --- NOW: the head, where the sound arrives (only while the view follows it)
        if (follow)
        {
            const float x = t.getRight();
            juce::ColourGradient glow (acc::accent.withAlpha (0.0f), x - 26.0f, 0, acc::accent.withAlpha (0.10f), x, 0, false);
            g.setGradientFill (glow);
            g.fillRect (t.withLeft (x - 26.0f));
            g.setColour (acc::accent.withAlpha (0.85f));
            g.fillRect (x - 1.5f, t.getY() - 4.0f, 1.5f, t.getHeight() + 4.0f);
        }

        // --- selection
        if (hasSelection())
        {
            const float x0 = juce::jmax (t.getX(), xOf ((double) selFirst, v)), x1 = juce::jmin (t.getRight(), xOf ((double) selEnd, v));
            auto sel = juce::Rectangle<float> (x0, t.getY(), x1 - x0, t.getHeight());
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (sel);
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.fillRect (x0, t.getY() - 4.0f, 1.2f, t.getHeight() + 4.0f);
            g.fillRect (x1 - 1.2f, t.getY() - 4.0f, 1.2f, t.getHeight() + 4.0f);
            const auto txt = lengthOf ((double) (selEnd - selFirst) / juce::jmax (1, v.sampleRate)) + dot + TR ("SAVE keeps this part");
            g.setFont (fonts::ui (12.0f, true));
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 24.0f;
            auto chip = juce::Rectangle<float> (w, 24.0f).withCentre ({ juce::jlimit (t.getX() + w * 0.5f, t.getRight() - w * 0.5f, (x0 + x1) * 0.5f), t.getBottom() - 20.0f });
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillRoundedRectangle (chip.translated (0, 2), 12.0f);
            g.setColour (juce::Colour (0xfff2f4f6));
            g.fillRoundedRectangle (chip, 12.0f);
            g.setColour (background);
            g.drawText (txt, chip, juce::Justification::centred);
        }

        // --- hover: where in time the mouse is
        if (hoverX >= t.getX() && hoverX <= t.getRight() && dragAnchor < 0 && v.sampleRate > 0)
        {
            const double f = frameAt (hoverX, v);
            if (f >= (double) v.oldest && f <= (double) v.total)
            {
                g.setColour (juce::Colours::white.withAlpha (0.25f));
                g.fillRect (hoverX, t.getY(), 1.0f, t.getHeight());
                const auto txt = clockOf (v.unixMsOf ((uint64_t) f), true) + "  -" + lengthOf (((double) v.total - f) / v.sampleRate);
                g.setFont (fonts::mono (11.5f));
                const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 16.0f;
                auto chip = juce::Rectangle<float> (w, 19.0f).withCentre ({ juce::jlimit (t.getX() + w * 0.5f, t.getRight() - w * 0.5f, hoverX), t.getY() - 12.0f });
                g.setColour (panelTop);
                g.fillRoundedRectangle (chip, 4.0f);
                g.setColour (borderHi);
                g.drawRoundedRectangle (chip, 4.0f, 1.0f);
                g.setColour (text);
                g.drawText (txt, chip, juce::Justification::centred);
            }
        }
    }

    void Lanes::paintRuler (juce::Graphics& g, const TapeView& v, juce::Rectangle<float> t)
    {
        if (v.sampleRate <= 0 || v.shownFrames == 0) return;
        const double span = viewSpan (v), end = viewEnd (v);
        const double spanS = span / v.sampleRate;
        static const int steps[] = { 5, 10, 15, 30, 60, 120, 300, 600, 1200 };
        int step = 1200;
        for (int st : steps) if (spanS / st <= 7.0) { step = st; break; }
        const int64_t endMs = v.unixMsOf ((uint64_t) juce::jmax (0.0, end));
        const int64_t firstMs = endMs - (int64_t) (spanS * 1000.0);
        const int64_t stepMs = (int64_t) step * 1000;
        const float y = t.getY() - 6.0f;

        for (int64_t m = (firstMs / (stepMs / 5) + 1) * (stepMs / 5); m < endMs; m += stepMs / 5)   // small ticks
        {
            const float x = t.getX() + (float) ((double) (m - firstMs) / (double) juce::jmax ((int64_t) 1, endMs - firstMs)) * t.getWidth();
            g.setColour (border);
            g.fillRect (x, y + 2.0f, 1.0f, 3.0f);
        }
        // Takes: amber chips on the ruler (the clock times make room for them).
        std::vector<juce::Rectangle<float>> takeChips;
        for (const auto& take : engine.takes())
        {
            if (take.fromPreviousSession || take.end == 0) continue;
            const float x0 = xOf ((double) take.first, v), x1 = xOf ((double) take.end, v);
            if (x1 < t.getX() || x0 > t.getRight()) continue;
            const float cx0 = juce::jmax (t.getX(), x0);
            g.setColour (acc::accent.withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float> (cx0, y + 1.0f, juce::jmin (t.getRight(), x1) - cx0, 2.0f));
            auto chip = juce::Rectangle<float> (juce::jmax (cx0, t.getX() + 70.0f), y - 18.0f, 64.0f, 16.0f);
            if (chip.getRight() > t.getRight() - 80.0f) chip.setX (t.getRight() - 80.0f - chip.getWidth() - 4.0f);
            takeChips.push_back (chip);
            g.setColour (acc::well);
            g.fillRoundedRectangle (chip, 3.0f);
            g.setColour (acc::edge);
            g.drawRoundedRectangle (chip, 3.0f, 1.0f);
            g.setColour (acc::soft);
            g.setFont (fonts::ui (10.0f, true).withExtraKerningFactor (0.1f));
            g.drawText (upper (TR ("Take")) + " " + juce::String (take.number).paddedLeft ('0', 2), chip, juce::Justification::centred);
        }

        for (int64_t m = (firstMs / stepMs + 1) * stepMs; m < endMs; m += stepMs)
        {
            const float x = t.getX() + (float) ((double) (m - firstMs) / (double) juce::jmax ((int64_t) 1, endMs - firstMs)) * t.getWidth();
            g.setColour (borderHi);
            g.fillRect (x, y, 1.0f, 5.0f);
            const auto lab = juce::Rectangle<float> (x - 34, y - 17, 68, 14);
            if (x < t.getX() + 70.0f || x > t.getRight() - 70.0f) continue;
            bool covered = false;
            for (auto& c : takeChips) covered = covered || c.expanded (4.0f, 0.0f).intersects (lab);
            if (covered) continue;
            g.setColour (label);
            g.setFont (fonts::mono (11.0f));
            g.drawText (clockOf (m, step < 60), lab, juce::Justification::centred);
        }

        // Zoom chip on the left: how much is in view; click it for the whole tape again.
        {
            g.setFont (fonts::mono (11.0f));
            const auto txt = isZoomed() ? juce::String::fromUTF8 ("⊖ ") + lengthOf (spanS) : TR ("whole tape");
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 18.0f;
            zoomChip = juce::Rectangle<float> (w, 18.0f).withPosition (t.getX(), y - 19.0f);
            g.setColour (isZoomed() ? key : inset);
            g.fillRoundedRectangle (zoomChip, 4.0f);
            g.setColour (isZoomed() ? borderHi : border);
            g.drawRoundedRectangle (zoomChip, 4.0f, 1.0f);
            g.setColour (isZoomed() ? text : label);
            g.drawText (txt, zoomChip, juce::Justification::centred);
        }

        // NOW chip at the head; while scrolled back it is a button that jumps back to NOW.
        g.setFont (fonts::ui (10.5f, true).withExtraKerningFactor (0.12f));
        const auto nowTxt = follow ? upper (TR ("now")) : upper (TR ("now")) + juce::String::fromUTF8 (" ▸");
        const float cw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), nowTxt) + 18.0f;
        nowChip = juce::Rectangle<float> (cw, 18.0f).withCentre ({ t.getRight() - cw * 0.5f, y - 10.0f });
        g.setColour (follow ? acc::accent : acc::well);
        g.fillRoundedRectangle (nowChip, 4.0f);
        if (! follow)
        {
            g.setColour (acc::edge);
            g.drawRoundedRectangle (nowChip, 4.0f, 1.0f);
        }
        g.setColour (follow ? background : acc::soft);
        g.drawText (nowTxt, nowChip, juce::Justification::centred);
    }

    void Lanes::paintLane (juce::Graphics& g, const TapeView& v, const Row& row, bool skip, juce::Rectangle<float> t)
    {
        const auto a = row.area;
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addRoundedRectangle (a, 5.0f);

        // Lane: a dark strip of tape, a touch warmer than the panels, with fine lengthwise streaks.
        g.setColour (acc::lane);
        g.fillPath (clip);
        g.reduceClipRegion (clip);
        drawGrain (g, a, 0.03f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));   // centre line
        g.fillRect (a.getX(), a.getCentreY() - 0.5f, a.getWidth(), 1.0f);

        // Leader: before the recording began.
        if (xOf (0.0, v) > a.getX())
        {
            const float lx = juce::jmin (a.getRight(), xOf (0.0, v));
            auto leader = a.withRight (lx);
            g.setColour (juce::Colours::white.withAlpha (0.018f));
            g.fillRect (leader);
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            for (float x = leader.getX() - a.getHeight(); x < leader.getRight(); x += 9.0f)
                g.drawLine (x, a.getBottom(), x + a.getHeight(), a.getY(), 1.0f);
            g.setColour (borderHi);
            g.fillRect (lx, a.getY(), 1.0f, a.getHeight());
        }

        // Takes: a warm tint over what was saved.
        for (const auto& take : engine.takes())
        {
            if (take.fromPreviousSession || take.end == 0) continue;
            const float x0 = xOf ((double) take.first, v), x1 = xOf ((double) take.end, v);
            if (x1 < a.getX()) continue;
            g.setColour (acc::accent.withAlpha (0.035f));
            g.fillRect (juce::Rectangle<float> (x0, a.getY(), x1 - x0, a.getHeight()));
            g.setColour (acc::accent.withAlpha (0.35f));
            g.fillRect (x0, a.getY(), 1.0f, a.getHeight());
        }

        const juce::ScopedReadLock rl (engine.overviewLock());
        const auto& ov = engine.overview();
        if (v.shownFrames == 0 || ov.numChannels() != v.channels) return;
        const int px = (int) t.getWidth();
        const uint32_t bf = ov.framesPerBlock();

        for (int k = 0; k < row.count; ++k)
        {
            const int c = row.first + k;
            const float laneH = a.getHeight() / (float) row.count;
            const float cy = a.getY() + laneH * ((float) k + 0.5f);
            const float halfMax = laneH * 0.42f;

            // One thin line per pixel, mirrored around the centre: the peaks as a light veil, the average
            // level (RMS) as the solid body inside it. Plain, smooth, like a modern sample editor.
            int firstX = -1;
            std::vector<uint8_t> hot ((size_t) px, 0);
            auto toAmp = [] (float v) { return v <= 0.0f ? 0.0f : std::pow (std::pow (10.0f, (v * 72.0f - 72.0f) / 20.0f), 0.62f); };
            const auto body = skip ? juce::Colour (0xff6a7078) : acc::accent;
            const float x0 = t.getX();
            for (int x = 0; x < px; ++x)
            {
                const double f0 = frameAt (t.getX() + (float) x, v), f1 = frameAt (t.getX() + (float) x + 1.0f, v);
                if (f1 <= (double) v.oldest || f0 < 0) continue;
                if (firstX < 0) firstX = x;
                const auto b0 = (uint64_t) juce::jmax (0.0, f0) / bf, b1 = juce::jmax (b0 + 1, (uint64_t) juce::jmax (0.0, f1) / bf);
                float pk = 0.0f, rm = 0.0f;
                for (auto b = b0; b < b1; ++b) { pk = juce::jmax (pk, ov.level (c, b)); rm = juce::jmax (rm, ov.rms (c, b)); }
                hot[(size_t) x] = pk > 0.986f;
                const float hp = juce::jmax (0.5f, toAmp (pk) * halfMax), hr = juce::jmin (hp, toAmp (rm) * halfMax);
                g.setColour (body.withAlpha (skip ? 0.2f : 0.3f));
                g.fillRect (x0 + (float) x, cy - hp, 1.0f, hp * 2.0f);
                if (hr > 0.4f)
                {
                    g.setColour (body.withAlpha (skip ? 0.4f : 0.78f));
                    g.fillRect (x0 + (float) x, cy - hr, 1.0f, hr * 2.0f);
                }
            }
            if (firstX < 0) continue;

            for (int x = firstX; x < px; ++x)   // clipping: small red marks at the top of the lane
                if (hot[(size_t) x] && ! skip)
                {
                    g.setColour (danger);
                    g.fillRect (x0 + (float) x, a.getY() + laneH * (float) k + 1.0f, 1.0f, 3.0f);
                }

        }

        // Older sound fades a little: the tape runs from the past (left) to now (right).
        g.setGradientFill (juce::ColourGradient (acc::lane.withAlpha (0.45f), a.getX(), 0, acc::lane.withAlpha (0.0f), a.getX() + a.getWidth() * 0.25f, 0, false));
        g.fillRect (a.withWidth (a.getWidth() * 0.3f));
        if (row.count == 2)
        {
            g.setColour (border);
            g.fillRect (a.getX(), a.getCentreY(), a.getWidth(), 1.0f);
        }
    }

    // ---------------------------------------------------------------------------------------
    // Mouse

    void Lanes::mouseMove (const juce::MouseEvent& e)
    {
        const bool onNames = e.position.x < nameW + 2.0f;
        hoverRow = onNames ? rowAt (e.position) : -1;
        hoverX = tapeArea().contains (e.position) ? e.position.x : -1.0f;
        if (nowChip.contains (e.position) || zoomChip.contains (e.position)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); repaint(); return; }
        setMouseCursor (hoverRow >= 0 ? juce::MouseCursor::PointingHandCursor
                                      : (hoverX >= 0 ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor));
        repaint();
    }

    void Lanes::mouseExit (const juce::MouseEvent&) { hoverRow = -1; hoverX = -1; repaint(); }

    void Lanes::mouseDown (const juce::MouseEvent& e)
    {
        const auto t = tapeArea();
        if (nowChip.contains (e.position)) { follow = true; repaint(); return; }
        if (zoomChip.contains (e.position)) { if (isZoomed()) zoomFit(); else zoomBy (0.25); return; }
        if (e.position.x < nameW + 2.0f || (e.mods.isPopupMenu() && rowAt (e.position) >= 0))
        {
            if (const int r = rowAt (e.position); r >= 0) showTrackMenu (r);
            return;
        }
        if (! t.contains (e.position) || last.shownFrames == 0) return;
        dragAnchor = frameAt (e.position.x, last);
        selFirst = selEnd = 0;
        repaint();
    }

    void Lanes::mouseDrag (const juce::MouseEvent& e)
    {
        if (dragAnchor < 0) return;
        const auto t = tapeArea();
        const double here = frameAt (juce::jlimit (t.getX(), t.getRight(), e.position.x), last);
        const double lo = juce::jmax ((double) last.oldest, juce::jmin (dragAnchor, here)), hi = juce::jmin ((double) last.total, juce::jmax (dragAnchor, here));
        if (hi - lo > last.sampleRate * 0.5) { selFirst = (uint64_t) lo; selEnd = (uint64_t) hi; }
        else selFirst = selEnd = 0;
        repaint();
    }

    void Lanes::mouseUp (const juce::MouseEvent&)
    {
        dragAnchor = -1;
        if (onSelectionChanged) onSelectionChanged();
    }

    void Lanes::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (e.position.x < nameW + 2.0f)
            if (const int r = rowAt (e.position); r >= 0) renameTrack (rows[(size_t) r].first);
    }

    void Lanes::renameTrack (int index)
    {
        auto* w = new juce::AlertWindow (TR ("Name of the input"), TRF ("Input {0}: which instrument is plugged in?", index + 1),
                                         juce::MessageBoxIconType::NoIcon, this);
        auto tracks = engine.tracks();
        w->addTextEditor ("name", index < (int) tracks.size() ? tracks[(size_t) index].name : juce::String());
        w->addButton (TR ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (TR ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, index] (int result)
        {
            if (result != 1) return;
            auto ts = engine.tracks();
            Track tr = index < (int) ts.size() ? ts[(size_t) index] : Track {};
            tr.name = w->getTextEditorContents ("name").trim().substring (0, 40);
            engine.setTrack (index, tr);
            repaint();
        }), true);
    }

    void Lanes::showTrackMenu (int r)
    {
        const auto row = rows[(size_t) r];
        const int i = row.first;
        auto ts = engine.tracks();
        Track tr = i < (int) ts.size() ? ts[(size_t) i] : Track {};

        juce::PopupMenu m;
        m.addSectionHeader (TRF ("Input {0}", i + 1) + (row.count == 2 ? " + " + juce::String (i + 2) : juce::String()));
        m.addItem (TR ("Rename …"), [this, i] { renameTrack (i); });
        const auto br = engine.br41nrodDevices();
        if (! br.isEmpty())
        {
            juce::PopupMenu sub;
            for (auto& n : br)
                sub.addItem (n, [this, i, n]
                {
                    auto ts2 = engine.tracks();
                    Track t2 = i < (int) ts2.size() ? ts2[(size_t) i] : Track {};
                    t2.name = n;
                    engine.setTrack (i, t2);
                });
            m.addSubMenu (TR ("Name from BR41NROD"), sub);
        }
        m.addSeparator();
        m.addItem (TR ("Stereo: together with the next input"), i + 1 < last.channels, tr.stereoWithNext, [this, i, tr]
        {
            auto t2 = tr;
            t2.stereoWithNext = ! t2.stereoWithNext;
            engine.setTrack (i, t2);
        });
        m.addItem (TR ("Do not save this input"), true, tr.skip, [this, i, tr]
        {
            auto t2 = tr;
            t2.skip = ! t2.skip;
            engine.setTrack (i, t2);
        });
        showMenu (m, *this, juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (row.area.withX (0.0f).withWidth (nameW).toNearestInt())));
    }
}
