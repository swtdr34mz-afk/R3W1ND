#include "FrontPanel.h"
#include "Lang.h"

namespace swtd::r3w1nd
{
    namespace
    {
        juce::String mmss (double seconds)
        {
            const int s = (int) std::round (juce::jmax (0.0, seconds));
            return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
        }

        juce::String gb (juce::int64 bytes)
        {
            return bytes >= ((juce::int64) 10 << 30) ? juce::String ((int) (bytes >> 30)) + " GB"
                                                     : juce::String ((double) bytes / (double) (1 << 30), 1) + " GB";
        }
    }

    FrontPanel::FrontPanel (Engine& e, Lanes& l) : engine (e), lanes (l)
    {
        setOpaque (true);
        skipKey.setTexts (TR ("Skip silent"));
        midiKey.setTexts ("+ MIDI", "BR41NROD");
        learnKey.setTexts (TR ("Learn"));
        interfaceKey.setTexts (TR ("Interface"));
        folderKey.setTexts (TR ("Folder"));
        saveKey.setRed (true);
        saveKey.onClick = [this] { save(); };
        addAndMakeVisible (saveKey);

        for (int i = 0; i < 4; ++i)
        {
            auto* k = rangeKeys.add (new TapeKey (ranges[i] == 0 ? TR ("All") : juce::String (ranges[i]), ranges[i] == 0 ? juce::String() : TR ("min")));
            k->setClickingTogglesState (false);
            k->onClick = [this, i] { selectRange (i); };
            addAndMakeVisible (k);

            auto* L = lengthKeys.add (new TapeKey (juce::String (lengths[i]), TR ("min")));
            L->onClick = [this, i]
            {
                if (lengths[i] == engine.bufferMinutes()) return;
                engine.setBufferMinutes (lengths[i]);
                setStatus (TRF ("The tape now holds {0} minutes. The old tape is kept until you save or discard it.", lengths[i]), true);
                updateKeys();
            };
            addAndMakeVisible (L);
        }

        skipKey.onClick = [this] { engine.setSkipSilent (! engine.skipSilent()); updateKeys(); };
        midiKey.onClick = [this] { engine.setWithMidi (! engine.withMidi()); updateKeys(); };
        learnKey.onClick = [this]
        {
            if (juce::ModifierKeys::currentModifiers.isPopupMenu() || juce::ModifierKeys::currentModifiers.isShiftDown())
            {
                engine.clearTrigger();
                setStatus (TR ("MIDI trigger removed."));
            }
            else
            {
                engine.learnTrigger (! engine.isLearning());
                if (engine.isLearning()) setStatus (TR ("Press the pad, key or footswitch that should SAVE …"), true);
            }
            updateKeys();
        };
        interfaceKey.onClick = [this] { if (onInterface) onInterface(); };
        folderKey.onClick = [this]
        {
            if (juce::ModifierKeys::currentModifiers.isShiftDown()) { chooseFolder(); return; }
            auto f = engine.recordingsFolder();
            if (! engine.takes().empty()) f = engine.takes().back().folder;
            f.createDirectory();
            f.startAsProcess();
        };
        langKey.onClick = [this] { if (onLanguage) onLanguage(); };
        for (auto* k : { &skipKey, &midiKey, &learnKey, &interfaceKey, &folderKey, &langKey }) addAndMakeVisible (k);

        saveKey.setTooltip (TR ("Saves the last minutes of every input as WAV files (keys: S or space)"));
        learnKey.setTooltip (TR ("Click, then press a pad, key or footswitch: from then on it presses SAVE. Shift-click removes it."));
        folderKey.setTooltip (TR ("Opens the folder with the takes. Shift-click: choose another folder."));

        const int r = juce::jlimit (0, 3, engine.settingsFile().getIntValue ("range", 3));
        selectRange (r);
    }

    void FrontPanel::selectRange (int i)
    {
        engine.settingsFile().setValue ("range", i);
        for (int k = 0; k < rangeKeys.size(); ++k) rangeKeys[k]->setToggleState (k == i, juce::dontSendNotification);
        updateKeys();
    }

    double FrontPanel::rangeSeconds() const
    {
        for (int k = 0; k < rangeKeys.size(); ++k)
            if (rangeKeys[k]->getToggleState()) return ranges[k] * 60.0;
        return 0.0;
    }

    void FrontPanel::save()
    {
        flash = 1.0f;
        if (lanes.hasSelection())
        {
            engine.save (0, lanes.selectionFirst(), lanes.selectionEnd());
            lanes.clearSelection();
        }
        else engine.save (rangeSeconds());
        if (engine.isSaving()) setStatus (TR ("Saving …"));
    }

