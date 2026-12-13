#pragma once
// R3W1ND's part of the SWTD AUDIO look: the shared dark panels, caps labels and mono values from
// SwtdTheme.h, with amber as R3W1ND's own accent (the colour of tape and of a warm REC lamp).
// Adds what this app needs: fine grain on surfaces, soft shadows, the reels, and three controls
// (segmented keys, switches, the big SAVE key).

#include <juce_gui_basics/juce_gui_basics.h>

#include "SwtdTheme.h"

namespace swtd::r3w1nd
{
    namespace acc
    {
        inline const juce::Colour accent { 0xff00d4ff };   // the glass look's cyan
        inline const juce::Colour soft   { 0xff9ff0ff };
        inline const juce::Colour deep   { 0xff00a8cc };
        inline const juce::Colour well   { 0xff0a2a33 };
        inline const juce::Colour edge   { 0xff1e5866 };
        inline const juce::Colour tape   { 0xff7a4a26 };   // the oxide brown of the tape pack
        inline const juce::Colour lane   { 0xff0c0d11 };   // lanes: a hint warmer than the panels
        inline const juce::Colour rec    { 0xffff5a4a };
    }

    using namespace swtd::colours;
    using swtd::drawLabel;
    using swtd::drawPanel;
    using swtd::drawLed;

    // A tile of fine film grain, drawn over surfaces at low opacity so they never look flat.
    const juce::Image& grain();
    void drawGrain (juce::Graphics&, juce::Rectangle<float> area, float alpha);

    // A card: soft shadow under it, the shared panel, grain, a title in caps and an optional hint on the right.
    void drawCard (juce::Graphics&, juce::Rectangle<float> r, const juce::String& title, const juce::String& hint = {});

    // The background of the window: almost black, a little light from above, grain.
    void drawBackdrop (juce::Graphics&, juce::Rectangle<float> r);

    // Two reels with the tape running between them over the head. `turn` in radians, `fill` 0..1 how much
    // of the tape is recorded, `rec` 0..1 glow of the head.
    void drawReels (juce::Graphics&, juce::Rectangle<float> r, float turnLeft, float turnRight, float fill, float rec);

    // Segmented keys: "2 · 5 · 10 · ALL". One is always selected.
    class Segmented : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Segmented (juce::StringArray items);
        void setItems (juce::StringArray items) { names = std::move (items); repaint(); }
        void setSelected (int i, bool notify = false);
        int getSelected() const { return selected; }
        std::function<void (int)> onChange;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

    private:
        int indexAt (int x) const;
        juce::StringArray names;
        int selected = 0, hover = -1;
    };

    // A switch row: text on the left, a sliding switch on the right. The whole row is clickable.
    class SwitchRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        SwitchRow (juce::String text, juce::String sub = {});
        void setOn (bool b) { on = b; repaint(); }
        bool isOn() const { return on; }
        std::function<void (bool)> onChange;
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }

    private:
        juce::String title, sub;
        bool on = false;
        float knob = 0.0f;
    };

    // The big SAVE key: amber, with what it will save written on it, a progress bar while saving
    // and a short flash when a footswitch pressed it.
    class SaveKey : public juce::Button
    {
    public:
        SaveKey();
        void setLines (const juce::String& main, const juce::String& sub);
        void setProgress (float p) { if (std::abs (p - progress) > 0.002f) { progress = p; repaint(); } }
        void flash() { flashLevel = 1.0f; }
        void tick();

    protected:
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        juce::String mainText, subText;
        float progress = -1.0f, flashLevel = 0.0f, breathe = 0.0f;
    };

    // Dark look for the menus and dialogs that come from JUCE itself.
    // Opens a popup menu the way people expect: a click outside only closes it. That click never reaches
    // what lies underneath (it would open the next menu, start a selection or press a key by accident).
    // `options` may name a target component or screen area for the placement.
    void showMenu (juce::PopupMenu&, juce::Component& owner, juce::PopupMenu::Options options = {},
                   std::function<void (int)> done = {});

    class Look : public swtd::LookAndFeel
    {
    public:
        Look();
        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
        void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& sectionName) override;
        void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                        int& idealWidth, int& idealHeight) override;
        juce::Font getPopupMenuFont() override;
        int getPopupMenuBorderSize() override { return 6; }
    };
}
