// TAPDAW - por TAPELAB
// Piano roll: edita las notas del patrón seleccionado.
//  - Clic en una celda vacía: crea una nota.  Arrastra una nota: la mueve.
//  - Borde derecho de una nota: cambia su duración.  Clic derecho: la borra.
//  - Clic en el teclado de la izquierda: suena esa nota.
//  - Rueda: sube/baja.  Mayús + rueda: desplaza en el tiempo.  Ctrl + rueda: zoom.
#pragma once

#include "Common.h"
#include "Theme.h"
#include "Engine.h"
#include "Project.h"
#include "Knob.h"

namespace tap
{
    class PianoRollView : public juce::Component
    {
    public:
        PianoRollView (Project& p, AudioEngine& e)
            : project (p), engine (e)
        {
            nameLabel.setEditable (false, true, false);
            nameLabel.setColour (juce::Label::textColourId, theme::text);
            nameLabel.setFont (nameLabel.getFont().withHeight (14.0f).boldened());
            nameLabel.onTextChange = [this]
            {
                if (auto* pat = project.findPattern (patternId))
                    pat->name = nameLabel.getText();
            };
            addAndMakeVisible (nameLabel);

            lenLabel.setColour (juce::Label::textColourId, theme::textDim);
            lenLabel.setJustificationType (juce::Justification::centred);
            addAndMakeVisible (lenLabel);

            for (auto* b : { &lenMinus, &lenPlus })
            {
                b->setWantsKeyboardFocus (false);
                addAndMakeVisible (*b);
            }

            lenMinus.setButtonText ("-");
            lenPlus.setButtonText ("+");
            lenMinus.onClick = [this] { changeLength (-4.0); };
            lenPlus.onClick  = [this] { changeLength (4.0); };

            snapBox.addItem ("1/4", 1);
            snapBox.addItem ("1/8", 2);
            snapBox.addItem ("1/16", 3);
            snapBox.addItem ("1/32", 4);
            snapBox.setSelectedId (3, juce::dontSendNotification);
            snapBox.setWantsKeyboardFocus (false);
            snapBox.onChange = [this] { repaint(); };
            addAndMakeVisible (snapBox);

            instBox.addItem ("Sintetizador", 1);
            instBox.addItem (tx ("Batería"), 2);
            instBox.setWantsKeyboardFocus (false);
            instBox.onChange = [this]
            {
                const int type = instBox.getSelectedId() - 1;
                inst().type.store (type);
                if (type == 1) topPitch = 56;
                refreshControls();
                repaint();
            };
            addAndMakeVisible (instBox);

            waveBox.addItem ("Seno", 1);
            waveBox.addItem ("Sierra", 2);
            waveBox.addItem ("Cuadrada", 3);
            waveBox.addItem ("Triangular", 4);
            waveBox.setWantsKeyboardFocus (false);
            waveBox.onChange = [this] { inst().wave.store (waveBox.getSelectedId() - 1); };
            addAndMakeVisible (waveBox);

            makeKnob (0, "Ataque",      0.02, [this] (float v) { inst().attack.store (v); });
            makeKnob (1, tx ("Caída"),  0.35, [this] (float v) { inst().decay.store (v); });
            makeKnob (2, tx ("Sostén"), 0.60, [this] (float v) { inst().sustain.store (v); });
            makeKnob (3, "Relajacion",  0.30, [this] (float v) { inst().release.store (v); });
            makeKnob (4, "Filtro",      0.90, [this] (float v) { inst().cutoff.store (v); });
            makeKnob (5, "Resonancia",  0.10, [this] (float v) { inst().resonance.store (v); });

            refreshControls();
        }

        // Selecciona qué patrón se edita. clipId sirve para mostrar el cabezal de reproducción.
        void setContext (int newPatternId, int newTrack, int newClipId)
        {
            patternId = newPatternId;
            trackIdx = juce::jlimit (0, kNumTracks - 1, newTrack);
            clipId = newClipId;

            if (auto* pat = project.findPattern (patternId))
                nameLabel.setText (pat->name, juce::dontSendNotification);

            if (inst().type.load() == 1)
                topPitch = 56;
            else if (topPitch < 60)
                topPitch = 84;

            refreshControls();
            repaint();
        }