    void FrontPanel::chooseFolder()
    {
        chooser = std::make_unique<juce::FileChooser> (TR ("Where should the takes go?"), engine.recordingsFolder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult() != juce::File())
                                  {
                                      engine.setRecordingsFolder (fc.getResult());
                                      setStatus (TR ("Takes now go to") + " " + fc.getResult().getFullPathName());
                                  }
                              });
    }

    void FrontPanel::updateKeys()
    {
        for (int k = 0; k < lengthKeys.size(); ++k) lengthKeys[k]->setToggleState (lengths[k] == engine.bufferMinutes(), juce::dontSendNotification);
        skipKey.setToggleState (engine.skipSilent(), juce::dontSendNotification);
        midiKey.setToggleState (engine.withMidi(), juce::dontSendNotification);
        learnKey.setToggleState (engine.isLearning(), juce::dontSendNotification);
        repaint();
    }

    void FrontPanel::setStatus (const juce::String& text, bool important)
    {
        status = text;
        statusImportant = important;
        statusUntil = juce::Time::getMillisecondCounterHiRes() + (important ? 14000.0 : 8000.0);
        repaint (card.toNearestInt().expanded (4));
    }

    juce::String FrontPanel::defaultStatus() const
    {
        const auto v = engine.view();
        if (engine.tapeProblem().isNotEmpty()) return engine.tapeProblem();
        if (v.channels == 0) return engine.deviceProblem().isNotEmpty() ? engine.deviceProblem() : TR ("No interface yet: press INTERFACE.");
        const auto freeBytes = engine.tapeFile().getParentDirectory().getBytesFreeOnVolume();
        juce::String s = TR ("Recording") + juce::String::fromUTF8 (" · ") + engine.deviceName() + juce::String::fromUTF8 (" · ") + TRN (v.channels, "{0} input", "{0} inputs")
                       + juce::String::fromUTF8 (" · ") + juce::String (v.sampleRate / 1000.0, v.sampleRate % 1000 == 0 ? 0 : 1) + juce::String::fromUTF8 (" kHz · ")
                       + TRF ("{0} free", gb (freeBytes));
        if (engine.dropoutsTotal() > 0) s += juce::String::fromUTF8 (" · ") + TRN (engine.dropoutsTotal(), "{0} dropout", "{0} dropouts");
        return s;
    }

    void FrontPanel::tick()
    {
        flash *= 0.85f;
        blink = (float) (0.5 + 0.5 * std::sin (juce::Time::getMillisecondCounterHiRes() * 0.008));

        const auto v = engine.view();
        juce::String sub;
        if (engine.isSaving()) sub = TRF ("saving {0} %", juce::roundToInt (engine.saveProgress() * 100.0f));
        else if (lanes.hasSelection()) sub = TR ("selection") + " " + mmss ((double) (lanes.selectionEnd() - lanes.selectionFirst()) / juce::jmax (1, v.sampleRate));
        else
        {
            const double held = v.sampleRate > 0 ? (double) juce::jmin (v.total, v.shownFrames) / v.sampleRate : 0.0;
            const double r = rangeSeconds();
            sub = TR ("last") + " " + mmss (r > 0 ? juce::jmin (r, held) : held);
        }
        saveKey.setTexts (TR ("Save"), sub);
        saveKey.setGlow (juce::jmax (flash, engine.isSaving() ? blink : 0.0f));
        learnKey.setGlow (engine.isLearning() ? blink : 0.0f);
        if (learnKey.getToggleState() != engine.isLearning()) updateKeys();

        if (juce::Time::getMillisecondCounterHiRes() > statusUntil && status.isNotEmpty()) { status.clear(); statusImportant = false; }
        repaint (card.toNearestInt().expanded (4));
        repaint (triggerText.toNearestInt().expanded (2));
    }

    // ---------------------------------------------------------------------------------------

    void FrontPanel::resized()
    {
        const float scale = juce::jmax (1.0f, (float) juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->scale);
        metal = makeBrushed (getWidth(), getHeight(), scale, 4141);

        groups.clear();
        auto r = getLocalBounds().toFloat().reduced (26.0f, 16.0f);
        auto bottom = r.removeFromBottom (34.0f);
        r.removeFromBottom (10.0f);

        auto group = [this, &r] (float w, const juce::String& title)
        {
            auto g = r.removeFromLeft (w);
            r.removeFromLeft (22.0f);
            groups.push_back ({ g.removeFromTop (18.0f), title });
            return g;
        };

        auto saveArea = group (176.0f, TR ("Save"));
        saveKey.setBounds (saveArea.toNearestInt());

        auto rangeArea = group (4 * 56.0f, TR ("How much"));
        for (auto* k : rangeKeys) k->setBounds (rangeArea.removeFromLeft (56.0f).withHeight (64.0f).reduced (2.0f, 0.0f).toNearestInt());
        auto lengthArea = group (4 * 56.0f, TR ("Tape length"));
        for (auto* k : lengthKeys) k->setBounds (lengthArea.removeFromLeft (56.0f).withHeight (64.0f).reduced (2.0f, 0.0f).toNearestInt());

        auto opt = group (124.0f, TR ("Options"));
        skipKey.setBounds (opt.removeFromTop (44.0f).reduced (2.0f, 0.0f).toNearestInt());
        opt.removeFromTop (6.0f);
        midiKey.setBounds (opt.removeFromTop (48.0f).reduced (2.0f, 0.0f).toNearestInt());

        auto trig = group (124.0f, TR ("MIDI save"));
        learnKey.setBounds (trig.removeFromTop (44.0f).reduced (2.0f, 0.0f).toNearestInt());
        triggerText = trig.removeFromTop (40.0f);

        auto sys = r;   // what is left on the right
        const float kw = juce::jmin (120.0f, sys.getWidth());
        auto col = sys.removeFromRight (kw);
        groups.push_back ({ col.removeFromTop (18.0f), TR ("Machine") });
        interfaceKey.setBounds (col.removeFromTop (34.0f).reduced (2.0f, 0.0f).toNearestInt());
        col.removeFromTop (4.0f);
        folderKey.setBounds (col.removeFromTop (34.0f).reduced (2.0f, 0.0f).toNearestInt());
        col.removeFromTop (4.0f);
        langKey.setBounds (col.removeFromTop (30.0f).reduced (2.0f, 0.0f).toNearestInt());

        card = bottom;
    }

    void FrontPanel::paint (juce::Graphics& g)
    {
        g.drawImage (metal, getLocalBounds().toFloat());
        const auto b = getLocalBounds().toFloat();

        // The edge where the front plate meets the deck.
        g.setColour (juce::Colour (0xff0a0a0a));
        g.fillRect (b.withHeight (2.0f));
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.fillRect (b.withY (2.0f).withHeight (1.0f));

        drawScrew (g, { 12.0f, 14.0f }, 4.2f, 1);
        drawScrew (g, { b.getRight() - 12.0f, 14.0f }, 4.2f, 2);
        drawScrew (g, { 12.0f, b.getBottom() - 12.0f }, 4.2f, 3);
        drawScrew (g, { b.getRight() - 12.0f, b.getBottom() - 12.0f }, 4.2f, 4);

        for (auto& [r, title] : groups)
        {
            engraved (g, title, r.withTrimmedBottom (4.0f), 11.0f, juce::Justification::centredLeft);
            g.setColour (col::engrave.withAlpha (0.35f));
            const float tw = Fonts::get().s (11.0f).getStringWidthFloat (upper (title)) * 1.1f + 8.0f;
            g.drawHorizontalLine ((int) r.getCentreY() - 1, r.getX() + tw, r.getRight());
            g.setColour (juce::Colours::white.withAlpha (0.3f));
            g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + tw, r.getRight());
        }

        // Trigger description, engraved under LEARN.
        const auto& tr = engine.trigger();
        engraved (g, engine.isLearning() ? TR ("waiting for MIDI …") : (tr.set ? tr.describe() : TR ("no trigger")),
                  triggerText.withHeight (20.0f), 11.0f, juce::Justification::centred, true);
        engraved (g, TR ("footswitch · pad · key"), triggerText.withTrimmedTop (18.0f).withHeight (16.0f), 9.0f, juce::Justification::centred);

        // The log card: a typed strip of paper in a slot.
        {
            auto slot = card;
            g.setColour (juce::Colour (0xff1b1a18));
            g.fillRoundedRectangle (slot, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawHorizontalLine ((int) slot.getBottom(), slot.getX() + 3, slot.getRight() - 3);
            auto paper = slot.reduced (4.0f, 4.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffece2c8), 0, paper.getY(), juce::Colour (0xffd8ccae), 0, paper.getBottom(), false));
            g.fillRect (paper);
            g.setColour (juce::Colour (0x18000000));   // ruled line
            g.drawHorizontalLine ((int) paper.getBottom() - 6, paper.getX() + 6, paper.getRight() - 6);
            const bool showStatus = status.isNotEmpty();
            g.setColour (showStatus && statusImportant ? juce::Colour (0xffa6221b) : col::ink.withAlpha (0.88f));
            g.setFont (Fonts::get().m (13.5f));
            const auto text = (showStatus ? status : defaultStatus());
            g.drawFittedText ((showStatus ? juce::String ("> ") : juce::String ("  ")) + text, paper.reduced (10.0f, 0.0f).toNearestInt(),
                              juce::Justification::centredLeft, 1, 0.85f);
        }

        // Model plate in the lower right corner of the key area.
        engraved (g, juce::String (juce::String::fromUTF8 ("R3W1ND  ·  SWTD AUDIO  ·  v")) + JUCE_APPLICATION_VERSION_STRING,
                  juce::Rectangle<float> (b.getRight() - 360.0f, b.getBottom() - 16.0f, 330.0f, 12.0f), 8.5f, juce::Justification::centredRight, true);
    }
}
