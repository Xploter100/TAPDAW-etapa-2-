// TAPDAW - por TAPELAB
// Logo: un disco de vinilo. Se dibuja con código, así que se ve nítido a cualquier
// tamaño. El ángulo hace girar la etiqueta y unos brillos finos de los surcos
// (en la barra gira mientras suena; en la pantalla de inicio gira mientras carga).
#pragma once

#include "Common.h"
#include "Theme.h"

namespace tap
{
    inline void drawVinyl (juce::Graphics& g, juce::Rectangle<float> area, float angle)
    {
        const auto c = area.getCentre();
        const float R = std::min (area.getWidth(), area.getHeight()) * 0.5f;
        const float pi = juce::MathConstants<float>::pi;

        // Disco
        g.setColour (juce::Colour (0xff07080b));
        g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);

        // Borde exterior
        g.setColour (theme::accent.withAlpha (0.55f));
        g.drawEllipse (c.x - R + 0.6f, c.y - R + 0.6f, R * 2.0f - 1.2f, R * 2.0f - 1.2f, juce::jmax (1.0f, R * 0.045f));

        // Surcos
        const float step = R * 0.055f;

        for (float rr = R * 0.42f, k = 0.0f; rr < R * 0.93f; rr += step, k += 1.0f)
        {
            g.setColour (theme::accent.withAlpha (((int) k % 3 == 0) ? 0.17f : 0.08f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, juce::jmax (0.6f, R * 0.012f));
        }

        // Reflejos de luz (fijos, como en un disco real al girar)
        for (int i = 0; i < 2; ++i)
        {
            juce::Path sheen;
            const float a0 = -0.95f + (float) i * pi;
            sheen.addCentredArc (c.x, c.y, R * 0.68f, R * 0.68f, 0.0f, a0, a0 + 0.9f, true);
            g.setColour (theme::accent.withAlpha (0.16f));
            g.strokePath (sheen, juce::PathStrokeType (R * 0.30f));
        }

        // Parte que gira: brillos finos en los surcos y la etiqueta con su muesca
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::rotation (angle, c.x, c.y));

            const float radii[4] = { 0.50f, 0.62f, 0.74f, 0.86f };

            for (int i = 0; i < 4; ++i)
            {
                juce::Path arc;
                const float rr = R * radii[i];
                const float a0 = (float) i * 1.7f;
                arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, a0, a0 + 0.55f, true);
                g.setColour (theme::accent.withAlpha (0.38f));
                g.strokePath (arc, juce::PathStrokeType (juce::jmax (1.0f, R * 0.02f)));
            }

            const float lr = R * 0.34f;
            g.setColour (theme::accent);
            g.fillEllipse (c.x - lr, c.y - lr, lr * 2.0f, lr * 2.0f);

            g.setColour (juce::Colour (0xff07080b));
            g.drawEllipse (c.x - lr * 0.74f, c.y - lr * 0.74f, lr * 1.48f, lr * 1.48f, juce::jmax (0.7f, R * 0.02f));

            const float nr = lr * 0.13f;
            g.fillEllipse (c.x + lr * 0.52f - nr, c.y - nr, nr * 2.0f, nr * 2.0f);
        }

        // Agujero central
        const float hr = R * 0.065f;
        g.setColour (theme::panel);
        g.fillEllipse (c.x - hr, c.y - hr, hr * 2.0f, hr * 2.0f);
    }

    // Icono de la ventana / barra de tareas
    inline juce::Image makeVinylIcon (int size)
    {
        juce::Image img (juce::Image::ARGB, size, size, true);
        juce::Graphics g (img);
        drawVinyl (g, juce::Rectangle<float> (0.0f, 0.0f, (float) size, (float) size).reduced ((float) size * 0.03f), 0.6f);
        return img;
    }
}
