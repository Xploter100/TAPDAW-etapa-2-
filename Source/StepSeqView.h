// TAPDAW - por TAPELAB
// Secuenciador de pasos: 8 sonidos de batería, 16 pasos por compás.
// Edita las mismas notas que el piano roll (cada paso es una nota de 1/16).
//  - Clic en un paso: lo enciende o lo apaga. Arrastra para pintar varios.
//  - Clic en el nombre de una fila: suena ese sonido.
#pragma once

#include "Common.h"
#include "Theme.h"
#include "Engine.h"
#include "Project.h"

namespace tap
{
    class StepSeqView : public juce::Component
    {
    public:
        StepSeqView (Project& p, AudioEngine& e)
            : project (p), engine (e) {}

        void setContext (int newPatternId, int newTrack, int newClipId)
        {
            patternId = newPatternId;
            trackIdx = juce::jlimit (0, kNumTracks - 1, newTrack);
            clipId = newClipId;
            repaint();
        }

        void tick() { repaint(); }

        //==============================================================================
        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::bg);

            g.setColour (theme::panel);
            g.fillRect (0, 0, getWidth(), headerH);
            g.setColour (theme::line);
            g.fillRect (0, headerH - 1, getWidth(), 1);
            g.setColour (theme::textDim);
            g.setFont (11.5f);
            g.drawText (tx ("SECUENCIADOR DE PASOS"), 12, 0, 200, headerH, juce::Justification::centredLeft, false);

            const Pattern* pat = project.findPattern (patternId);

            if (pat == nullptr)
            {
                g.setColour (theme::textDim);
                g.setFont (14.0f);
                g.drawText (tx ("Haz doble clic en un carril vacío de la playlist para crear un patrón."),
                            getLocalBounds().withTrimmedTop (headerH), juce::Justification::centred, true);
                return;
            }

            g.setColour (theme::text);
            g.setFont (g.getCurrentFont().withHeight (13.0f).boldened());
            g.drawText (pat->name, 210, 0, 200, headerH, juce::Justification::centredLeft, true);

            if (engine.tracks[(size_t) trackIdx].inst.type.load() != 1)
            {
                g.setColour (theme::accent2);
                g.setFont (g.getCurrentFont().withHeight (12.0f));
                g.drawText (tx ("Esta pista usa el sintetizador. Cámbiala a «Batería» en el piano roll para oír estos sonidos."),
                            420, 0, getWidth() - 430, headerH, juce::Justification::centredLeft, true);
            }

            const int steps = numSteps (*pat);
            const auto cells = cellArea();
            const float stepW = (float) cells.getWidth() / (float) steps;
            const float rowH = rowHeight();

            for (int row = 0; row < kRows; ++row)
            {
                const float y = (float) cells.getY() + (float) row * rowH;

                // Nombre de la fila
                g.setColour (theme::panel);
                g.fillRect (0.0f, y, (float) labelW, rowH - 1.0f);
                g.setColour (theme::trackColour (trackIdx));
                g.fillRect (0.0f, y, 3.0f, rowH - 1.0f);
                g.setColour (theme::text);
                g.setFont (13.0f);
                g.drawText (tx (kRowNames[row]), 14, (int) y, labelW - 16, (int) rowH, juce::Justification::centredLeft, true);

                // Pasos
                for (int s = 0; s < steps; ++s)
                {
                    const bool on = hasNote (*pat, kRowPitch[row], s);
                    const bool strong = ((s / 4) % 2) == 0;
                    const juce::Rectangle<float> r ((float) cells.getX() + (float) s * stepW + 1.5f, y + 1.5f,
                                                    stepW - 3.0f, rowH - 4.0f);

                    if (on)
                    {
                        g.setColour (theme::trackColour (trackIdx));
                        g.fillRoundedRectangle (r, 4.0f);
                        g.setColour (juce::Colours::white.withAlpha (0.35f));
                        g.drawRoundedRectangle (r, 4.0f, 1.0f);
                    }
                    else
                    {
                        g.setColour (strong ? theme::panelHi : theme::panel);
                        g.fillRoundedRectangle (r, 4.0f);
                    }
                }
            }

            // Cabezal (paso actual)
            bool valid = false;
            const double head = playheadBeat (valid, *pat);

