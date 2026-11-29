#pragma once
// The window, laid out like the other SWTD AUDIO tools: a header strip with the brand and live values,
// the tape on the left, cards on the right (SAVE, the reels, takes, options), a status line at the bottom.

#include "Engine.h"
#include "Lanes.h"
#include "Style.h"

namespace swtd::r3w1nd
{
    // The saved takes of this session; a click opens the take's folder.
    class TakesList : public juce::Component
    {
    public:
        explicit TakesList (Engine& e) : engine (e) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseUp (const juce::MouseEvent&) override;

    private:
        int rowAt (int y) const;
        Engine& engine;
        int hover = -1;
        static constexpr int rowH = 38;
    };

    // Shown on the tape when the tape of the last session is still on disk.
    class RescueBanner : public juce::Component
    {
    public:
        explicit RescueBanner (Engine&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh();
        juce::Rectangle<int> saveButtonBounds() const { return saveIt.getBounds() + getPosition(); }

    private:
        Engine& engine;
        juce::TextButton saveIt, discard;
        juce::String line1, line2;
    };

    class MainComponent : public juce::Component, private juce::Timer
    {
    public:
        explicit MainComponent (Engine&);
        ~MainComponent() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        std::function<void()> onLanguageChanged;

       #if R3W1ND_SELFTEST
        // Test builds only: the demo film drives the interface frame by frame.
        void filmMode() { stopTimer(); }
        void filmStep() { timerCallback(); }
        Lanes& filmLanes() { return lanes; }
        void filmSave() { save(); }
        void filmLearn() { learnButton.triggerClick(); }
        void filmRescueSave() { engine.savePrevious(); rescue.refresh(); }
        void filmRange (int i) { range.setSelected (i, true); }
        juce::var filmLayout() const;
       #endif

    private:
        void timerCallback() override;
        void save();
        void setNotice (const juce::String&, bool important = false);
        void showMenu();
        void showInterfaceDialog();
        double rangeSeconds() const;
        void paintHeader (juce::Graphics&);

        Engine& engine;
        Look look;
        Lanes lanes { engine };
        TakesList takes { engine };
        RescueBanner rescue { engine };

        SaveKey saveKey;
        Segmented range { {} }, length { {} };
        SwitchRow skipRow, midiRow;
        juce::TextButton learnButton, folderButton, menuButton;

        juce::Rectangle<int> headerArea, tapeCard, saveCard, reelCard, takesCard, optionsCard, statusArea, reelsArea, diskArea, triggerArea, howMuchArea;
        juce::Rectangle<int> onTapeBox, inputsBox, diskBox, recBox;
        juce::String notice;
        bool noticeImportant = false;
        double noticeUntil = 0;
        float turnL = 0, turnR = 0, recGlow = 0;
        float diskUsed = 0;
        juce::int64 diskFree = 0;
        int frame = 0;
        juce::TooltipWindow tooltips { this, 700 };
        std::unique_ptr<juce::FileChooser> chooser;

        static constexpr int ranges[4] = { 2, 5, 10, 0 };
        static constexpr int lengths[4] = { 10, 20, 30, 60 };

       #if R3W1ND_SELFTEST
        int shotFrames = 0;
        bool shotSaved = false, shotZoomed = false;
       #endif
    };
}
