#include "MainComponent.h"
#include "Lang.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>

namespace swtd::r3w1nd
{
    namespace
    {
        const juce::String dot = juce::String::fromUTF8 (" · ");
        const juce::String dash = juce::String::fromUTF8 (" – ");

        juce::String mmss (double seconds)
        {
            const int s = (int) std::round (juce::jmax (0.0, seconds));
            return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
        }

        juce::String hms (double seconds)
        {
            const int s = (int) juce::jmax (0.0, seconds);
            return juce::String (s / 3600).paddedLeft ('0', 2) + ":" + juce::String ((s / 60) % 60).paddedLeft ('0', 2) + ":"
                 + juce::String (s % 60).paddedLeft ('0', 2);
        }

        juce::String gb (juce::int64 bytes)
        {
            return bytes >= ((juce::int64) 10 << 30) ? juce::String ((int) (bytes >> 30)) + " GB"
                                                     : juce::String ((double) bytes / (double) (1 << 30), 1) + " GB";
        }

        juce::String rateText (int sr) { return juce::String (sr / 1000.0, sr % 1000 == 0 ? 0 : 1) + " kHz"; }

        void stylePrimary (juce::TextButton& b)
        {
            b.getProperties().set ("edge", acc::edge.toString());
            b.setColour (juce::TextButton::buttonColourId, acc::well);
            b.setColour (juce::TextButton::textColourOffId, acc::soft);
        }