            if (valid)
            {
                const float x = (float) cells.getX() + (float) (head * 4.0) * stepW;
                g.setColour (theme::accent.withAlpha (0.9f));
                g.fillRect (x - 1.0f, (float) cells.getY(), 2.0f, (float) cells.getHeight());
            }
        }

        //==============================================================================
        void mouseDown (const juce::MouseEvent& e) override
        {
            auto* pat = project.findPattern (patternId);

            if (pat == nullptr || e.y < headerH)
                return;

            const int row = rowAt ((float) e.y);

            if (row < 0)
                return;

            if (e.x < labelW)
            {
                engine.audition (trackIdx, kRowPitch[row], 110);
                return;
            }

            const int step = stepAt ((float) e.x, *pat);

            if (step < 0)
                return;

            paintValue = ! hasNote (*pat, kRowPitch[row], step);
            painting = true;
            setCell (*pat, row, step, paintValue);
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            auto* pat = project.findPattern (patternId);

            if (pat == nullptr || ! painting)
                return;

            const int row = rowAt ((float) e.y);
            const int step = stepAt ((float) e.x, *pat);

            if (row >= 0 && step >= 0 && hasNote (*pat, kRowPitch[row], step) != paintValue)
                setCell (*pat, row, step, paintValue);
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (painting)
            {
                painting = false;
                publishProject (project, engine);
            }
        }

    private:
        static constexpr int headerH = 36;
        static constexpr int labelW = 150;
        static constexpr int kRows = 8;

        // Orden de las filas y su nota (mapa de batería de TAPDAW)
        static constexpr int kRowPitch[kRows] = { 36, 38, 42, 46, 39, 41, 45, 37 };
        static constexpr const char* kRowNames[kRows] = { "Bombo", "Caja", "Hi-hat", "Hi-hat abierto", "Palmas",
                                                          "Tom grave", "Tom agudo", "Rim" };

        static int numSteps (const Pattern& p) { return std::max (4, (int) std::lround (p.lengthBeats * 4.0)); }

        juce::Rectangle<int> cellArea() const
        {
            return { labelW, headerH, std::max (1, getWidth() - labelW - 10), std::max (1, getHeight() - headerH) };
        }

        float rowHeight() const { return std::min (44.0f, (float) cellArea().getHeight() / (float) kRows); }

        int rowAt (float y) const
        {
            const int r = (int) std::floor (((double) y - (double) headerH) / (double) rowHeight());
            return (r >= 0 && r < kRows) ? r : -1;
        }

        int stepAt (float x, const Pattern& p) const
        {
            const int steps = numSteps (p);
            const float stepW = (float) cellArea().getWidth() / (float) steps;
            const int s = (int) std::floor (((double) x - (double) labelW) / (double) stepW);
            return (s >= 0 && s < steps) ? s : -1;
        }

        static bool hasNote (const Pattern& p, int pitch, int step)
        {
            const double start = (double) step * 0.25;

            for (const auto& n : p.notes)
                if (n.pitch == pitch && std::abs (n.start - start) < 0.01)
                    return true;

            return false;
        }

        void setCell (Pattern& p, int row, int step, bool on)
        {
            const int pitch = kRowPitch[row];
            const double start = (double) step * 0.25;

            if (on)
            {
                Note n;
                n.pitch = pitch;
                n.start = start;
                n.length = 0.25;
                n.velocity = 105;
                p.notes.push_back (n);
                engine.audition (trackIdx, pitch, 105);
            }
            else
            {
                p.notes.erase (std::remove_if (p.notes.begin(), p.notes.end(),
                                               [pitch, start] (const Note& n)
                                               { return n.pitch == pitch && std::abs (n.start - start) < 0.01; }),
                               p.notes.end());
            }

            repaint();
        }

        double playheadBeat (bool& valid, const Pattern& pat) const
        {
            valid = false;

            if (! engine.isPlaying() || pat.lengthBeats <= 0.0)
                return 0.0;

            const Clip* c = project.findConst (clipId);

            if (c == nullptr)
                return 0.0;

            const double pos = engine.getPositionBeats();

            if (pos < c->startBeat || pos >= c->startBeat + c->lengthBeats)
                return 0.0;

            valid = true;
            return std::fmod (pos - c->startBeat, pat.lengthBeats);
        }

        //==============================================================================
        Project& project;
        AudioEngine& engine;

        int patternId = -1;
        int trackIdx = 0;
        int clipId = -1;

        bool painting = false;
        bool paintValue = true;
    };
}