        void tick()
        {
            syncKnobs();
            repaint();
        }

        //==============================================================================
        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::bg);

            // Cabecera
            g.setColour (theme::panel);
            g.fillRect (0, 0, getWidth(), headerHeight());
            g.setColour (theme::line);
            g.fillRect (0, headerHeight() - 1, getWidth(), 1);
            g.setColour (theme::textDim);
            g.setFont (11.5f);
            g.drawText ("PIANO ROLL", 12, 0, 86, headerH1, juce::Justification::centredLeft, false);

            const Pattern* pat = project.findPattern (patternId);

            if (pat == nullptr)
            {
                g.setColour (theme::textDim);
                g.setFont (14.0f);
                g.drawText (tx ("Haz doble clic en un carril vacío de la playlist para crear un patrón."),
                            getLocalBounds().withTrimmedTop (headerHeight()), juce::Justification::centred, true);
                return;
            }

            const auto grid = gridArea();
            const int rows = visibleRows();

            // ---- teclado
            {
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (0, grid.getY(), keysW, grid.getHeight());

                for (int i = 0; i <= rows; ++i)
                {
                    const int p = topPitch - i;

                    if (p < kMinPitch)
                        break;

                    const float y = (float) grid.getY() + (float) i * rowH;
                    const bool black = isBlackKey (p);

                    g.setColour (black ? juce::Colour (0xff1b1e29) : juce::Colour (0xffdfe3ee));
                    g.fillRect (0.0f, y, (float) (black ? keysW * 0.62 : keysW), rowH - 1.0f);

                    if (p % 12 == 0)
                    {
                        g.setColour (theme::bg);
                        g.setFont (10.0f);
                        g.drawText ("C" + juce::String (p / 12 - 1), (int) (keysW - 28), (int) y, 26, (int) rowH,
                                    juce::Justification::centredRight, false);
                    }
                }
            }

            // ---- rejilla y notas
            {
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (grid);

                for (int i = 0; i <= rows; ++i)
                {
                    const int p = topPitch - i;

                    if (p < kMinPitch)
                        break;

                    const float y = (float) grid.getY() + (float) i * rowH;
                    g.setColour (isBlackKey (p) ? theme::lane : theme::laneAlt.brighter (0.08f));
                    g.fillRect ((float) grid.getX(), y, (float) grid.getWidth(), rowH);
                    g.setColour (p % 12 == 0 ? theme::line.brighter (0.4f) : theme::line.withAlpha (0.45f));
                    g.fillRect ((float) grid.getX(), y + rowH - 1.0f, (float) grid.getWidth(), 1.0f);
                }

                // Zona más allá del final del patrón
                const float endX = beatToX (pat->lengthBeats);

                if (endX < (float) grid.getRight())
                {
                    g.setColour (juce::Colours::black.withAlpha (0.4f));
                    g.fillRect (endX, (float) grid.getY(), (float) grid.getRight() - endX, (float) grid.getHeight());
                }

                // Líneas de tiempo
                const double step = snapStep();
                const double lastBeat = scrollBeat + (double) grid.getWidth() / ppb;

                for (double b = std::floor (scrollBeat / step) * step; b <= lastBeat; b += step)
                {
                    const bool isBar = std::fmod (b + 1.0e-6, (double) kBeatsPerBar) < 1.0e-3;
                    const bool isBeat = std::fmod (b + 1.0e-6, 1.0) < 1.0e-3;

                    if (! isBeat && ppb * step < 10.0)
                        continue;

                    g.setColour (isBar ? theme::gridBar : (isBeat ? theme::gridBeat : theme::gridSub));
                    g.fillRect (beatToX (b), (float) grid.getY(), 1.0f, (float) grid.getHeight());
                }

                // Notas
                const auto col = theme::trackColour (trackIdx);

                for (const auto& n : pat->notes)
                {
                    const auto r = noteRect (n);

                    if (r.getBottom() < (float) grid.getY() || r.getY() > (float) grid.getBottom()
                        || r.getRight() < (float) grid.getX() || r.getX() > (float) grid.getRight())
                        continue;

                    g.setColour (col.withAlpha (0.55f + 0.4f * ((float) n.velocity / 127.0f)));
                    g.fillRoundedRectangle (r, 3.0f);
                    g.setColour (col.brighter (0.5f));
                    g.drawRoundedRectangle (r, 3.0f, 1.0f);
                }

                // Cabezal
                bool valid = false;
                const double head = playheadBeat (valid);

                if (valid)
                {
                    g.setColour (theme::accent);
                    g.fillRect (beatToX (head) - 1.0f, (float) grid.getY(), 2.0f, (float) grid.getHeight());
                }
            }

