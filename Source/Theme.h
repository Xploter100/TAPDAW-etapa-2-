// TAPDAW - por TAPELAB
// Paleta de colores y estilo visual propios.
#pragma once

#include "Common.h"

namespace tap::theme
{
    inline const juce::Colour bg        { 0xff1b1b1d };
    inline const juce::Colour panel     { 0xff262628 };
    inline const juce::Colour panelHi   { 0xff353538 };
    inline const juce::Colour line      { 0xff3b3b40 };
    inline const juce::Colour lane      { 0xff232325 };
    inline const juce::Colour laneAlt   { 0xff29292c };
    inline const juce::Colour text      { 0xffeceff8 };
    inline const juce::Colour textDim   { 0xff9b9ba3 };
    inline const juce::Colour accent    { 0xfff4f5f9 };   // blanco (color principal)
    inline const juce::Colour accent2   { 0xffffa31a };   // naranja (activo / solo)
    inline const juce::Colour danger    { 0xffff4d4d };

    inline const juce::Colour gridBar   { 0x38ffffff };
    inline const juce::Colour gridBeat  { 0x16ffffff };
    inline const juce::Colour gridSub   { 0x0bffffff };

    inline juce::Colour trackColour (int i)
    {
        // Colores planos y saturados (rojo, naranja, salmón, amarillo, verde, turquesa, celeste, azul)
        static const juce::uint32 palette[8] = {
            0xffff3d3d, 0xfff56a00, 0xffff9f7a, 0xfff7e11a,
            0xff7df04a, 0xff17d6b0, 0xff82bdff, 0xff1a9cf0 };
        return juce::Colour (palette[((i % 8) + 8) % 8]);
    }
}

namespace tap
{
    class TapLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        TapLookAndFeel()
        {
            setColour (juce::ResizableWindow::backgroundColourId, theme::bg);

            setColour (juce::TextButton::buttonColourId,   theme::panelHi);
            setColour (juce::TextButton::buttonOnColourId, theme::accent);
            setColour (juce::TextButton::textColourOffId,  theme::text);
            setColour (juce::TextButton::textColourOnId,   theme::bg);

            setColour (juce::Slider::backgroundColourId,         theme::bg);
            setColour (juce::Slider::trackColourId,              theme::accent);
            setColour (juce::Slider::thumbColourId,              theme::text);
            setColour (juce::Slider::textBoxTextColourId,        theme::text);
            setColour (juce::Slider::textBoxBackgroundColourId,  juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxOutlineColourId,     juce::Colours::transparentBlack);

            setColour (juce::Label::textColourId, theme::text);

            setColour (juce::ListBox::backgroundColourId, theme::panel);
            setColour (juce::ListBox::textColourId,       theme::text);

            setColour (juce::ComboBox::backgroundColourId, theme::panelHi);
            setColour (juce::ComboBox::textColourId,       theme::text);
            setColour (juce::ComboBox::outlineColourId,    theme::line);
            setColour (juce::ComboBox::arrowColourId,      theme::text);

            setColour (juce::PopupMenu::backgroundColourId,            theme::panel);
            setColour (juce::PopupMenu::textColourId,                  theme::text);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent);
            setColour (juce::PopupMenu::highlightedTextColourId,       theme::bg);

            setColour (juce::ScrollBar::thumbColourId, theme::line);
        }
    };
}
