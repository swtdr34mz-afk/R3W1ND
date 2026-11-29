#pragma once
// The middle of the machine: the multitrack tape. One lane per input, newest sound at the head on the
// right, the oldest at the left. Names on masking tape, grease-pencil marks where takes were saved,
// drag across the tape to pick a stretch to save.

#include "Engine.h"
#include "Look.h"

namespace swtd::r3w1nd
{
    class Lanes : public juce::Component
    {
    public:
        explicit Lanes (Engine&);

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;

        void tick();
        float level (int c) const { return c >= 0 && c < (int) levels.size() ? levels[(size_t) c] : 0.0f; }   // ~30x per second: meters, and the tape moves on

        bool hasSelection() const { return selEnd > selFirst; }
        uint64_t selectionFirst() const { return selFirst; }
        uint64_t selectionEnd() const { return selEnd; }
        void select (uint64_t first, uint64_t end) { selFirst = first; selEnd = end; repaint(); }
        void clearSelection() { selFirst = selEnd = 0; repaint(); }
        std::function<void()> onSelectionChanged;

        void renameTrack (int index);

    private:
        struct Row { int first, count; juce::Rectangle<float> area; };
        void layoutRows (const TapeView&);
        juce::Rectangle<float> tapeArea() const;
        double frameAt (float x, const TapeView&) const;
        float xOf (double frame, const TapeView&) const;
        int rowAt (juce::Point<float>) const;
        void showTrackMenu (int row);

        Engine& engine;
        juce::Image tapeImage, deckImage;
        std::vector<Row> rows;
        std::vector<float> levels;     // smoothed meters, per input
        TapeView last;
        uint64_t selFirst = 0, selEnd = 0;
        double dragAnchor = -1;
        float headGlow = 0;
        int hoverRow = -1;
        DialogLook dialogLook;
    };
}