        // The R3W1ND mark: two small reels joined by tape, drawn in the logo box.
        void drawLogo (juce::Graphics& g, juce::Rectangle<float> logo, float turn)
        {
            g.setColour (inset);
            g.fillRoundedRectangle (logo, 5.0f);
            g.setColour (borderHi);
            g.drawRoundedRectangle (logo.reduced (0.5f), 5.0f, 1.0f);
            const float r = 5.2f;
            const juce::Point<float> a (logo.getX() + 10.0f, logo.getCentreY() - 2.0f), b (logo.getRight() - 10.0f, logo.getCentreY() - 2.0f);
            g.setColour (acc::accent);
            g.drawLine (a.x, a.y + r, b.x, b.y + r, 1.4f);
            for (auto c : { a, b })
            {
                g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.5f);
                for (int i = 0; i < 3; ++i)
                {
                    const float an = turn + (float) i * juce::MathConstants<float>::twoPi / 3.0f;
                    g.drawLine (c.x, c.y, c.x + std::cos (an) * r * 0.75f, c.y + std::sin (an) * r * 0.75f, 1.0f);
                }
            }
        }
    }

    // ---------------------------------------------------------------------------------------
    // Takes list

    int TakesList::rowAt (int y) const
    {
        const int n = juce::jmin ((int) engine.takes().size(), getHeight() / rowH);
        const int i = y / rowH;
        return i >= 0 && i < n ? (int) engine.takes().size() - 1 - i : -1;
    }

    void TakesList::mouseMove (const juce::MouseEvent& e)
    {
        const int h = rowAt (e.y);
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (h != hover) { hover = h; repaint(); }
    }

    void TakesList::mouseUp (const juce::MouseEvent& e)
    {
        const int i = rowAt (e.y);
        if (i >= 0 && i < (int) engine.takes().size())
        {
            const auto f = engine.takes()[(size_t) i].folder;
            if (f.isDirectory()) f.startAsProcess();
        }
    }

    void TakesList::paint (juce::Graphics& g)
    {
        const auto& list = engine.takes();
        auto r = getLocalBounds().toFloat();
        if (list.empty())
        {
            // First steps, until the first take exists.
            const juce::String steps[3] = { TR ("Play. R3W1ND is already recording."),
                                            TR ("When it was good: press SAVE."),
                                            TR ("Your take appears here: one WAV per instrument.") };
            for (int i = 0; i < 3; ++i)
            {
                auto row = r.removeFromTop (juce::jmin (34.0f, r.getHeight() / (float) (3 - i)));
                auto badge = row.removeFromLeft (26.0f).withSizeKeepingCentre (20.0f, 20.0f);
                g.setColour (i == 1 ? acc::well : inset);
                g.fillEllipse (badge);
                g.setColour (i == 1 ? acc::edge : borderHi);
                g.drawEllipse (badge, 1.0f);
                g.setColour (i == 1 ? acc::soft : textMuted);
                g.setFont (fonts::mono (11.5f, true));
                g.drawText (juce::String (i + 1), badge, juce::Justification::centred);
                g.setColour (i == 1 ? text : textMuted);
                g.setFont (fonts::ui (12.5f, i == 1));
                g.drawFittedText (steps[i], row.withTrimmedLeft (6.0f).toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
            }
            return;
        }

        const int n = juce::jmin ((int) list.size(), getHeight() / rowH);
        for (int k = 0; k < n; ++k)
        {
            const int i = (int) list.size() - 1 - k;
            const auto& t = list[(size_t) i];
            auto row = r.removeFromTop ((float) rowH).reduced (0.0f, 2.0f);
            const bool newest = k == 0;
            g.setColour (i == hover ? key : (newest ? acc::well.withAlpha (0.55f) : inset));
            g.fillRoundedRectangle (row, 5.0f);
            g.setColour (newest ? acc::edge : border);
            g.drawRoundedRectangle (row.reduced (0.5f), 5.0f, 1.0f);

            auto c = row.reduced (10.0f, 0.0f);
            g.setColour (newest ? acc::soft : textMuted);
            g.setFont (fonts::mono (15.0f, true));
            g.drawText (juce::String (t.number).paddedLeft ('0', 2), c.removeFromLeft (28.0f), juce::Justification::centredLeft);
            // Folder icon on the right: the row opens the folder.
            auto icon = c.removeFromRight (18.0f).withSizeKeepingCentre (16.0f, 12.0f);
            g.setColour (i == hover ? acc::accent : textOff);
            juce::Path folder;
            folder.addRoundedRectangle (icon.withTrimmedTop (2.0f), 1.5f);
            folder.addRoundedRectangle (icon.withWidth (7.0f).withHeight (4.0f), 1.0f);
            g.strokePath (folder, juce::PathStrokeType (1.1f));

            const int secs = (int) ((t.endMs - t.startMs) / 1000);
            g.setColour (text);
            g.setFont (fonts::ui (12.5f, true));
            g.drawText (juce::Time (t.startMs).formatted ("%H:%M") + dash + juce::Time (t.endMs).formatted ("%H:%M") + "   " + mmss (secs),
                        c.removeFromTop (c.getHeight() * 0.55f), juce::Justification::bottomLeft, true);
            g.setColour (label);
            g.setFont (fonts::ui (11.0f));
            juce::String sub = TRN (t.files.size(), "{0} file", "{0} files");
            if (t.midiFiles > 0) sub += dot + TRN (t.midiFiles, "{0} MIDI file", "{0} MIDI files");
            if (t.fromPreviousSession) sub += dot + TR ("rescued");
            g.drawText (sub, c, juce::Justification::topLeft, true);
        }
    }

    // ---------------------------------------------------------------------------------------
    // Rescue banner

    RescueBanner::RescueBanner (Engine& e) : engine (e)
    {
        saveIt.setButtonText (TR ("Save it"));
        discard.setButtonText (TR ("Throw away"));
        stylePrimary (saveIt);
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

    void RescueBanner::refresh()
    {
        setVisible (engine.hasPrevious());
        if (! engine.hasPrevious()) return;
        const auto& p = engine.previousInfo();
        const auto t0 = juce::Time (p.unixMsOf (p.oldestFrame())), t1 = juce::Time (p.unixMsOf (p.totalFrames));
        const int mins = juce::jmax (1, (int) std::round (p.heldSeconds() / 60.0));
        line1 = TR ("The tape of your last session is still here");
        line2 = t0.formatted ("%d.%m. %H:%M") + dash + t1.formatted ("%H:%M") + dot + TRN (mins, "{0} minute", "{0} minutes")
              + dot + TRN (p.channels, "{0} input", "{0} inputs");
        saveIt.setEnabled (! engine.isSaving());
        repaint();
    }

    void RescueBanner::resized()
    {
        auto r = getLocalBounds().reduced (14, 12);
        discard.setBounds (r.removeFromRight (110));
        r.removeFromRight (8);
        saveIt.setBounds (r.removeFromRight (110));
    }

    void RescueBanner::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (0, 3), 8.0f);
        g.setGradientFill (juce::ColourGradient (acc::well.brighter (0.1f), 0, r.getY(), panel, 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (acc::edge);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
        // A small reel icon.
        auto icon = r.removeFromLeft (52.0f).withSizeKeepingCentre (26.0f, 26.0f);
        g.setColour (acc::accent);
        g.drawEllipse (icon, 1.8f);
        g.fillEllipse (icon.withSizeKeepingCentre (6, 6));
        for (int i = 0; i < 3; ++i)
        {
            const float a = 0.3f + (float) i * juce::MathConstants<float>::twoPi / 3.0f;
            g.fillEllipse (icon.getCentreX() + std::cos (a) * 7.0f - 2.5f, icon.getCentreY() + std::sin (a) * 7.0f - 2.5f, 5.0f, 5.0f);
        }
        r.removeFromRight (250.0f);
        g.setColour (text);
        g.setFont (fonts::ui (14.0f, true));
        g.drawText (line1, r.removeFromTop (r.getHeight() * 0.52f), juce::Justification::bottomLeft, true);
        g.setColour (acc::soft.withAlpha (0.8f));
        g.setFont (fonts::mono (12.0f));
        g.drawText (line2, r.withTrimmedTop (2.0f), juce::Justification::topLeft, true);
    }

    // ---------------------------------------------------------------------------------------
    // Main

    MainComponent::MainComponent (Engine& e)
        : engine (e),
          skipRow (TR ("Leave out silent inputs"), TR ("only what was played ends up in the take")),
          midiRow (TR ("Add BR41NROD MIDI"), TR ("the notes of the same minutes, in the same folder"))
    {
        setLookAndFeel (&look);
        setOpaque (true);
        setWantsKeyboardFocus (true);
        tooltips.setLookAndFeel (&look);

        addAndMakeVisible (lanes);
        addChildComponent (rescue);
        addAndMakeVisible (takes);
        addAndMakeVisible (saveKey);
        addAndMakeVisible (range);
        addAndMakeVisible (length);
        addAndMakeVisible (skipRow);
        addAndMakeVisible (midiRow);
        addAndMakeVisible (learnButton);
        addAndMakeVisible (folderButton);
        addAndMakeVisible (menuButton);
        addAndMakeVisible (kofi);

        setupRemote();
        saveKey.onClick = [this] { save(); };
        saveKey.setTooltip (TR ("Keeps the last minutes of every input as WAV files. Keys: S or space."));

        range.setItems ({ "2:00", "5:00", "10:00", TR ("All") });
        range.setSelected (juce::jlimit (0, 3, engine.settingsFile().getIntValue ("range", 1)));
        range.onChange = [this] (int i) { engine.settingsFile().setValue ("range", i); };
        range.setTooltip (TR ("How much SAVE keeps, counted back from now. Keys 1 to 4."));

        juce::StringArray lens;
        int sel = 1;
        for (int i = 0; i < 4; ++i)
        {
            lens.add (juce::String (lengths[i]) + " " + TR ("min"));
            if (lengths[i] == engine.bufferMinutes()) sel = i;
        }
        length.setItems (lens);
        length.setSelected (sel);
        length.onChange = [this] (int i)
        {
            if (lengths[i] == engine.bufferMinutes()) return;
            engine.setBufferMinutes (lengths[i]);
            setNotice (TRF ("The tape now holds {0} minutes. The old tape waits on the tape until you save or throw it away.", lengths[i]), true);
            rescue.refresh();
        };
        length.setTooltip (TR ("How far back R3W1ND can reach. Longer needs more disk space."));

        skipRow.setOn (engine.skipSilent());
        skipRow.onChange = [this] (bool b) { engine.setSkipSilent (b); };
        midiRow.setOn (engine.withMidi());
        midiRow.onChange = [this] (bool b) { engine.setWithMidi (b); };

        learnButton.setButtonText (TR ("Learn"));
        learnButton.setClickingTogglesState (false);
        learnButton.setTooltip (TR ("Click, then press a pad, key or footswitch: from then on it presses SAVE. Shift-click removes it."));
        learnButton.onClick = [this]
        {
            if (juce::ModifierKeys::currentModifiers.isShiftDown()) { engine.clearTrigger(); setNotice (TR ("MIDI trigger removed.")); return; }
            engine.learnTrigger (! engine.isLearning());
            if (engine.isLearning()) setNotice (TR ("Press the pad, key or footswitch that should SAVE …"), true);
        };

        folderButton.setButtonText (TR ("Open folder"));
        folderButton.setTooltip (TR ("Shift-click: choose another folder for the takes."));
        folderButton.onClick = [this]
        {
            if (juce::ModifierKeys::currentModifiers.isShiftDown())
            {
                chooser = std::make_unique<juce::FileChooser> (TR ("Where should the takes go?"), engine.recordingsFolder());
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                      [this] (const juce::FileChooser& fc)
                                      {
                                          if (fc.getResult() == juce::File()) return;
                                          engine.setRecordingsFolder (fc.getResult());
                                          setNotice (TR ("Takes now go to") + " " + fc.getResult().getFullPathName());
                                      });
                return;
            }
            auto f = engine.recordingsFolder();
            f.createDirectory();
            f.startAsProcess();
        };

        menuButton.setButtonText (TR ("Menu"));
        menuButton.onClick = [this] { showMenu(); };

        for (auto* b : std::initializer_list<juce::Component*> { &learnButton, &folderButton, &menuButton })
        {
            b->setWantsKeyboardFocus (false);
            b->setMouseClickGrabsKeyboardFocus (false);
        }

        engine.onNotice = [this] (const juce::String& s) { setNotice (s, true); };
        engine.onSaveTriggered = [this] { save(); };
        engine.onTakeSaved = [this] (const Take& t)
        {
            juce::String s = TR ("Take") + " " + juce::String (t.number).paddedLeft ('0', 2) + " " + TR ("saved") + dot
                           + TRN (t.files.size(), "{0} file", "{0} files");
            if (! t.silent.isEmpty()) s += dot + TRN (t.silent.size(), "{0} silent input left out", "{0} silent inputs left out");
            if (t.midiFiles > 0) s += dot + TRN (t.midiFiles, "{0} MIDI file", "{0} MIDI files");
            s += juce::String::fromUTF8 ("  →  ") + t.folder.getFullPathName();
            setNotice (s);
            rescue.refresh();
            takes.repaint();
        };

        startTimerHz (30);
    }

    MainComponent::~MainComponent()
    {
        engine.onNotice = nullptr;
        engine.onSaveTriggered = nullptr;
        engine.onTakeSaved = nullptr;
        tooltips.setLookAndFeel (nullptr);
        setLookAndFeel (nullptr);
    }

    void MainComponent::setupRemote()
    {
        using K = swtd::remote::Kind;
        remote.addAction ("save", TR ("Save"), "R3W1ND", [this] { if (! engine.isSaving()) save(); }, K::pad);
        remote.setLitGetter ("save", [this] { return engine.isSaving(); });
        remote.addValue ("range", TR ("How much"), "R3W1ND", K::choice,
                         [this] { return (float) range.getSelected() / 3.0f; },
                         [this] (float v) { range.setSelected (juce::jlimit (0, 3, juce::roundToInt (v * 3.0f)), true); },
                         {}, { "2:00", "5:00", "10:00", TR ("All") });
        remote.setStatusGetter ([this] { return saveLine; });
        phoneButton = remote.makeButton (swtd::colours::text, swtd::colours::key);
        addAndMakeVisible (*phoneButton);
        remote.start();
    }

    double MainComponent::rangeSeconds() const { return ranges[range.getSelected()] * 60.0; }

    void MainComponent::save()
    {
        saveKey.flash();
        if (lanes.hasSelection())
        {
            engine.save (0, lanes.selectionFirst(), lanes.selectionEnd());
            lanes.clearSelection();
        }
        else engine.save (rangeSeconds());
    }

    void MainComponent::setNotice (const juce::String& s, bool important)
    {
        notice = s;
        noticeImportant = important;
        noticeUntil = juce::Time::getMillisecondCounterHiRes() + (important ? 12000.0 : 9000.0);
        repaint (statusArea);
    }

    // ---------------------------------------------------------------------------------------
    // Layout

    void MainComponent::resized()
    {
        auto r = getLocalBounds();
        headerArea = r.removeFromTop (72);
        statusArea = r.removeFromBottom (30);
        r.reduce (16, 14);

        auto right = r.removeFromRight (310);
        r.removeFromRight (14);
        tapeCard = r;

        // Header cells.
        auto h = headerArea.reduced (16, 17);
        menuButton.setBounds (h.removeFromRight (76));
        h.removeFromRight (10);
        if (phoneButton != nullptr) phoneButton->setBounds (h.removeFromRight (90).reduced (0, 3));
        h.removeFromRight (10);
        recBox = h.removeFromRight (132);
        h.removeFromRight (10);
        kofi.setBounds (h.removeFromRight (26).withSizeKeepingCentre (26, 26));   // Ko-fi: in front of REC
        auto boxes = headerArea.withTrimmedLeft (240).withTrimmedRight (240);
        onTapeBox = boxes.removeFromLeft (230);
        inputsBox = boxes.removeFromLeft (190);
        diskBox = boxes.removeFromLeft (190);

        // Right column.
        saveCard = right.removeFromTop (196);
        right.removeFromTop (12);
        reelCard = right.removeFromTop (198);
        right.removeFromTop (12);
        optionsCard = right.removeFromBottom (168);
        right.removeFromBottom (12);
        takesCard = right;

        {
            auto c = saveCard.reduced (16, 0).withTrimmedTop (40).withTrimmedBottom (16);
            saveKey.setBounds (c.removeFromTop (78));
            c.removeFromTop (10);
            howMuchArea = c.removeFromTop (18);
            range.setBounds (c.removeFromTop (34));
        }
        {
            auto c = reelCard.reduced (16, 0).withTrimmedTop (38).withTrimmedBottom (14);
            length.setBounds (c.removeFromBottom (32));
            c.removeFromBottom (8);
            diskArea = c.removeFromBottom (16);
            c.removeFromBottom (6);
            reelsArea = c;
        }
        {
            folderButton.setBounds (takesCard.getRight() - 16 - 104, takesCard.getY() + 10, 104, 24);
            takes.setBounds (takesCard.reduced (16, 0).withTrimmedTop (42).withTrimmedBottom (10));
        }
        {
            auto c = optionsCard.reduced (12, 0).withTrimmedTop (36).withTrimmedBottom (10);
            skipRow.setBounds (c.removeFromTop (40));
            midiRow.setBounds (c.removeFromTop (40));
            c.removeFromTop (4);
            auto trig = c.removeFromTop (34);
            learnButton.setBounds (trig.removeFromRight (86));
            triggerArea = trig.withTrimmedLeft (8);
        }

        auto t = tapeCard.reduced (16, 0).withTrimmedTop (44).withTrimmedBottom (14);
        if (rescue.isVisible() || engine.hasPrevious())
        {
            rescue.setBounds (t.removeFromTop (62));
            t.removeFromTop (12);
        }
        lanes.setBounds (t);
    }

    // ---------------------------------------------------------------------------------------
    // Painting

    void MainComponent::paint (juce::Graphics& g)
    {
        drawBackdrop (g, getLocalBounds().toFloat());
        paintHeader (g);

        const auto v = engine.view();
        const bool noTakes = engine.takes().empty();
        drawCard (g, tapeCard.toFloat(), TR ("Tape") + dot + TR ("every input, always recording"),
                  lanes.hasSelection() ? TR ("Esc clears the selection")
                                       : (noTakes ? TR ("Drag across the tape to save an exact part") : TR ("Mouse wheel: zoom · Shift + wheel: back in time")));
        drawCard (g, saveCard.toFloat(), TR ("Save"), TR ("S or space"));
        drawLabel (g, TR ("How much"), howMuchArea);
        drawCard (g, reelCard.toFloat(), TR ("Tape length"), TRF ("{0} min back", engine.bufferMinutes()));
        drawCard (g, takesCard.toFloat(), TR ("Takes") + dot + (noTakes ? TR ("none yet") : TRN ((int) engine.takes().size(), "{0} this session", "{0} this session")));
        drawCard (g, optionsCard.toFloat(), TR ("Options"));

        // Reels: they turn while recording; the right one fills as the tape fills.
        {
            const float fill = v.shownFrames > 0 ? (float) juce::jmin (1.0, (double) v.total / (double) v.shownFrames) : 0.0f;
            drawReels (g, reelsArea.toFloat(), turnL, turnR, fill, recGlow);
            // Counter between the reels.
            const double held = v.sampleRate > 0 ? (double) juce::jmin (v.total, v.shownFrames) / v.sampleRate : 0.0;
            auto ctr = juce::Rectangle<float> (96.0f, 24.0f).withCentre ({ (float) reelsArea.getCentreX(), (float) reelsArea.getY() + 26.0f });
            g.setColour (inset);
            g.fillRoundedRectangle (ctr, 4.0f);
            g.setColour (border);
            g.drawRoundedRectangle (ctr, 4.0f, 1.0f);
            g.setColour (acc::soft);
            g.setFont (fonts::mono (14.0f, true));
            g.drawText (hms (held), ctr, juce::Justification::centred);
            g.setColour (textOff);
            g.setFont (fonts::label (9.5f));
            g.drawText (upper (TR ("on tape")), ctr.translated (0, 22.0f), juce::Justification::centred);
        }
        // Disk line.
        {
            auto d = diskArea.toFloat();
            const auto txt = TRF ("{0} free", gb (diskFree));
            g.setColour (label);
            g.setFont (fonts::ui (11.5f));
            g.drawText (TR ("Disk"), d.removeFromLeft (40.0f), juce::Justification::centredLeft);
            g.setColour (diskUsed > 0.92f ? warn : textMuted);
            g.drawText (txt, d.removeFromRight (90.0f), juce::Justification::centredRight);
            auto bar = d.reduced (4.0f, 5.5f);
            g.setColour (inset);
            g.fillRoundedRectangle (bar, 2.5f);
            g.setColour (diskUsed > 0.92f ? warn : textOff);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.02f, 1.0f, diskUsed)), 2.5f);
        }
        // MIDI trigger line.
        {
            auto tr = triggerArea.toFloat();
            g.setColour (text);
            g.setFont (fonts::ui (13.5f, true));
            g.drawText (TR ("MIDI save"), tr.removeFromTop (tr.getHeight() * 0.55f), juce::Justification::bottomLeft);
            const auto& trig = engine.trigger();
            g.setColour (engine.isLearning() ? acc::accent : (trig.set ? acc::soft : label));
            g.setFont (fonts::mono (11.5f));
            g.drawText (engine.isLearning() ? TR ("waiting for MIDI …") : (trig.set ? trig.describe() : TR ("footswitch, pad or key")),
                        tr, juce::Justification::topLeft, true);
        }

        // Status line.
        g.setColour (chrome);
        g.fillRect (statusArea);
        g.setColour (border);
        g.fillRect (statusArea.withHeight (1));
        auto s = statusArea.reduced (16, 0);
        g.setColour (textOff);
        g.setFont (fonts::mono (11.0f));
        g.drawText (juce::String ("SWTD AUDIO") + dot + "R3W1ND " + JUCE_APPLICATION_VERSION_STRING, s.removeFromRight (220), juce::Justification::centredRight);
        juce::String msg = notice;
        if (msg.isEmpty())
        {
            if (engine.tapeProblem().isNotEmpty()) msg = engine.tapeProblem();
            else if (v.channels > 0)
                msg = TR ("Recording") + dot + engine.deviceName() + dot + TR ("takes go to") + " " + engine.recordingsFolder().getFullPathName();
            if (engine.dropoutsTotal() > 0) msg += dot + TRN (engine.dropoutsTotal(), "{0} dropout", "{0} dropouts");
        }
        drawLed (g, { (float) s.getX() + 5.0f, (float) s.getCentreY() }, 7.0f, noticeImportant ? acc::accent : good, notice.isNotEmpty() || v.running);
        g.setColour (notice.isNotEmpty() ? (noticeImportant ? acc::soft : text) : textMuted);
        g.setFont (fonts::ui (12.0f));
        g.drawText (msg, s.withTrimmedLeft (18), juce::Justification::centredLeft, true);
    }

    void MainComponent::paintHeader (juce::Graphics& g)
    {
        const auto v = engine.view();
        g.setColour (chrome);
        g.fillRect (headerArea);
        drawGrain (g, headerArea.toFloat(), 0.03f);
        g.setColour (border);
        g.fillRect (headerArea.withTop (headerArea.getBottom() - 1));
        for (auto b : { onTapeBox, inputsBox, diskBox })
            g.fillRect (b.getX(), headerArea.getY() + 12, 1, headerArea.getHeight() - 24);

        // Brand, as in BR41NROD.
        auto brand = headerArea.reduced (20, 0).removeFromLeft (210);
        drawLogo (g, brand.removeFromLeft (32).withSizeKeepingCentre (32, 32).toFloat(), turnL * 0.6f);
        brand.removeFromLeft (12);
        auto topLine = brand.removeFromTop (brand.getHeight() / 2).withTrimmedTop (8);
        drawLabel (g, "SWTD AUDIO", topLine, juce::Justification::bottomLeft, swtd::colours::brand);
        g.setColour (text);
        g.setFont (fonts::ui (19.0f, true).withExtraKerningFactor (0.14f));
        swtd::drawName (g, "R3W1ND", brand.withTrimmedBottom (6));

        const double held = v.sampleRate > 0 ? (double) juce::jmin (v.total, v.shownFrames) / v.sampleRate : 0.0;
        {
            auto b = onTapeBox.reduced (18, 13);
            drawLabel (g, TR ("On tape"), b.removeFromTop (14));
            g.setColour (acc::accent);
            g.setFont (fonts::mono (26.0f));
            g.drawText (mmss (held), b.removeFromLeft (96), juce::Justification::centredLeft);
            g.setColour (label);
            g.setFont (fonts::mono (12.0f));
            g.drawText ("/ " + mmss (engine.bufferMinutes() * 60.0), b.withTrimmedTop (8), juce::Justification::centredLeft);
        }
        {
            auto b = inputsBox.reduced (18, 13);
            drawLabel (g, TR ("Inputs"), b.removeFromTop (14));
            g.setColour (text);
            g.setFont (fonts::mono (14.0f));
            g.drawText (v.channels > 0 ? juce::String (v.channels) + dot + rateText (v.sampleRate) : juce::String::fromUTF8 ("—"), b, juce::Justification::centredLeft, true);
        }
        {
            auto b = diskBox.reduced (18, 13);
            drawLabel (g, TR ("Disk"), b.removeFromTop (14));
            g.setColour (diskUsed > 0.92f ? warn : text);
            g.setFont (fonts::mono (14.0f));
            g.drawText (TRF ("{0} free", gb (diskFree)), b, juce::Justification::centredLeft, true);
        }
        // REC: lit while the tape runs.
        {
            auto b = recBox.toFloat().reduced (0.5f);
            g.setColour (v.running ? dangerWell : key);
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (v.running ? danger.withAlpha (0.6f) : borderHi);
            g.drawRoundedRectangle (b, 4.0f, 1.0f);
            drawLed (g, { b.getX() + 16.0f, b.getCentreY() }, 8.0f, danger, v.running && recGlow > 0.5f);
            g.setColour (v.running ? dangerSoft : textOff);
            g.setFont (fonts::label (12.0f));
            g.drawText (v.running ? "REC" + dot + mmss ((double) v.total / juce::jmax (1, v.sampleRate)) : juce::String ("REC"),
                        b.withTrimmedLeft (28.0f), juce::Justification::centredLeft);
        }
    }

    // ---------------------------------------------------------------------------------------

    void MainComponent::timerCallback()
    {
        ++frame;
        const auto v = engine.view();
        if (v.running)
        {
            // Constant tape speed: a reel turns faster the less tape it holds.
            const float fill = v.shownFrames > 0 ? (float) juce::jmin (1.0, (double) v.total / (double) v.shownFrames) : 0.0f;
            turnL += 0.05f / (0.35f + 0.65f * (0.95f - 0.72f * fill));
            turnR += 0.05f / (0.35f + 0.65f * (0.23f + 0.72f * fill));
            recGlow = 0.75f + 0.25f * (float) std::sin (frame * 0.1);
        }
        else recGlow *= 0.9f;

        if (frame % 30 == 1)
        {
            const auto dir = engine.tapeFile().getParentDirectory();
            diskFree = dir.getBytesFreeOnVolume();
            const auto total = (double) dir.getVolumeTotalSize();
            diskUsed = total > 0 ? (float) (1.0 - (double) diskFree / total) : 0.0f;
        }
        if (noticeUntil > 0 && juce::Time::getMillisecondCounterHiRes() > noticeUntil) { notice.clear(); noticeImportant = false; noticeUntil = 0; }

        // What SAVE will do, written on the key.
        juce::String sub;
        const int ins = v.channels;
        if (engine.isSaving()) sub = TRF ("writing … {0} %", juce::roundToInt (engine.saveProgress() * 100.0f));
        else if (lanes.hasSelection()) sub = TR ("the selection") + dot + mmss ((double) (lanes.selectionEnd() - lanes.selectionFirst()) / juce::jmax (1, v.sampleRate));
        else
        {
            const double held = v.sampleRate > 0 ? (double) juce::jmin (v.total, v.shownFrames) / v.sampleRate : 0.0;
            const double r = rangeSeconds();
            sub = TR ("last") + " " + mmss (r > 0 ? juce::jmin (r, held) : held) + dot + TRN (ins, "{0} input", "{0} inputs");
        }
        saveKey.setLines (upper (TR ("Save")), sub);
        saveLine = sub;
        saveKey.setProgress (engine.isSaving() ? engine.saveProgress() : -1.0f);
        saveKey.tick();
        learnButton.setToggleState (engine.isLearning(), juce::dontSendNotification);

        if (rescue.isVisible() != engine.hasPrevious()) { rescue.refresh(); resized(); }
        lanes.tick();
        if (frame % 15 == 0) takes.repaint();
        repaint (headerArea);
        repaint (reelCard);
        repaint (optionsCard);
        repaint (statusArea);
        repaint (tapeCard.withHeight (44));

        if (isShowing() && ! hasKeyboardFocus (true) && juce::Component::getCurrentlyModalComponent() == nullptr
            && juce::Process::isForegroundProcess())
            grabKeyboardFocus();

       #if R3W1ND_SELFTEST
        // Screenshot mode for checking the look: R3W1ND_SHOT=<png> saves a picture of the window and quits.
        const auto shot = juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT", {});
        if (shot.isNotEmpty())
        {
            ++shotFrames;
            if (! shotSaved && shotFrames >= 30 && v.total > (uint64_t) v.sampleRate * 60
                && juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT_TAKE", "1") == "1")
            {
                shotSaved = true;
                engine.save (240);
                shotFrames = 30;
            }
            if (shotFrames == 40 && juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT_RESCUE", {}).isNotEmpty()) engine.savePrevious();
            if (shotFrames == 45 && ! shotZoomed)
                if (const auto z = juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT_ZOOM", {}).getDoubleValue(); z > 0)
                    { lanes.zoomBy (z / (engine.bufferMinutes() * 60.0)); shotZoomed = true; }
            if (shotFrames == 80 && juce::SystemStats::getEnvironmentVariable ("R3W1ND_SHOT_SEL", {}).isNotEmpty())
                lanes.select (v.total - (uint64_t) v.sampleRate * 540, v.total - (uint64_t) v.sampleRate * 380);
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
        if (k == juce::KeyPress::spaceKey || k == juce::KeyPress::returnKey || c == 's' || c == 'S') { save(); return true; }
        if (k == juce::KeyPress::escapeKey) { lanes.clearSelection(); return true; }
        if (c >= '1' && c <= '4') { range.setSelected (c - '1', true); return true; }
        if (c == '+' || c == '=') { lanes.zoomBy (0.5); return true; }
        if (c == '-' || c == '_') { lanes.zoomBy (2.0); return true; }
        if (c == '0') { lanes.zoomFit(); return true; }
        return false;
    }

    void MainComponent::showMenu()
    {
        juce::PopupMenu m;
        m.addItem (TR ("Audio interface …"), [this] { showInterfaceDialog(); });
        m.addItem (TR ("Open the takes folder"), [this] { auto f = engine.recordingsFolder(); f.createDirectory(); f.startAsProcess(); });
        m.addItem (TR ("Choose the takes folder …"), [this]
        {
            chooser = std::make_unique<juce::FileChooser> (TR ("Where should the takes go?"), engine.recordingsFolder());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult() == juce::File()) return;
                                      engine.setRecordingsFolder (fc.getResult());
                                      setNotice (TR ("Takes now go to") + " " + fc.getResult().getFullPathName());
                                  });
        });
        m.addSeparator();
        juce::PopupMenu langs;
        for (auto l : { lang::Language::english, lang::Language::russian })
            langs.addItem (lang::nativeName (l), true, lang::get() == l, [this, l]
            {
                if (lang::get() == l) return;
                lang::set (l);
                engine.settingsFile().setValue ("language", lang::code());
                if (onLanguageChanged) juce::MessageManager::callAsync ([cb = onLanguageChanged] { cb(); });
            });
        m.addSubMenu (juce::String::fromUTF8 ("Language / Язык"), langs);
        swtd::r3w1nd::showMenu (m, menuButton, juce::PopupMenu::Options().withTargetComponent (menuButton));
    }

    void MainComponent::showInterfaceDialog()
    {
        auto* sel = new juce::AudioDeviceSelectorComponent (engine.deviceManager(), 1, 256, 0, 0, false, false, false, false);
        sel->setSize (560, 420);
        sel->setLookAndFeel (&look);
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (sel);
        o.dialogTitle = TR ("Audio interface");
        o.dialogBackgroundColour = panel;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.componentToCentreAround = this;
        if (auto* w = o.launchAsync()) w->setLookAndFeel (&look);
    }
}
