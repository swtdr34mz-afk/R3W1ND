#pragma once
// The tape: one lane per input, the newest sound at the right (NOW), the oldest on the left.
// Click a name to rename it or make it stereo, drag across the tape to pick a stretch to save.

#include "Engine.h"
#include "Style.h"

namespace swtd::r3w1nd
{
    class Lanes : public juce::Component
    {
    public:
        explicit Lanes (Engine&);

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

        void tick();   // ~30x per second
        float level (int c) const { return c >= 0 && c < (int) levels.size() ? levels[(size_t) c] : 0.0f; }

        bool hasSelection() const { return selEnd > selFirst; }
        uint64_t selectionFirst() const { return selFirst; }
        uint64_t selectionEnd() const { return selEnd; }
        void select (uint64_t first, uint64_t end) { selFirst = first; selEnd = end; repaint(); }
        void clearSelection() { selFirst = selEnd = 0; repaint(); if (onSelectionChanged) onSelectionChanged(); }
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
        void paintRuler (juce::Graphics&, const TapeView&, juce::Rectangle<float> t);
        void paintLane (juce::Graphics&, const TapeView&, const Row&, bool skip, juce::Rectangle<float> t);

        Engine& engine;
        std::vector<Row> rows;
        std::vector<float> levels, held;
        std::vector<float> env;          // scratch: one envelope value per pixel
        TapeView last;
        uint64_t selFirst = 0, selEnd = 0;
        double dragAnchor = -1;
        int hoverRow = -1;
        float hoverX = -1;
    };
}