            // Línea de la cabecera de compases
            g.setColour (theme::line);
            g.fillRect (keysW - 1, grid.getY(), 1, grid.getHeight());
        }

        void resized() override
        {
            auto top = getLocalBounds().removeFromTop (headerH1).reduced (8, 4);
            top.removeFromLeft (90);
            nameLabel.setBounds (top.removeFromLeft (170));
            top.removeFromLeft (14);

            lenMinus.setBounds (top.removeFromLeft (28));
            lenLabel.setBounds (top.removeFromLeft (92));
            lenPlus.setBounds (top.removeFromLeft (28));
            top.removeFromLeft (16);

            snapBox.setBounds (top.removeFromLeft (80));
            top.removeFromLeft (16);
            instBox.setBounds (top.removeFromLeft (130));
            top.removeFromLeft (8);
            waveBox.setBounds (top.removeFromLeft (110));

            auto knobRow = getLocalBounds().withTrimmedTop (headerH1).removeFromTop (headerH2).reduced (8, 2);

            for (auto& k : knobs)
                k->setBounds (knobRow.removeFromLeft (64));

            clampScroll();
        }

        //==============================================================================
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.y < headerHeight())
                return;

            auto* pat = project.findPattern (patternId);

            if (pat == nullptr)
                return;

            if (e.x < keysW)   // teclado
            {
                const int p = pitchAt ((float) e.y);
                engine.audition (trackIdx, p, 110);
                return;
            }

            dragNote = -1;
            const int hit = noteAt (e.position);

            if (e.mods.isPopupMenu())
            {
                if (hit >= 0)
                {
                    pat->notes.erase (pat->notes.begin() + hit);
                    commit();
                }

                return;
            }

            if (hit >= 0)
            {
                const auto r = noteRect (pat->notes[(size_t) hit]);
                dragNote = hit;
                dragMode = (e.position.x >= r.getRight() - 6.0f) ? Mode::Resize : Mode::Move;
                grabBeat = xToBeat (e.position.x) - pat->notes[(size_t) hit].start;
                lastPitch = pat->notes[(size_t) hit].pitch;
                engine.audition (trackIdx, lastPitch, pat->notes[(size_t) hit].velocity);
                return;
            }

            // Celda vacía: nota nueva
            Note n;
            n.pitch = pitchAt ((float) e.y);
            n.start = std::max (0.0, std::floor (xToBeat (e.position.x) / snapStep() + 1.0e-9) * snapStep());

            if (n.start >= pat->lengthBeats)
                return;

            n.length = std::min (std::max (lastLength, snapStep()), pat->lengthBeats - n.start);
            n.velocity = 100;
            pat->notes.push_back (n);

            dragNote = (int) pat->notes.size() - 1;
            dragMode = Mode::Move;
            grabBeat = xToBeat (e.position.x) - n.start;
            lastPitch = n.pitch;
            engine.audition (trackIdx, n.pitch, n.velocity);
            repaint();
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            auto* pat = project.findPattern (patternId);

            if (pat == nullptr || dragNote < 0 || dragNote >= (int) pat->notes.size())
                return;

            Note& n = pat->notes[(size_t) dragNote];

            if (dragMode == Mode::Resize)
            {
                const double end = std::floor (xToBeat (e.position.x) / snapStep() + 0.5) * snapStep();
                n.length = std::min (std::max (snapStep(), end - n.start), pat->lengthBeats - n.start);
                lastLength = n.length;
            }
            else
            {
                const double s = std::floor ((xToBeat (e.position.x) - grabBeat) / snapStep() + 0.5) * snapStep();
                n.start = std::min (std::max (0.0, s), std::max (0.0, pat->lengthBeats - n.length));

                const int p = pitchAt ((float) e.y);

                if (p != n.pitch)
                {
                    n.pitch = p;
                    engine.audition (trackIdx, p, n.velocity);
                }
            }

            repaint();
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (dragNote >= 0)
                commit();

            dragNote = -1;
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            bool onEdge = false;

            if (e.x >= keysW && e.y >= headerHeight())
            {
                if (auto* pat = project.findPattern (patternId))
                {
                    const int hit = noteAt (e.position);
                    onEdge = hit >= 0 && e.position.x >= noteRect (pat->notes[(size_t) hit]).getRight() - 6.0f;
                }
            }

            setMouseCursor (onEdge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            if (e.mods.isCtrlDown() || e.mods.isCommandDown())
            {
                const double before = xToBeat (e.position.x);
                ppb = juce::jlimit (12.0, 400.0, ppb * (wheel.deltaY > 0.0f ? 1.18 : 1.0 / 1.18));
                scrollBeat = before - ((double) e.position.x - (double) keysW) / ppb;
                clampScroll();
                repaint();
                return;
            }

            if (e.mods.isShiftDown())
            {
                const float d = wheel.deltaX != 0.0f ? wheel.deltaX : wheel.deltaY;
                scrollBeat -= (d > 0.0f ? 1.0 : -1.0) * (90.0 / ppb);
                clampScroll();
                repaint();
                return;
            }

            if (wheel.deltaY != 0.0f)
            {
                topPitch += (wheel.deltaY > 0.0f ? 3 : -3);
                clampScroll();
                repaint();
            }
        }

    private:
        static constexpr int headerH1 = 36;
        static constexpr int headerH2 = 62;
        static constexpr int keysW = 64;
        static constexpr int kMinPitch = 12;
        static constexpr int kMaxPitch = 108;

        enum class Mode { Move, Resize };

        //==============================================================================
        InstrumentState& inst() { return engine.tracks[(size_t) trackIdx].inst; }

        bool synthKnobsVisible() const
        {
            return patternId >= 0 && engine.tracks[(size_t) trackIdx].inst.type.load() == 0;
        }

        int headerHeight() const { return headerH1 + (synthKnobsVisible() ? headerH2 : 0); }

        juce::Rectangle<int> gridArea() const
        {
            return { keysW, headerHeight(), std::max (1, getWidth() - keysW), std::max (1, getHeight() - headerHeight()) };
        }

        int visibleRows() const { return (int) std::ceil ((double) gridArea().getHeight() / (double) rowH); }

        static bool isBlackKey (int p)
        {
            const int m = ((p % 12) + 12) % 12;
            return m == 1 || m == 3 || m == 6 || m == 8 || m == 10;
        }

        double snapStep() const
        {
            switch (snapBox.getSelectedId())
            {
                case 1:  return 1.0;
                case 2:  return 0.5;
                case 4:  return 0.125;
                default: return 0.25;
            }
        }

        float beatToX (double beat) const { return (float) keysW + (float) ((beat - scrollBeat) * ppb); }
        double xToBeat (float x) const { return scrollBeat + ((double) x - (double) keysW) / ppb; }

        int pitchAt (float y) const
        {
            const int row = (int) std::floor (((double) y - (double) gridArea().getY()) / (double) rowH);
            return juce::jlimit (kMinPitch, kMaxPitch, topPitch - row);
        }

        juce::Rectangle<float> noteRect (const Note& n) const
        {
            const float y = (float) gridArea().getY() + (float) (topPitch - n.pitch) * rowH;
            return { beatToX (n.start), y + 1.0f, std::max (4.0f, (float) (n.length * ppb) - 1.0f), rowH - 2.0f };
        }

        int noteAt (juce::Point<float> p) const
        {
            if (auto* pat = const_cast<Project&> (project).findPattern (patternId))
                for (size_t i = pat->notes.size(); i-- > 0;)
                    if (noteRect (pat->notes[i]).contains (p))
                        return (int) i;

            return -1;
        }

        double playheadBeat (bool& valid) const
        {
            valid = false;

            if (! engine.isPlaying())
                return 0.0;

            const Clip* c = const_cast<Project&> (project).find (clipId);
            const Pattern* pat = const_cast<Project&> (project).findPattern (patternId);

            if (c == nullptr || pat == nullptr || pat->lengthBeats <= 0.0)
                return 0.0;

            const double pos = engine.getPositionBeats();

            if (pos < c->startBeat || pos >= c->startBeat + c->lengthBeats)
                return 0.0;

            valid = true;
            return std::fmod (pos - c->startBeat, pat->lengthBeats);
        }

        void clampScroll()
        {
            const int rows = std::max (1, visibleRows());
            topPitch = juce::jlimit (std::min (kMinPitch + rows - 1, kMaxPitch), kMaxPitch, topPitch);

            double len = 4.0;

            if (auto* pat = project.findPattern (patternId))
                len = pat->lengthBeats;

            const double visible = (double) gridArea().getWidth() / ppb;
            scrollBeat = juce::jlimit (0.0, std::max (0.0, len - visible + 1.0), scrollBeat);
        }

        void changeLength (double delta)
        {
            auto* pat = project.findPattern (patternId);

            if (pat == nullptr)
                return;

            const double newLen = juce::jlimit (4.0, 32.0, pat->lengthBeats + delta);

            if (newLen < pat->lengthBeats)   // al acortar se recortan las notas que sobran
            {
                pat->notes.erase (std::remove_if (pat->notes.begin(), pat->notes.end(),
                                                  [newLen] (const Note& n) { return n.start >= newLen; }),
                                  pat->notes.end());

                for (auto& n : pat->notes)
                    n.length = std::min (n.length, newLen - n.start);
            }

            pat->lengthBeats = newLen;
            commit();
            refreshControls();
        }

        void commit()
        {
            publishProject (project, engine);
            repaint();
        }

        void makeKnob (size_t i, const juce::String& name, double def, std::function<void (float)> fn)
        {
            knobs[i] = std::make_unique<Knob> (name, std::move (fn), def);
            addAndMakeVisible (*knobs[i]);
        }

        void syncKnobs()
        {
            if (patternId < 0)
                return;

            auto& s = inst();
            knobs[0]->setValue ((double) s.attack.load());
            knobs[1]->setValue ((double) s.decay.load());
            knobs[2]->setValue ((double) s.sustain.load());
            knobs[3]->setValue ((double) s.release.load());
            knobs[4]->setValue ((double) s.cutoff.load());
            knobs[5]->setValue ((double) s.resonance.load());
        }

        void refreshControls()
        {
            const bool has = project.findPattern (patternId) != nullptr;
            const bool synth = synthKnobsVisible();

            for (auto* c : std::initializer_list<juce::Component*> { &nameLabel, &lenMinus, &lenLabel, &lenPlus, &snapBox, &instBox })
                c->setVisible (has);

            waveBox.setVisible (has && inst().type.load() == 0);

            for (auto& k : knobs)
                k->setVisible (synth);

            if (has)
            {
                instBox.setSelectedId (inst().type.load() + 1, juce::dontSendNotification);
                waveBox.setSelectedId (inst().wave.load() + 1, juce::dontSendNotification);

                if (auto* pat = project.findPattern (patternId))
                    lenLabel.setText (juce::String ((int) (pat->lengthBeats / kBeatsPerBar)) + (pat->lengthBeats > 4.5 ? " compases" : " compas"),
                                      juce::dontSendNotification);
            }

            syncKnobs();
            resized();
        }

        //==============================================================================
        Project& project;
        AudioEngine& engine;

        int patternId = -1;
        int trackIdx = 0;
        int clipId = -1;

        juce::Label nameLabel, lenLabel;
        juce::TextButton lenMinus, lenPlus;
        juce::ComboBox snapBox, instBox, waveBox;
        std::array<std::unique_ptr<Knob>, 6> knobs;

        double ppb = 70.0;           // píxeles por pulso
        double scrollBeat = 0.0;
        int topPitch = 84;           // nota de la fila de arriba
        float rowH = 14.0f;

        Mode dragMode = Mode::Move;
        int dragNote = -1;
        double grabBeat = 0.0;
        int lastPitch = 60;
        double lastLength = 0.5;
    };
}
