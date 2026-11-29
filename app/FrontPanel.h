#pragma once
// The brushed aluminium front: the red SAVE key, how much to save, how long the tape is, options,
// the MIDI trigger, and a typed log card that says what just happened.

#include "Engine.h"
#include "Lanes.h"
#include "Look.h"

namespace swtd::r3w1nd
{
    class FrontPanel : public juce::Component
    {
    public:
        FrontPanel (Engine&, Lanes&);

        void paint (juce::Graphics&) override;
        void resized() override;
        void tick();

        void save();                               // SAVE key, keyboard, MIDI trigger
        void flashSave() { flash = 1.0f; }
        void setStatus (const juce::String& text, bool important = false);
        void selectRange (int index);              // 0..3 = 2 / 5 / 10 / all

        std::function<void()> onInterface, onLanguage;

    private:
        double rangeSeconds() const;
        juce::String defaultStatus() const;
        void updateKeys();
        void chooseFolder();

        Engine& engine;
        Lanes& lanes;
        juce::Image metal;

        TapeKey saveKey { "Save" };
        juce::OwnedArray<TapeKey> rangeKeys, lengthKeys;
        TapeKey skipKey { "Skip silent" }, midiKey { "+ MIDI", "BR41NROD" };
        TapeKey learnKey { "Learn" }, interfaceKey { "Interface" }, folderKey { "Folder" }, langKey { "EN / RU" };

        std::vector<std::pair<juce::Rectangle<float>, juce::String>> groups;
        juce::Rectangle<float> card, triggerText;
        juce::String status;
        double statusUntil = 0;
        bool statusImportant = false;
        float flash = 0.0f, blink = 0.0f;
        std::unique_ptr<juce::FileChooser> chooser;

        static constexpr int ranges[4] = { 2, 5, 10, 0 };
        static constexpr int lengths[4] = { 10, 20, 30, 60 };
    };
}
