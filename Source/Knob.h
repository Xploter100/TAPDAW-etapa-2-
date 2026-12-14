// TAPDAW - por TAPELAB
// Perilla con nombre. Valor de 0 a 1; al arrastrar muestra el valor en una burbuja.
#pragma once

#include "Common.h"
#include "Theme.h"

namespace tap
{
    class Knob : public juce::Component
    {
    public:
        Knob (const juce::String& labelText, std::function<void (float)> onChange, double defaultValue = 0.5)
            : callback (std::move (onChange))
        {
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.setRange (0.0, 1.0, 0.001);
            slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                        juce::MathConstants<float>::pi * 2.75f, true);
            slider.setDoubleClickReturnValue (true, defaultValue);
            slider.setPopupDisplayEnabled (true, true, nullptr);
            slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
            slider.setColour (juce::Slider::rotarySliderFillColourId, theme::accent);
            slider.setColour (juce::Slider::rotarySliderOutlineColourId, theme::line);
            slider.setColour (juce::Slider::thumbColourId, theme::text);
            slider.setWantsKeyboardFocus (false);
            slider.setMouseClickGrabsKeyboardFocus (false);
            slider.onValueChange = [this]
            {
                if (callback)
                    callback ((float) slider.getValue());
            };
            addAndMakeVisible (slider);

            label.setText (labelText, juce::dontSendNotification);
            label.setJustificationType (juce::Justification::centred);
            label.setColour (juce::Label::textColourId, theme::textDim);
            label.setFont (label.getFont().withHeight (11.0f));
            label.setInterceptsMouseClicks (false, false);
            addAndMakeVisible (label);
        }

        // Cambia el valor sin avisar (no hace nada mientras el usuario la está moviendo).
        void setValue (double v)
        {
            if (! slider.isMouseButtonDown())
                slider.setValue (v, juce::dontSendNotification);
        }

        void setLabelText (const juce::String& t)
        {
            if (label.getText() != t)
                label.setText (t, juce::dontSendNotification);
        }

        // Texto del valor (por ejemplo "I 40" / "D 40" en el panorama)
        void setFormatter (std::function<juce::String (double)> f)
        {
            slider.textFromValueFunction = std::move (f);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            label.setBounds (r.removeFromBottom (14));
            slider.setBounds (r);
        }

    private:
        std::function<void (float)> callback;
        juce::Slider slider;
        juce::Label label;
    };
}
