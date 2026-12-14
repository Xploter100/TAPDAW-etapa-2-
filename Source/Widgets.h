// TAPDAW - por TAPELAB
// Widgets propios: botón con iconos dibujados y medidores de nivel.
#pragma once

#include "Common.h"
#include "Theme.h"

namespace tap
{
    class IconButton : public juce::Button
    {
    public:
        enum class Kind { Play, Stop, Metronome };

        explicit IconButton (Kind k) : juce::Button ("icon"), kind (k)
        {
            setWantsKeyboardFocus (false);
            setMouseClickGrabsKeyboardFocus (false);
        }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto r = getLocalBounds().toFloat().reduced (2.0f);
            const bool on = getToggleState();
            const auto onCol = (kind == Kind::Metronome) ? theme::accent2 : theme::accent;

            g.setColour (on ? onCol.withAlpha (0.18f) : theme::panelHi);
            g.fillRoundedRectangle (r, 9.0f);

            if (over || down || on)
            {
                g.setColour (on ? onCol : theme::line.brighter (0.4f));
                g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.2f);
            }

            const auto c = r.getCentre();
            const float s = std::min (r.getWidth(), r.getHeight()) * 0.26f;
            g.setColour (on ? onCol : (kind == Kind::Play ? theme::accent : theme::text));

            switch (kind)
            {
                case Kind::Play:
                {
                    if (on)   // reproduciendo: se muestra "pausa"
                    {
                        g.fillRoundedRectangle (c.x - s, c.y - s, s * 0.8f, s * 2.0f, 1.5f);
                        g.fillRoundedRectangle (c.x + s * 0.2f, c.y - s, s * 0.8f, s * 2.0f, 1.5f);
                    }
                    else
                    {
                        juce::Path p;
                        p.addTriangle (c.x - s * 0.7f, c.y - s, c.x - s * 0.7f, c.y + s, c.x + s, c.y);
                        g.fillPath (p);
                    }
                    break;
                }

                case Kind::Stop:
                    g.fillRoundedRectangle (c.x - s, c.y - s, s * 2.0f, s * 2.0f, 2.5f);
                    break;

                case Kind::Metronome:
                {
                    juce::Path p;
                    p.startNewSubPath (c.x - s, c.y + s);
                    p.lineTo (c.x - s * 0.45f, c.y - s);
                    p.lineTo (c.x + s * 0.45f, c.y - s);
                    p.lineTo (c.x + s, c.y + s);
                    p.closeSubPath();
                    g.strokePath (p, juce::PathStrokeType (1.8f));
                    g.drawLine (c.x, c.y + s * 0.6f, c.x + s * 0.55f, c.y - s * 0.8f, 1.8f);
                    break;
                }
            }
        }

    private:
        Kind kind;
    };

    // Medidor horizontal (0..1 lineal -> escala en dB)
    inline void drawHMeter (juce::Graphics& g, juce::Rectangle<float> r, float peak)
    {
        g.setColour (theme::bg);
        g.fillRoundedRectangle (r, 2.0f);

        const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
        const float n = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);

        g.setColour (n > 0.93f ? theme::danger : theme::accent);
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * n), 2.0f);
    }

    // Medidor vertical
    inline void drawVMeter (juce::Graphics& g, juce::Rectangle<float> r, float peak, juce::Colour colour)
    {
        g.setColour (theme::bg);
        g.fillRoundedRectangle (r, 2.0f);

        const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
        const float n = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        const float h = r.getHeight() * n;

        g.setColour (n > 0.93f ? theme::danger : colour);
        g.fillRoundedRectangle (r.getX(), r.getBottom() - h, r.getWidth(), h, 2.0f);
    }
}
