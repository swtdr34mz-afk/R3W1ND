#include "MainComponent.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "Lang.h"

#include <cmath>

namespace swtd::r3w1nd
{
    namespace
    {
        constexpr float topH = 214.0f, frontH = 206.0f;

        juce::String hms (double seconds)
        {
            const int s = (int) juce::jmax (0.0, seconds);
            return juce::String (s / 3600).paddedLeft ('0', 2) + ":" + juce::String ((s / 60) % 60).paddedLeft ('0', 2) + ":"
                 + juce::String (s % 60).paddedLeft ('0', 2);
        }
    }

    // ---------------------------------------------------------------------------------------

    RescueNote::RescueNote (Engine& e) : engine (e)
    {
        saveIt.setTexts (TR ("Save it"));
        discard.setTexts (TR ("Throw away"));
        saveIt.setRed (true);
        saveIt.onClick = [this] { engine.savePrevious(); refresh(); };
        discard.onClick = [this]
        {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, TR ("Throw the old tape away?"),
                TR ("The recording of the last session is deleted for good."), TR ("Throw away"), TR ("Keep it"), this,
                juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1) { engine.discardPrevious(); refresh(); } }));
        };
        addAndMakeVisible (saveIt);
        addAndMakeVisible (discard);
        refresh();
    }

    void RescueNote::refresh()
    {
        const bool show = engine.hasPrevious() && ! (engine.isSaving() && engine.takes().empty());
        setVisible (engine.hasPrevious());
        if (! show) return;
        const auto& p = engine.previousInfo();
        const auto t0 = juce::Time (p.unixMsOf (p.oldestFrame())), t1 = juce::Time (p.unixMsOf (p.totalFrames));
        const int mins = juce::jmax (1, (int) std::round (p.heldSeconds() / 60.0));
        text = TR ("The tape of the last session is still here") + ":\n"
             + t0.formatted ("%d.%m. %H:%M") + juce::String::fromUTF8 (" – ") + t1.formatted ("%H:%M") + juce::String::fromUTF8 (" · ") + TRN (mins, "{0} minute", "{0} minutes")
             + juce::String::fromUTF8 (" · ") + TRN (p.channels, "{0} input", "{0} inputs");
        saveIt.setEnabled (! engine.isSaving());
        repaint();
    }

    void RescueNote::resized()
    {
        auto r = getLocalBounds().reduced (18, 14);
        auto keys = r.removeFromBottom (40);
        saveIt.setBounds (keys.removeFromLeft (150));
        keys.removeFromLeft (10);
        discard.setBounds (keys.removeFromLeft (130));
    }

    void RescueNote::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (6.0f);
        juce::Graphics::ScopedSaveState s (g);
        g.setColour (juce::Colour (0x80000000));
        g.fillRect (r.translated (2.5f, 4.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff1e9d4), 0, r.getY(), juce::Colour (0xffe0d4b6), 0, r.getBottom(), false));
        g.fillRect (r);
        for (float y = r.getY() + 30; y < r.getBottom() - 50; y += 17.0f)   // ruled lines
        {
            g.setColour (juce::Colour (0x22305a8c));
            g.drawHorizontalLine ((int) y, r.getX() + 8, r.getRight() - 8);
        }
        g.setColour (juce::Colour (0xffa6221b));
        g.setFont (Fonts::get().s (15.0f));
        g.drawText (upper (TR ("Old tape found")), r.reduced (14.0f, 8.0f).withHeight (20.0f), juce::Justification::centredLeft);
        g.setColour (col::ink);
        g.setFont (Fonts::get().m (13.0f));
        g.drawFittedText (text, r.reduced (14.0f, 0.0f).withTrimmedTop (30.0f).withHeight (40.0f).toNearestInt(), juce::Justification::topLeft, 3);
        // Masking tape holding the note.
        maskingTape (g, { r.getX() - 10.0f, r.getY() - 4.0f, 48.0f, 14.0f }, {}, 3, false);
        maskingTape (g, { r.getRight() - 40.0f, r.getY() - 6.0f, 50.0f, 14.0f }, {}, 8, false);
    }

    // ---------------------------------------------------------------------------------------

    MainComponent::MainComponent (Engine& e) : engine (e)
    {
        setOpaque (true);
        setWantsKeyboardFocus (true);
        addAndMakeVisible (lanes);
        addAndMakeVisible (front);
        addChildComponent (rescue);
        tooltips.setLookAndFeel (&dialogLook);

        front.onInterface = [this] { showInterfaceDialog(); };
        front.onLanguage = [this] { chooseLanguage(); };

        engine.onNotice = [this] (const juce::String& s) { front.setStatus (s, true); };
        engine.onSaveTriggered = [this] { front.save(); };
        engine.onTakeSaved = [this] (const Take& t)
        {
            juce::String s = TR ("TAKE") + " " + juce::String (t.number).paddedLeft ('0', 2) + juce::String::fromUTF8 (" · ")
                           + TRN (t.files.size(), "{0} file", "{0} files");
            if (! t.silent.isEmpty()) s += juce::String::fromUTF8 (" · ") + TRN (t.silent.size(), "{0} silent input left out", "{0} silent inputs left out");
            if (t.midiFiles > 0) s += juce::String::fromUTF8 (" · ") + TRN (t.midiFiles, "{0} MIDI file", "{0} MIDI files");
            s += juce::String::fromUTF8 (" → ") + t.folder.getFullPathName();
            front.setStatus (s);
            rescue.refresh();
        };

        startTimerHz (30);
    }

    MainComponent::~MainComponent()
    {
        engine.onNotice = nullptr;
        engine.onSaveTriggered = nullptr;
        engine.onTakeSaved = nullptr;
        tooltips.setLookAndFeel (nullptr);
    }

    void MainComponent::resized()
    {
        auto b = getLocalBounds();
        topArea = b.removeFromTop ((int) topH).toFloat();
        front.setBounds (b.removeFromBottom ((int) frontH));
        lanes.setBounds (b);
        rescue.setBounds (lanes.getX() + 214, lanes.getY() + 36, 470, 132);
        const float scale = juce::jmax (1.0f, (float) juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->scale);
        deckTop = makeDeck (getWidth(), (int) topH, scale, 23);
    }

    void MainComponent::paint (juce::Graphics& g)
    {
        paintDeckTop (g, topArea);
    }

    void MainComponent::paintDeckTop (juce::Graphics& g, juce::Rectangle<float> a)
    {
        g.drawImage (deckTop, a);
        const auto v = engine.view();
        const double held = v.sampleRate > 0 ? (double) juce::jmin (v.total, v.shownFrames) / v.sampleRate : 0.0;
        const float fill = v.shownFrames > 0 ? (float) juce::jmin (1.0, (double) v.total / (double) v.shownFrames) : 0.0f;

        const float R = juce::jmin (94.0f, a.getHeight() * 0.44f);
        const juce::Point<float> lc (a.getX() + 34.0f + R, a.getCentreY() - 2.0f), rc (a.getRight() - 34.0f - R, a.getCentreY() - 2.0f);
        const float lPack = 0.95f - 0.75f * fill, rPack = 0.18f + 0.75f * fill;
        const float hub = R * 0.24f;
        const float lr = hub + (R * 0.93f - hub) * lPack, rr = hub + (R * 0.93f - hub) * rPack;

        // Tape path: from the supply reel round a guide roller down to the tape, and back up to the take-up reel.
        const juce::Point<float> lRoll (lc.x + R + 34.0f, a.getBottom() - 18.0f), rRoll (rc.x - R - 34.0f, a.getBottom() - 18.0f);
        auto tapeLine = [&g] (juce::Point<float> p0, juce::Point<float> p1)
        {
            g.setColour (juce::Colour (0x60000000));
            g.drawLine ({ p0.translated (2, 3), p1.translated (2, 3) }, 4.0f);
            g.setColour (col::oxide.brighter (0.15f));
            g.drawLine ({ p0, p1 }, 3.4f);
            g.setColour (juce::Colour (0x30ffffff));
            g.drawLine ({ p0.translated (0, -1), p1.translated (0, -1) }, 0.7f);
        };
        tapeLine ({ lc.x, lc.y + lr }, { lRoll.x, lRoll.y + 7.0f });
        tapeLine ({ lRoll.x + 7.0f, lRoll.y }, { lRoll.x + 7.0f, a.getBottom() + 2.0f });
        tapeLine ({ rc.x, rc.y + rr }, { rRoll.x, rRoll.y + 7.0f });
        tapeLine ({ rRoll.x - 7.0f, rRoll.y }, { rRoll.x - 7.0f, a.getBottom() + 2.0f });
        for (auto p : { lRoll, rRoll })
        {
            juce::ColourGradient cg (juce::Colour (0xffe6e3dc), p.x - 7, p.y - 7, juce::Colour (0xff5a5853), p.x + 7, p.y + 7, false);
            g.setGradientFill (cg);
            g.fillEllipse (p.x - 7, p.y - 7, 14, 14);
            g.setColour (juce::Colour (0xff222120));
            g.fillEllipse (p.x - 2, p.y - 2, 4, 4);
        }

        drawReel (g, lc, R, leftAngle, lPack, 1);
        drawReel (g, rc, R, rightAngle, rPack, 2);

        // Centre: the name plate, the counter, the REC lamp.
        const float cx = a.getCentreX();
        auto plate = juce::Rectangle<float> (cx - 190.0f, a.getY() + 22.0f, 380.0f, 74.0f);
        {
            juce::ColourGradient pg (juce::Colour (0xffcfccc4), 0, plate.getY(), juce::Colour (0xff8f8c85), 0, plate.getBottom(), false);
            g.setColour (juce::Colour (0x90000000));
            g.fillRoundedRectangle (plate.translated (2, 3), 4.0f);
            g.setGradientFill (pg);
            g.fillRoundedRectangle (plate, 4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawHorizontalLine ((int) plate.getY() + 1, plate.getX() + 4, plate.getRight() - 4);
            for (float y = plate.getY() + 3; y < plate.getBottom() - 2; y += 1.5f)   // brushing
            {
                g.setColour (juce::Colours::black.withAlpha (0.02f + 0.03f * (jit ((int) (y * 10)) + 0.5f)));
                g.drawHorizontalLine ((int) y, plate.getX() + 2, plate.getRight() - 2);
            }
            drawScrew (g, { plate.getX() + 10, plate.getCentreY() }, 3.6f, 11);
            drawScrew (g, { plate.getRight() - 10, plate.getCentreY() }, 3.6f, 12);
            engraved (g, "R3W1ND", plate.withTrimmedBottom (22.0f).withTrimmedTop (4.0f), 40.0f, juce::Justification::centred, true);
            engraved (g, TR ("Loop recorder") + juce::String::fromUTF8 ("  ·  SWTD AUDIO"), plate.withTrimmedTop (50.0f).withTrimmedBottom (6.0f), 10.5f);
        }

        auto row = juce::Rectangle<float> (cx - 190.0f, plate.getBottom() + 18.0f, 380.0f, 44.0f);
        // REC lamp
        auto recArea = row.removeFromLeft (70.0f);
        drawLamp (g, { recArea.getCentreX(), recArea.getY() + 14.0f }, 7.5f, col::red, recLamp);
        printed (g, "REC", recArea.withTrimmedTop (28.0f), 10.0f, col::cream.withAlpha (0.7f), juce::Justification::centred);
        row.removeFromLeft (10.0f);
        // Counter: how much is on the tape right now.
        auto counter = row.removeFromLeft (200.0f);
        drawCounter (g, counter.withHeight (34.0f), hms (held));
        printed (g, TR ("On tape"), counter.withTrimmedTop (36.0f).withHeight (14.0f), 9.5f, col::cream.withAlpha (0.55f), juce::Justification::centred);
        row.removeFromLeft (10.0f);
        // Takes saved this session.
        auto takesArea = row;
        drawCounter (g, takesArea.withHeight (34.0f), juce::String ((int) engine.takes().size()).paddedLeft ('0', 2));
        printed (g, TR ("Takes"), takesArea.withTrimmedTop (36.0f).withHeight (14.0f), 9.5f, col::cream.withAlpha (0.55f), juce::Justification::centred);

        // Two meters between the reels and the plate: the loudest input, and how full the disk is.
        {
            const float gapL = lc.x + R, gapR = plate.getX();
            auto m1 = juce::Rectangle<float> (152.0f, 96.0f).withCentre ({ (gapL + gapR) * 0.5f + 6.0f, a.getY() + 72.0f });
            static const std::vector<std::pair<float, juce::String>> vuMarks = []
            {
                std::vector<std::pair<float, juce::String>> m;
                auto p = [] (float vuDb) { const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
                                           return (std::pow (10.0f, vuDb / 20.0f) - lo) / (hi - lo); };
                for (int d : { -20, -10, -7, -5, -3, -1, 0, 1, 2, 3 })
                    m.push_back ({ p ((float) d), d == -20 || d == -10 || d == -5 || d == 0 || d == 3 ? (d > 0 ? "+" : "") + juce::String (d) : juce::String() });
                for (int d : { -15, -2 }) m.push_back ({ p ((float) d), {} });
                return m;
            }();
            const float lo = std::pow (10.0f, -1.0f), hi = std::pow (10.0f, 0.15f);
            drawMeter (g, m1, (std::pow (10.0f, vu / 20.0f) - lo) / (hi - lo), "VU", vuMarks, 0.72f, v.running ? 1.0f : 0.3f);
            printed (g, TR ("Loudest input"), m1.withY (m1.getBottom() + 4.0f).withHeight (13.0f), 9.5f, col::cream.withAlpha (0.55f), juce::Justification::centred);

            const float gapR2 = rc.x - R, gapL2 = plate.getRight();
            auto m2 = juce::Rectangle<float> (152.0f, 96.0f).withCentre ({ (gapL2 + gapR2) * 0.5f - 6.0f, a.getY() + 72.0f });
            static const std::vector<std::pair<float, juce::String>> diskMarks { { 0.0f, "E" }, { 0.25f, {} }, { 0.5f, "1/2" }, { 0.75f, {} }, { 0.9f, {} }, { 1.0f, "F" } };
            drawMeter (g, m2, diskUsed, TR ("Disk"), diskMarks, 0.85f, v.running ? 1.0f : 0.3f);
            printed (g, TR ("Space used"), m2.withY (m2.getBottom() + 4.0f).withHeight (13.0f), 9.5f, col::cream.withAlpha (0.55f), juce::Justification::centred);
        }

        // Printed legend on the deck, left of the right reel: format and tape length.
        if (v.channels > 0)
        {
            const auto info = juce::String (v.channels) + juce::String::fromUTF8 (" TR  ·  ") + juce::String (v.sampleRate / 1000.0, v.sampleRate % 1000 == 0 ? 0 : 1)
                            + juce::String::fromUTF8 (" kHz  ·  24 BIT  ·  ") + juce::String (engine.bufferMinutes()) + " MIN";
            printed (g, info, { cx - 190.0f, a.getBottom() - 26.0f, 380.0f, 14.0f }, 10.0f, col::cream.withAlpha (0.4f), juce::Justification::centred, true);
        }
    }

    void MainComponent::timerCallback()
    {
        ++frame;
        const auto v = engine.view();
        if (v.running)
        {
            // Constant tape speed: a reel turns faster the less tape it holds.
            const float fill = v.shownFrames > 0 ? (float) juce::jmin (1.0, (double) v.total / (double) v.shownFrames) : 0.0f;
            const float lPack = 0.95f - 0.75f * fill, rPack = 0.18f + 0.75f * fill;
            const float speed = 0.06f;
            leftAngle += speed / (0.3f + 0.7f * lPack);
            rightAngle += speed / (0.3f + 0.7f * rPack);
        }
        recLamp = v.running ? (0.82f + 0.18f * (float) std::sin (frame * 0.12)) : recLamp * 0.85f;

        // VU ballistics: about 300 ms to settle. Fed with peaks, so 0 VU sits at -12 dBFS peak.
        {
            float peak = 0.0f;
            for (int c = 0; c < v.channels; ++c) peak = juce::jmax (peak, lanes.level (c));
            vuTarget = peak > 0 ? 20.0f * std::log10 (peak) + 12.0f : -40.0f;   // peaks run hotter than an average-reading VU
            vu += (juce::jlimit (-25.0f, 6.0f, vuTarget) - vu) * 0.16f;
        }
        if (frame % 30 == 1)
        {
            const auto dir = engine.tapeFile().getParentDirectory();
            const auto freeB = (double) dir.getBytesFreeOnVolume(), total = (double) dir.getVolumeTotalSize();
            diskUsed = total > 0 ? (float) (1.0 - freeB / total) : 0.0f;
        }
        lanes.tick();
        front.tick();
        if (frame % 15 == 0) rescue.refresh();
        repaint (topArea.toNearestInt());

       #if R3W1ND_SELFTEST
        // Screenshot mode for checking the look: R3W1ND_SHOT=<png> saves a picture of the window and quits.
        const auto shot = juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT", {});
        if (shot.isNotEmpty())
        {
            ++shotFrames;
            static bool saved = false;
            if (! saved && shotFrames >= 30 && engine.view().total > (uint64_t) engine.view().sampleRate * 60
                && juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT_TAKE", "1") == "1")
            {
                saved = true;
                engine.save (240);
                shotFrames = 30;
            }
            if (shotFrames == 40 && juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT_RESCUE", {}).isNotEmpty()) engine.savePrevious();
            if (shotFrames == 80 && juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT_SEL", {}).isNotEmpty())
            {
                const auto vv = engine.view();
                lanes.select (vv.total - (uint64_t) vv.sampleRate * 540, vv.total - (uint64_t) vv.sampleRate * 380);
            }
            if (shotFrames == 110)
            {
                auto img = createComponentSnapshot (getLocalBounds(), true, 1.0f);
                juce::File f (shot);
                f.deleteFile();
                juce::FileOutputStream out (f);
                juce::PNGImageFormat().writeImageToStream (img, out);
                out.flush();
                juce::JUCEApplication::getInstance()->systemRequestedQuit();
            }
        }
       #endif
    }

    bool MainComponent::keyPressed (const juce::KeyPress& k)
    {
        const auto c = k.getTextCharacter();
        if (k == juce::KeyPress::spaceKey || k == juce::KeyPress::returnKey || c == 's' || c == 'S') { front.save(); return true; }
        if (k == juce::KeyPress::escapeKey) { lanes.clearSelection(); return true; }
        if (c >= '1' && c <= '4') { front.selectRange (c - '1'); return true; }
        return false;
    }

    void MainComponent::showInterfaceDialog()
    {
        auto* sel = new juce::AudioDeviceSelectorComponent (engine.deviceManager(), 1, 256, 0, 0, false, false, false, false);
        sel->setSize (560, 420);
        sel->setLookAndFeel (&dialogLook);
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (sel);
        o.dialogTitle = TR ("Audio interface");
        o.dialogBackgroundColour = juce::Colour (0xff1b1a18);
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.componentToCentreAround = this;
        if (auto* w = o.launchAsync()) w->setLookAndFeel (&dialogLook);
    }

    void MainComponent::chooseLanguage()
    {
        juce::PopupMenu m;
        m.setLookAndFeel (&dialogLook);
        for (auto l : { lang::Language::english, lang::Language::russian })
            m.addItem (lang::nativeName (l), true, lang::get() == l, [this, l]
            {
                if (lang::get() == l) return;
                lang::set (l);
                engine.settingsFile().setValue ("language", lang::code());
                if (onLanguageChanged) juce::MessageManager::callAsync ([cb = onLanguageChanged] { cb(); });
            });
        m.showMenuAsync ({});
    }
}
