#pragma once
// The look of R3W1ND: a studio reel-to-reel machine. Black anodised deck with two aluminium reels,
// the multitrack tape running across the middle (iron-oxide brown, satin sheen), instrument names
// on pieces of masking tape, grease-pencil marks where takes were saved, and a brushed aluminium
// front with chrome transport keys, a red REC key and a mechanical counter.
// Imperfect on purpose: dust, uneven brushing, screws turned differently, labels never quite straight.
// Shares only the fonts and the attention to detail with the other SWTD AUDIO apps.

#include <juce_gui_basics/juce_gui_basics.h>

namespace swtd::r3w1nd
{
    namespace col
    {
        inline const juce::Colour deck      { 0xff121212 };   // black anodised
        inline const juce::Colour deckHi    { 0xff1d1d1e };
        inline const juce::Colour alu       { 0xffb8b5ad };   // brushed front
        inline const juce::Colour aluDark   { 0xff8d8a83 };
        inline const juce::Colour engrave   { 0xff2a2825 };   // text cut into the aluminium
        inline const juce::Colour oxide     { 0xff3a281c };   // the tape
        inline const juce::Colour oxideDark { 0xff24180f };
        inline const juce::Colour print     { 0xffe9c98f };   // the signal on the tape
        inline const juce::Colour cream     { 0xffeee3c4 };   // meter scales, counter digits
        inline const juce::Colour masking   { 0xffe4d6ae };   // masking tape
        inline const juce::Colour ink       { 0xff1c1712 };   // felt pen on masking tape
        inline const juce::Colour grease    { 0xfff3efe2 };   // white china marker on the tape
        inline const juce::Colour amber     { 0xffffae3b };   // lamps, meters
        inline const juce::Colour red       { 0xffd8342b };   // REC
        inline const juce::Colour green     { 0xff7fd48a };
    }

    struct Fonts
    {
        juce::Typeface::Ptr mono, sans;
        juce::Font m (float h) const { return juce::Font (juce::FontOptions (mono).withHeight (h)); }
        juce::Font s (float h) const { return juce::Font (juce::FontOptions (sans).withHeight (h)).withExtraKerningFactor (0.1f); }
        static const Fonts& get();
    };

    juce::String upper (const juce::String&);   // also Cyrillic
    float jit (int i);                          // stable jitter -0.5 .. 0.5

    // Surfaces, rendered once per size (logical w × h at `scale`).
    juce::Image makeDeck (int w, int h, float scale, juce::uint32 seed);
    juce::Image makeBrushed (int w, int h, float scale, juce::uint32 seed);
    juce::Image makeTape (int w, int h, float scale, juce::uint32 seed);

    // Aluminium NAB reel: three windows, the tape pack (0..1 of the radius range), `angle` in radians.
    void drawReel (juce::Graphics&, juce::Point<float> c, float radius, float angle, float pack, int seed);
    void drawScrew (juce::Graphics&, juce::Point<float> c, float r, int seed);
    // Text cut into the aluminium (dark, with a light lower edge).
    void engraved (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float h,
                   juce::Justification j = juce::Justification::centred, bool mono = false);
    // Text printed on the black deck.
    void printed (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float h, juce::Colour c,
                  juce::Justification j = juce::Justification::centredLeft, bool mono = false);
    // A piece of masking tape with a felt-pen name, never quite straight.
    void maskingTape (juce::Graphics&, juce::Rectangle<float> r, const juce::String& text, int seed, bool faded);
    // Mechanical counter: white digits on black drums, ':' separators.
    void drawCounter (juce::Graphics&, juce::Rectangle<float> r, const juce::String& digits);
    // An analog meter with a cream scale and amber backlight. `pos` 0..1 is the needle,
    // `marks` are (pos, label) pairs, everything right of `redFrom` is printed red.
    void drawMeter (juce::Graphics&, juce::Rectangle<float> r, float pos, const juce::String& title,
                    const std::vector<std::pair<float, juce::String>>& marks, float redFrom, float light);
    // A lamp: dark when off, glowing when on.
    void drawLamp (juce::Graphics&, juce::Point<float> c, float r, juce::Colour colour, float on);
    // White china-marker stroke on the tape (slightly wobbly), with optional handwriting.
    void greaseLine (juce::Graphics&, float x, float y1, float y2, int seed, float alpha = 1.0f);

    // A transport key in the aluminium front: chrome cap, engraved caps text, optional lamp above.
    class TapeKey : public juce::Button
    {
    public:
        explicit TapeKey (const juce::String& text, const juce::String& sub = {});
        void setTexts (const juce::String& text, const juce::String& sub = {});
        void setLamp (juce::Colour c) { lamp = c; repaint(); }
        void setRed (bool r) { red = r; repaint(); }
        void setGlow (float g) { if (std::abs (glow - g) > 0.02f) { glow = g; repaint(); } }

    protected:
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        juce::String main, sub;
        juce::Colour lamp = col::amber;
        bool red = false;
        float glow = 0.0f;
    };

    // Dark look for the system dialogs (audio settings, menus, text boxes).
    class DialogLook : public juce::LookAndFeel_V4
    {
    public:
        DialogLook();
        juce::Font getPopupMenuFont() override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getLabelFont (juce::Label&) override;
        juce::Font getTextButtonFont (juce::TextButton&, int) override;
    };
}
