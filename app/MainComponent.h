#pragma once
// The whole machine: deck with reels and counter on top, the tape in the middle, the front panel below.

#include "Engine.h"
#include "FrontPanel.h"
#include "Lanes.h"
#include "Look.h"

namespace swtd::r3w1nd
{
    // A note taped onto the deck when the tape of the last session is still there.
    class RescueNote : public juce::Component
    {
    public:
        explicit RescueNote (Engine&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh();

    private:
        Engine& engine;
        TapeKey saveIt { "Save it" }, discard { "Throw away" };
        juce::String text;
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

    private:
        void timerCallback() override;
        void showInterfaceDialog();
        void chooseLanguage();
        void paintDeckTop (juce::Graphics&, juce::Rectangle<float>);

        Engine& engine;
        Lanes lanes { engine };
        FrontPanel front { engine, lanes };
        RescueNote rescue { engine };
        juce::Image deckTop;
        juce::Rectangle<float> topArea;
        float leftAngle = 0, rightAngle = 0, recLamp = 0, vu = 0, vuTarget = 0, diskUsed = 0;
        int frame = 0;
        DialogLook dialogLook;
        juce::TooltipWindow tooltips { this, 600 };

       #if R3W1ND_SELFTEST
        int shotFrames = 0;
       #endif
    };
}
