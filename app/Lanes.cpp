#include "Lanes.h"
#include "Lang.h"

#include <cmath>

namespace swtd::r3w1nd
{
    namespace
    {
        constexpr float labelW = 176.0f, meterW = 14.0f, headW = 74.0f, rulerH = 26.0f;

        juce::String clockOf (int64_t ms, bool seconds = false)
        {
            return juce::Time (ms).formatted (seconds ? "%H:%M:%S" : "%H:%M");
        }

        juce::String lengthOf (double seconds)
        {
            const int s = (int) std::round (seconds);
            return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
        }
    }

    Lanes::Lanes (Engine& e) : engine (e)
    {
        setOpaque (true);
        levels.assign (64, 0.0f);
    }

    juce::Rectangle<float> Lanes::tapeArea() const
    {
        auto r = getLocalBounds().toFloat().reduced (14.0f, 0.0f).withTrimmedTop (rulerH).withTrimmedBottom (10.0f);
        r.removeFromLeft (labelW + meterW + 10.0f);
        r.removeFromRight (headW);
        return r;
    }

    void Lanes::resized()
    {
        const float scale = juce::jmax (1.0f, (float) juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->scale);
        deckImage = makeDeck (getWidth(), getHeight(), scale, 77);
        const auto t = tapeArea();
        tapeImage = makeTape ((int) t.getWidth() + 40, (int) t.getHeight(), scale, 19);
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
        const float unit = units > 0 ? t.getHeight() / (float) units : 0.0f;
        float y = t.getY();
        for (auto& r : rows)
        {
            r.area = { t.getX(), y, t.getWidth(), unit * (float) r.count };
            y += r.area.getHeight();
        }
    }

    double Lanes::frameAt (float x, const TapeView& v) const
    {
        const auto t = tapeArea();
        const double start = (double) v.total - (double) v.shownFrames;
        return start + (double) (x - t.getX()) / (double) t.getWidth() * (double) v.shownFrames;
    }

    float Lanes::xOf (double frame, const TapeView& v) const
    {
        const auto t = tapeArea();
        const double start = (double) v.total - (double) v.shownFrames;
        return t.getX() + (float) ((frame - start) / juce::jmax (1.0, (double) v.shownFrames) * (double) t.getWidth());
    }

    int Lanes::rowAt (juce::Point<float> p) const
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            auto a = rows[i].area;
            a.setLeft (14.0f);
            if (a.contains (p)) return (int) i;
        }
        return -1;
    }

    void Lanes::tick()
    {
        auto v = engine.view();
        for (int c = 0; c < v.channels && c < (int) levels.size(); ++c)
        {
            const float m = engine.meter (c);
            levels[(size_t) c] = juce::jmax (m, levels[(size_t) c] * 0.86f);
        }
        headGlow = v.running ? 1.0f : headGlow * 0.9f;
        last = v;
        repaint();
    }

    // ---------------------------------------------------------------------------------------

    void Lanes::paint (juce::Graphics& g)
    {
        g.drawImage (deckImage, getLocalBounds().toFloat());
        const auto v = last;
        layoutRows (v);
        const auto t = tapeArea();
        const auto& f = Fonts::get();

        // --- ruler: clock times printed on the deck above the tape
        if (v.sampleRate > 0 && v.shownFrames > 0)
        {
            const double minutesShown = (double) v.shownFrames / v.sampleRate / 60.0;
            const int step = minutesShown > 40 ? 10 : (minutesShown > 15 ? 5 : (minutesShown > 6 ? 2 : 1));
            const int64_t nowMs = v.unixMsOf (v.total);
            const int64_t firstMs = nowMs - (int64_t) (minutesShown * 60000.0);
            const int64_t stepMs = (int64_t) step * 60000;
            for (int64_t m = (firstMs / stepMs + 1) * stepMs; m < nowMs; m += stepMs)
            {
                const float x = t.getX() + (float) ((double) (m - firstMs) / (double) (nowMs - firstMs)) * t.getWidth();
                if (x < t.getX() + 70.0f || x > t.getRight() - 24.0f) continue;   // room for the length label and the head
                g.setColour (col::cream.withAlpha (0.35f));
                g.drawVerticalLine ((int) x, t.getY() - 7.0f, t.getY() - 1.0f);
                printed (g, clockOf (m), { x - 30, t.getY() - rulerH + 1, 60, 14 }, 11.0f, col::cream.withAlpha (0.62f),
                         juce::Justification::centred, true);
            }
            for (int i = 0; i <= 4 * (int) std::ceil (minutesShown / step); ++i)   // small ticks
            {
                const double back = (double) i * step / 4.0 * 60.0 * v.sampleRate;
                if (back > (double) v.shownFrames) break;
                const float x = xOf ((double) v.total - back, v);
                g.setColour (col::cream.withAlpha (0.18f));
                g.drawVerticalLine ((int) x, t.getY() - 4.0f, t.getY() - 1.0f);
            }
            printed (g, "-" + lengthOf (minutesShown * 60.0), { t.getX(), t.getY() - rulerH + 1, 70, 14 }, 10.5f,
                     col::amber.withAlpha (0.7f), juce::Justification::centredLeft, true);
        }

        // --- the tape
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (t.toNearestInt());
            // The tape moves: the texture scrolls with the frames, so it never looks like a picture.
            const float shift = v.sampleRate > 0 ? (float) std::fmod ((double) v.total / v.sampleRate * 2.0, 40.0) : 0.0f;
            g.drawImage (tapeImage, { t.getX() - shift, t.getY(), t.getWidth() + 40.0f, t.getHeight() });

            // Leader tape before the start of the recording: lighter, matte.
            if (v.total < v.shownFrames)
            {
                const float lx = xOf (0.0, v);   // frame 0: where the recording began
                auto leader = t.withRight (lx);
                g.setColour (juce::Colour (0xffcfc5b0));
                g.fillRect (leader);
                g.setColour (juce::Colour (0x18000000));
                for (float x = leader.getX(); x < leader.getRight(); x += 3.0f) g.drawVerticalLine ((int) x, leader.getY(), leader.getBottom());
                if (leader.getWidth() > 120)
                {
                    juce::Graphics::ScopedSaveState s2 (g);
                    g.setColour (col::ink.withAlpha (0.35f));
                    g.setFont (f.s (14.0f));
                    g.drawText (upper (TR ("Leader")), leader.reduced (10), juce::Justification::centred);
                }
                // The splice: a strip of white splicing tape across the join.
                g.setColour (juce::Colour (0xccf2f0ea));
                g.fillRect (juce::Rectangle<float> (lx - 5.0f, t.getY(), 10.0f, t.getHeight()));
                g.setColour (juce::Colour (0x30000000));
                g.drawRect (juce::Rectangle<float> (lx - 5.0f, t.getY(), 10.0f, t.getHeight()), 0.6f);
            }

            const juce::ScopedReadLock rl (engine.overviewLock());
            const auto& ov = engine.overview();
            const int px = (int) t.getWidth();
            const uint32_t bf = ov.framesPerBlock();
            const auto tracks = engine.tracks();

            for (size_t ri = 0; ri < rows.size(); ++ri)
            {
                const auto& row = rows[ri];
                const auto a = row.area;
                const bool skip = row.first < (int) tracks.size() && tracks[(size_t) row.first].skip;

                // Track separators: the guard bands between tracks.
                g.setColour (juce::Colour (0x40000000));
                g.drawHorizontalLine ((int) a.getBottom() - 1, a.getX(), a.getRight());
                g.setColour (juce::Colour (0x12ffffff));
                g.drawHorizontalLine ((int) a.getBottom(), a.getX(), a.getRight());

                if (v.shownFrames == 0 || ov.numChannels() != v.channels) continue;
                for (int k = 0; k < row.count; ++k)
                {
                    const int c = row.first + k;
                    const float laneH = a.getHeight() / (float) row.count;
                    const float cy = a.getY() + laneH * ((float) k + 0.5f);
                    const float halfMax = laneH * 0.44f;
                    const auto printCol = skip ? col::print.withAlpha (0.18f) : col::print.withAlpha (0.72f);
                    for (int x = 0; x < px; ++x)
                    {
                        const double f0 = frameAt (t.getX() + (float) x, v), f1 = frameAt (t.getX() + (float) x + 1.0f, v);
                        if (f1 <= (double) v.oldest || f0 < 0) continue;
                        const auto b0 = (uint64_t) juce::jmax (0.0, f0) / bf, b1 = juce::jmax (b0 + 1, (uint64_t) juce::jmax (0.0, f1) / bf);
                        float lv = 0.0f;
                        for (auto b = b0; b < b1; ++b) lv = juce::jmax (lv, ov.level (c, b));
                        // lv is 0..1 over -72..0 dB; the lane shows -48..0 dB, a little curved so loud and soft differ.
                        const float shown = (lv - 1.0f / 3.0f) * 1.5f;
                        if (shown <= 0.0f) continue;
                        const float hgt = juce::jmax (0.6f, std::pow (shown, 1.6f) * halfMax);
                        const bool hot = lv > 0.986f;   // above about -1 dBFS
                        // The print is never perfectly even: a touch of grain per column.
                        g.setColour (hot && ! skip ? col::red.withAlpha (0.9f)
                                                   : printCol.withMultipliedAlpha (0.82f + 0.18f * (jit (x * 13 + c) + 0.5f)));
                        g.fillRect (t.getX() + (float) x, cy - hgt, 1.0f, hgt * 2.0f);
                        if (hgt > 3.0f && ! hot)   // a brighter core: where the signal sits most of the time
                        {
                            g.setColour (col::print.brighter (0.25f).withAlpha (skip ? 0.1f : 0.35f));
                            g.fillRect (t.getX() + (float) x, cy - hgt * 0.45f, 1.0f, hgt * 0.9f);
                        }
                    }
                    // A faint centre line, like the magnetised trace you could imagine on the oxide.
                    g.setColour (col::print.withAlpha (0.06f));
                    g.drawHorizontalLine ((int) cy, a.getX(), a.getRight());
                }
            }

            // Saved takes: white china-marker lines at start and end, the take number written on the tape.
            for (const auto& take : engine.takes())
            {
                if (take.fromPreviousSession || take.end == 0) continue;
                const float x0 = xOf ((double) take.first, v), x1 = xOf ((double) take.end, v);
                if (x1 < t.getX() - 2) continue;
                g.setColour (col::grease.withAlpha (0.06f));
                g.fillRect (juce::Rectangle<float> (x0, t.getY(), x1 - x0, t.getHeight()));
                greaseLine (g, x0, t.getY() + 2, t.getBottom() - 2, take.number * 7);
                greaseLine (g, x1, t.getY() + 2, t.getBottom() - 2, take.number * 7 + 3, 0.7f);
                juce::Graphics::ScopedSaveState s3 (g);
                g.addTransform (juce::AffineTransform::rotation (-0.04f + jit (take.number) * 0.04f, x0 + 6, t.getY() + 14));
                g.setColour (col::grease.withAlpha (0.85f));
                g.setFont (f.s (15.0f).withExtraKerningFactor (0.04f));
                g.drawText (TR ("TAKE") + " " + juce::String (take.number), juce::Rectangle<float> (x0 + 7, t.getY() + 4, 120, 18),
                            juce::Justification::centredLeft);
            }

            // Selection: a stretch marked with yellow grease pencil.
            if (hasSelection())
            {
                const float x0 = juce::jmax (t.getX(), xOf ((double) selFirst, v)), x1 = juce::jmin (t.getRight(), xOf ((double) selEnd, v));
                g.setColour (juce::Colour (0x26f2d14b));
                g.fillRect (juce::Rectangle<float> (x0, t.getY(), x1 - x0, t.getHeight()));
                g.setColour (juce::Colour (0xddf2d14b));
                g.drawVerticalLine ((int) x0, t.getY(), t.getBottom());
                g.drawVerticalLine ((int) x1, t.getY(), t.getBottom());
                const auto txt = lengthOf ((double) (selEnd - selFirst) / juce::jmax (1, v.sampleRate)) + "  " + clockOf (v.unixMsOf (selFirst), true)
                               + juce::String::fromUTF8 (" – ") + clockOf (v.unixMsOf (selEnd), true);
                auto tag = juce::Rectangle<float> ((x0 + x1) * 0.5f - 95.0f, t.getBottom() - 24.0f, 190.0f, 18.0f);
                g.setColour (juce::Colour (0xe6f2d14b));
                g.fillRoundedRectangle (tag, 2.0f);
                g.setColour (col::ink);
                g.setFont (f.m (12.0f));
                g.drawText (txt, tag, juce::Justification::centred);
            }

            // The tape bends round the head: darker towards the right edge.
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, t.getRight() - 40, 0, juce::Colour (0x70000000), t.getRight(), 0, false));
            g.fillRect (t.withLeft (t.getRight() - 40));
        }
        // Shadow of the tape on the deck.
        g.setColour (juce::Colour (0x50000000));
        g.fillRect (t.withY (t.getBottom()).withHeight (3.0f));

        // --- labels on masking tape and meters
        const auto names = engine.inputNames();
        const auto tracks = engine.tracks();
        for (size_t ri = 0; ri < rows.size(); ++ri)
        {
            const auto& row = rows[ri];
            const auto a = row.area;
            const bool skip = row.first < (int) tracks.size() && tracks[(size_t) row.first].skip;
            auto lab = juce::Rectangle<float> (14.0f, a.getY(), labelW, a.getHeight());

            // Input number printed on the deck.
            const auto num = juce::String (row.first + 1).paddedLeft ('0', 2) + (row.count == 2 ? "/" + juce::String (row.first + 2).paddedLeft ('0', 2) : "");
            printed (g, num, lab.removeFromLeft (row.count == 2 ? 46.0f : 26.0f), 11.0f, col::cream.withAlpha (0.55f), juce::Justification::centredLeft, true);

            const float th = juce::jlimit (12.0f, 26.0f, a.getHeight() - 6.0f);
            auto tapeLab = juce::Rectangle<float> (lab.getX(), a.getCentreY() - th * 0.5f, lab.getWidth() - 4.0f, th);
            auto name = engine.trackName (row.first);
            if (row.count == 2) name += "  " + TR ("L/R");
            if (skip) name = TR ("off") + juce::String::fromUTF8 (" – ") + name;
            maskingTape (g, tapeLab, name, row.first * 31 + 5, skip);
            if ((int) ri == hoverRow)
            {
                g.setColour (col::amber.withAlpha (0.5f));
                g.fillEllipse (lab.getRight() - 1.0f, a.getCentreY() - 1.5f, 3.0f, 3.0f);
            }

            // LED ladder meter between label and tape.
            auto m = juce::Rectangle<float> (14.0f + labelW + 2.0f, a.getY() + 2.0f, meterW - 4.0f, a.getHeight() - 4.0f);
            for (int k = 0; k < row.count; ++k)
            {
                const int c = row.first + k;
                const float lv = c < (int) levels.size() ? levels[(size_t) c] : 0.0f;
                const float db = lv > 0 ? 20.0f * std::log10 (lv) : -100.0f;
                const auto col1 = m.withWidth (m.getWidth() / (float) row.count).translated (m.getWidth() / (float) row.count * (float) k, 0.0f).reduced (0.5f, 0.0f);
                const int seg = juce::jlimit (3, 12, (int) (col1.getHeight() / 3.0f));
                for (int s = 0; s < seg; ++s)
                {
                    const float segDb = -48.0f + 48.0f * (float) (s + 1) / (float) seg;
                    const bool on = db >= segDb - 48.0f / (float) seg;
                    const auto c2 = s == seg - 1 ? col::red : (s >= seg - 3 ? col::amber : col::green);
                    const float h = col1.getHeight() / (float) seg;
                    g.setColour (on ? c2 : c2.withAlpha (0.08f));
                    g.fillRect (col1.getX(), col1.getBottom() - h * (float) (s + 1) + 0.5f, col1.getWidth(), h - 1.0f);
                }
            }
        }

        // --- the head block on the right
        {
            auto h = juce::Rectangle<float> (t.getRight(), t.getY() - 12.0f, headW - 4.0f, t.getHeight() + 24.0f);
            g.setColour (juce::Colour (0x80000000));
            g.fillRoundedRectangle (h.translated (3, 4), 5.0f);
            juce::ColourGradient chrome (juce::Colour (0xff8a8781), h.getX(), 0, juce::Colour (0xff3e3c39), h.getRight(), 0, false);
            chrome.addColour (0.25, juce::Colour (0xffe8e5de));
            chrome.addColour (0.42, juce::Colour (0xffa9a69f));
            chrome.addColour (0.7, juce::Colour (0xff6a6762));
            g.setGradientFill (chrome);
            g.fillRoundedRectangle (h, 5.0f);
            g.setColour (juce::Colour (0xff1a1918));
            g.drawRoundedRectangle (h, 5.0f, 1.0f);
            // Head gap: a thin dark line where the tape touches.
            g.setColour (juce::Colour (0xff141312));
            g.fillRect (h.getX() + 4.0f, t.getY(), 3.0f, t.getHeight());
            g.setColour (juce::Colour (0x60ffffff));
            g.drawVerticalLine ((int) h.getX() + 8, t.getY(), t.getBottom());
            drawLamp (g, { h.getCentreX() + 4, h.getY() + 22 }, 6.0f, col::red, headGlow);
            juce::Graphics::ScopedSaveState s (g);
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, h.getCentreX() + 4, h.getCentreY() + 8));
            engraved (g, TR ("REC head") + juce::String::fromUTF8 (" · ") + TR ("now"), juce::Rectangle<float> (h.getCentreX() + 4 - 110, h.getCentreY() + 8 - 10, 220, 20), 12.0f);
        }

        // Nothing to show yet.
        if (v.channels == 0)
        {
            g.setColour (col::cream.withAlpha (0.6f));
            g.setFont (f.s (16.0f));
            g.drawFittedText (upper (engine.deviceProblem().isNotEmpty() ? engine.deviceProblem() : TR ("Waiting for the interface …")),
                              t.reduced (30).toNearestInt(), juce::Justification::centred, 3);
        }
    }

    // ---------------------------------------------------------------------------------------
    // Mouse

    void Lanes::mouseMove (const juce::MouseEvent& e)
    {
        const int r = e.position.x < tapeArea().getX() ? rowAt (e.position) : -1;
        if (r != hoverRow) { hoverRow = r; repaint(); }
        setMouseCursor (r >= 0 ? juce::MouseCursor::PointingHandCursor
                               : (tapeArea().contains (e.position) ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor));
    }

    void Lanes::mouseDown (const juce::MouseEvent& e)
    {
        const auto t = tapeArea();
        if (e.position.x < t.getX() || e.mods.isPopupMenu())
        {
            const int r = rowAt (e.position);
            if (r >= 0) showTrackMenu (r);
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
        if (hi - lo > last.sampleRate * 0.5)
        {
            selFirst = (uint64_t) lo;
            selEnd = (uint64_t) hi;
        }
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
        if (e.position.x < tapeArea().getX())
            if (const int r = rowAt (e.position); r >= 0) renameTrack (rows[(size_t) r].first);
    }

    void Lanes::renameTrack (int index)
    {
        auto* w = new juce::AlertWindow (TR ("Name of the input"), TRF ("Input {0}: which instrument is plugged in?", index + 1),
                                         juce::MessageBoxIconType::NoIcon, this);
        w->setLookAndFeel (&dialogLook);
        auto tracks = engine.tracks();
        const auto current = index < (int) tracks.size() ? tracks[(size_t) index].name : juce::String();
        w->addTextEditor ("name", current);
        w->addButton (TR ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (TR ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, index] (int result)
        {
            if (result == 1)
            {
                auto ts = engine.tracks();
                Track tr = index < (int) ts.size() ? ts[(size_t) index] : Track {};
                tr.name = w->getTextEditorContents ("name").trim().substring (0, 40);
                engine.setTrack (index, tr);
                repaint();
            }
        }), true);
    }

    void Lanes::showTrackMenu (int r)
    {
        const auto row = rows[(size_t) r];
        const int i = row.first;
        auto ts = engine.tracks();
        Track tr = i < (int) ts.size() ? ts[(size_t) i] : Track {};

        juce::PopupMenu m;
        m.setLookAndFeel (&dialogLook);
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
                    repaint();
                });
            m.addSubMenu (TR ("Name from BR41NROD"), sub);
        }
        m.addSeparator();
        m.addItem (TR ("Stereo: together with the next input"), i + 1 < last.channels, tr.stereoWithNext, [this, i, tr]
        {
            auto t2 = tr;
            t2.stereoWithNext = ! t2.stereoWithNext;
            engine.setTrack (i, t2);
            repaint();
        });
        m.addItem (TR ("Do not save this input"), true, tr.skip, [this, i, tr]
        {
            auto t2 = tr;
            t2.skip = ! t2.skip;
            engine.setTrack (i, t2);
            repaint();
        });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (row.area.withX (14.0f).withWidth (labelW).toNearestInt())));
    }
}
