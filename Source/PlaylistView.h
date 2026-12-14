// TAPDAW - por TAPELAB
// La playlist: regla de compases, 8 pistas, clips de audio y de patrón.
//  - Arrastra un sample desde el explorador (o desde el Explorador de Windows).
//  - Doble clic en un carril vacío: crea un patrón (clip de notas) y abre el piano roll.
//  - Doble clic en un patrón: lo abre en el piano roll.
//  - Arrastra un clip para moverlo (entre pistas también). El borde derecho de un patrón lo alarga.
//  - Clic derecho en un clip: duplicar / eliminar.  Supr: eliminar.
//  - Rueda: desplaza.  Ctrl + rueda: zoom.  Clic en la regla: mueve el cabezal.
#pragma once

#include "Common.h"
#include "Theme.h"
#include "Widgets.h"
#include "Sample.h"
#include "Engine.h"
#include "Project.h"

namespace tap
{
    //==============================================================================
    class TrackHeader : public juce::Component
    {
    public:
        TrackHeader (int idx, AudioEngine& e, Project& p)
            : index (idx), engine (e), project (p)
        {
            const auto col = theme::trackColour (index);

            nameLabel.setEditable (false, true, false);
            nameLabel.setColour (juce::Label::textColourId, theme::bg);
            nameLabel.setColour (juce::Label::textWhenEditingColourId, theme::text);
            nameLabel.setColour (juce::Label::backgroundWhenEditingColourId, theme::bg);
            nameLabel.setFont (nameLabel.getFont().withHeight (13.0f).boldened());
            nameLabel.onTextChange = [this]
            {
                project.trackNames[(size_t) index] = nameLabel.getText();
            };
            addAndMakeVisible (nameLabel);

            for (auto* b : { &muteBtn, &soloBtn })
            {
                b->setClickingTogglesState (true);
                b->setWantsKeyboardFocus (false);
                b->setColour (juce::TextButton::buttonColourId, theme::bg.withAlpha (0.55f));
                b->setColour (juce::TextButton::textColourOffId, theme::text);
                b->setColour (juce::TextButton::textColourOnId, theme::bg);
            }

            muteBtn.setButtonText ("M");
            muteBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::white);
            muteBtn.onClick = [this]
            {
                engine.tracks[(size_t) index].mute.store (muteBtn.getToggleState());
            };
            addAndMakeVisible (muteBtn);

            soloBtn.setButtonText ("S");
            soloBtn.setColour (juce::TextButton::buttonOnColourId, theme::accent2);
            soloBtn.onClick = [this]
            {
                engine.tracks[(size_t) index].solo.store (soloBtn.getToggleState());
            };
            addAndMakeVisible (soloBtn);

            volume.setSliderStyle (juce::Slider::LinearHorizontal);
            volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            volume.setRange (0.0, 1.25, 0.001);
            volume.setDoubleClickReturnValue (true, 0.8);
            volume.setColour (juce::Slider::backgroundColourId, col.darker (0.35f));
            volume.setColour (juce::Slider::trackColourId, theme::bg.withAlpha (0.75f));
            volume.setColour (juce::Slider::thumbColourId, theme::bg);
            volume.setWantsKeyboardFocus (false);
            volume.onValueChange = [this]
            {
                engine.tracks[(size_t) index].gain.store ((float) volume.getValue());
            };
            addAndMakeVisible (volume);

            refreshLive();
        }

        // Copia el estado del motor a los controles (el mezclador también los mueve).
        void refreshLive()
        {
            const auto& ts = engine.tracks[(size_t) index];

            if (! nameLabel.isBeingEdited() && nameLabel.getText() != project.trackNames[(size_t) index])
                nameLabel.setText (project.trackNames[(size_t) index], juce::dontSendNotification);

            if (! volume.isMouseButtonDown())
                volume.setValue ((double) ts.gain.load(), juce::dontSendNotification);

            muteBtn.setToggleState (ts.mute.load(), juce::dontSendNotification);
            soloBtn.setToggleState (ts.solo.load(), juce::dontSendNotification);
        }

        void paint (juce::Graphics& g) override
        {
            // Bloque de color plano, como las cabeceras de pista de la referencia
            g.fillAll (theme::trackColour (index));
            g.setColour (theme::bg.withAlpha (0.4f));
            g.fillRect (0, getHeight() - 1, getWidth(), 1);

            // Número de pista (caja naranja)
            g.setColour (theme::accent2);
            g.fillRect (numBox);
            g.setColour (theme::bg);
            g.setFont (12.0f);
            g.drawText (juce::String (index + 1), numBox, juce::Justification::centred, false);

            // Volumen en dB (caja turquesa)
            const float gain = engine.tracks[(size_t) index].gain.load();
            const float db = juce::Decibels::gainToDecibels (gain, -60.0f);
            const juce::String dbText = db <= -59.5f ? juce::String ("-inf") : juce::String (db, 1);

            g.setColour (juce::Colour (0xff22b5d6));
            g.fillRect (dbBox);
            g.setColour (theme::bg);
            g.setFont (10.5f);
            g.drawText (dbText, dbBox, juce::Justification::centred, false);

            // Medidor
            drawVMeter (g, juce::Rectangle<float> ((float) getWidth() - 8.0f, 4.0f, 4.0f, (float) getHeight() - 8.0f),
                        engine.tracks[(size_t) index].peak.load(), juce::Colours::white);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (6, 3);
            r.removeFromRight (10);

            auto top = r.removeFromTop (18);
            soloBtn.setBounds (top.removeFromRight (22));
            top.removeFromRight (2);
            muteBtn.setBounds (top.removeFromRight (22));
            top.removeFromRight (3);
            numBox = top.removeFromRight (24);
            top.removeFromRight (4);
            nameLabel.setBounds (top);

            r.removeFromTop (2);
            dbBox = r.removeFromRight (44);
            r.removeFromRight (4);
            volume.setBounds (r);
        }

    private:
        int index;
        AudioEngine& engine;
        Project& project;

        juce::Label nameLabel;
        juce::TextButton muteBtn, soloBtn;
        juce::Slider volume;
        juce::Rectangle<int> numBox, dbBox;
    };

    //==============================================================================
    class PlaylistView : public juce::Component,
                         public juce::DragAndDropTarget,
                         public juce::FileDragAndDropTarget
    {
    public:
        std::function<void (const juce::String&)> onStatus;
        std::function<void (int)> onEditPattern;     // recibe el id del clip de patrón

        PlaylistView (Project& p, AudioEngine& e, SampleLibrary& lib)
            : project (p), engine (e), library (lib)
        {
            setWantsKeyboardFocus (true);

            for (int i = 0; i < kNumTracks; ++i)
            {
                headers.add (new TrackHeader (i, engine, project));
                addAndMakeVisible (headers.getLast());
            }
        }

        int getSelectedClipId() const noexcept { return selectedId; }

        void syncHeaders()
        {
            for (auto* h : headers)
                h->refreshLive();

            selectedId = -1;
            commit();
        }

        void scrollToStart()
        {
            scrollBeat = 0.0;
            repaint();
        }

        // Lo llama el temporizador de la ventana (unas 30 veces por segundo).
        void tick()
        {
            if (engine.isPlaying())
            {
                const double head = engine.getPositionBeats();
                const double visible = (double) (getWidth() - headerW) / ppb;

                if (head > scrollBeat + visible - 1.0 || head < scrollBeat)
                {
                    scrollBeat = std::max (0.0, head - 1.0);
                    clampScroll();
                }
            }

            for (auto* h : headers)
            {
                h->refreshLive();
                h->repaint();
            }

            repaint();
        }

        //==============================================================================
        void resized() override
        {
            trackH = juce::jlimit (38.0f, 90.0f, (float) (getHeight() - rulerH) / (float) kNumTracks);

            for (int i = 0; i < headers.size(); ++i)
                headers[i]->setBounds (0, rulerH + (int) ((float) i * trackH), headerW, (int) trackH);

            clampScroll();
        }

        void paint (juce::Graphics& g) override
        {
            const int w = getWidth();
            const int h = getHeight();
            const double bpmNow = engine.bpm.load();

            g.fillAll (theme::bg);

            const double visibleBeats = (double) (w - headerW) / ppb;
            const double lastBeat = scrollBeat + visibleBeats;

            // ---- carriles, rejilla y clips
            {
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (headerW, rulerH, w - headerW, h - rulerH);

                for (int t = 0; t < kNumTracks; ++t)
                {
                    const float y = (float) rulerH + (float) t * trackH;
                    g.setColour (t % 2 == 0 ? theme::lane : theme::laneAlt);
                    g.fillRect ((float) headerW, y, (float) (w - headerW), trackH);
                }

                // Zona más allá del final
                const float endX = beatToX ((double) (kTotalBars * kBeatsPerBar));

                if (endX < (float) w)
                {
                    g.setColour (juce::Colours::black.withAlpha (0.35f));
                    g.fillRect (endX, (float) rulerH, (float) w - endX, (float) (h - rulerH));
                }

                // Rejilla
                const int firstB = (int) std::floor (scrollBeat);
                const int lastB = (int) std::ceil (lastBeat);

                for (int b = firstB; b <= lastB; ++b)
                {
                    const bool isBar = (b % kBeatsPerBar) == 0;

                    if (! isBar && ppb < 14.0)
                        continue;

                    g.setColour (isBar ? theme::gridBar : theme::gridBeat);
                    g.fillRect (beatToX ((double) b), (float) rulerH, 1.0f, (float) (h - rulerH));

                    if (ppb >= 70.0)
                    {
                        g.setColour (theme::gridSub);

                        for (int s = 1; s < 4; ++s)
                            g.fillRect (beatToX ((double) b + (double) s * 0.25), (float) rulerH, 1.0f, (float) (h - rulerH));
                    }
                }

                // Separadores de pista
                g.setColour (theme::line);

                for (int t = 1; t <= kNumTracks; ++t)
                    g.fillRect ((float) headerW, (float) rulerH + (float) t * trackH - 1.0f, (float) (w - headerW), 1.0f);

                // Pista bajo el cursor al arrastrar un archivo
                if (dropActive)
                {
                    g.setColour (theme::accent.withAlpha (0.10f));
                    g.fillRect ((float) headerW, (float) rulerH + (float) dropTrack * trackH, (float) (w - headerW), trackH);
                    g.setColour (theme::accent);
                    g.fillRect (beatToX (dropBeat), (float) rulerH + (float) dropTrack * trackH, 2.0f, trackH);
                }

                // Clips
                for (const auto& c : project.clips)
                {
                    const auto r = clipRect (c, bpmNow);

                    if (r.getRight() < (float) headerW || r.getX() > (float) w)
                        continue;

                    const auto col = theme::trackColour (c.track);
                    const bool selected = (c.id == selectedId);

                    g.setColour (col.withAlpha (c.isPattern() ? 0.92f : 1.0f));
                    g.fillRoundedRectangle (r, 2.0f);

                    juce::String name;

                    if (c.isPattern())
                    {
                        if (const Pattern* pat = findPatternConst (c.pattern))
                        {
                            drawPatternPreview (g, *pat, c, r);
                            name = pat->name;
                        }
                    }
                    else if (c.sample != nullptr)
                    {
                        drawWave (g, *c.sample, r);
                        name = c.sample->name;
                    }

                    g.setColour (selected ? juce::Colours::white : col.darker (0.45f));
                    g.drawRoundedRectangle (r, 2.0f, selected ? 2.0f : 1.0f);

                    g.setColour (juce::Colours::black.withAlpha (0.88f));
                    g.setFont (11.5f);
                    g.drawText (name, r.reduced (6.0f, 2.0f).withHeight (14.0f).toNearestInt(),
                                juce::Justification::centredLeft, true);
                }
            }

            // ---- regla
            {
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (headerW, 0, w - headerW, rulerH);
                g.setColour (theme::panel);
                g.fillRect (headerW, 0, w - headerW, rulerH);

                int barStep = 1;

                while (ppb * (double) kBeatsPerBar * (double) barStep < 54.0 && barStep < 64)
                    barStep *= 2;

                const int firstBar = ((int) (scrollBeat / (double) kBeatsPerBar) / barStep) * barStep;

                g.setFont (11.5f);

                for (int bar = firstBar; (double) (bar * kBeatsPerBar) <= lastBeat; bar += barStep)
                {
                    const float x = beatToX ((double) (bar * kBeatsPerBar));
                    g.setColour (theme::line.brighter (0.5f));
                    g.fillRect (x, (float) rulerH - 10.0f, 1.0f, 10.0f);
                    g.setColour (theme::textDim);
                    g.drawText (juce::String (bar + 1), (int) x + 5, 0, 48, rulerH - 2, juce::Justification::centredLeft, false);
                }

                g.setColour (theme::line);
                g.fillRect (headerW, rulerH - 1, w - headerW, 1);
            }

            // ---- esquina superior izquierda
            g.setColour (theme::panel);
            g.fillRect (0, 0, headerW, rulerH);
            g.setColour (theme::textDim);
            g.setFont (11.5f);
            g.drawText ("PLAYLIST", 14, 0, headerW - 14, rulerH, juce::Justification::centredLeft, false);
            g.setColour (theme::line);
            g.fillRect (0, rulerH - 1, headerW, 1);

            // ---- cabezal
            const float px = beatToX (engine.getPositionBeats());

            if (px >= (float) headerW && px < (float) w)
            {
                g.setColour (theme::accent);
                g.fillRect (px - 1.0f, 0.0f, 2.0f, (float) h);

                juce::Path tri;
                tri.addTriangle (px - 6.0f, 0.0f, px + 6.0f, 0.0f, px, 9.0f);
                g.fillPath (tri);
            }
        }

        //==============================================================================
        // Ratón
        void mouseMove (const juce::MouseEvent& e) override
        {
            const int hit = (e.x >= headerW && e.y >= rulerH) ? clipAt (e.position) : -1;
            bool onEdge = false;

            if (hit >= 0)
                if (auto* c = project.find (hit))
                    onEdge = c->isPattern() && e.position.x >= clipRect (*c, engine.bpm.load()).getRight() - 7.0f;

            setMouseCursor (onEdge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            grabKeyboardFocus();

            if (e.x < headerW)
                return;

            if (e.y < rulerH)
            {
                seeking = true;
                engine.seekBeats (snapBeat (xToBeat (e.position.x)));
                return;
            }

            const int hit = clipAt (e.position);
            selectedId = hit;
            dragId = -1;
            dragMode = DragMode::None;

            if (hit >= 0)
            {
                if (e.mods.isPopupMenu())
                {
                    showClipMenu (hit);
                }
                else if (auto* c = project.find (hit))
                {
                    dragId = hit;
                    dragMoved = false;
                    dragGrabBeat = xToBeat (e.position.x) - c->startBeat;

                    const bool onEdge = c->isPattern()
                                        && e.position.x >= clipRect (*c, engine.bpm.load()).getRight() - 7.0f;
                    dragMode = onEdge ? DragMode::Resize : DragMode::Move;
                }
            }

            repaint();
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (seeking)
            {
                engine.seekBeats (snapBeat (xToBeat (e.position.x)));
                return;
            }

            if (dragId < 0)
                return;

            auto* c = project.find (dragId);

            if (c == nullptr)
                return;

            const double totalBeats = (double) (kTotalBars * kBeatsPerBar);

            if (dragMode == DragMode::Resize)
            {
                const double end = std::min (totalBeats, snapBeat (xToBeat (e.position.x)));
                c->lengthBeats = std::max (snapStep(), end - c->startBeat);
            }
            else
            {
                c->startBeat = std::min (snapBeat (xToBeat (e.position.x) - dragGrabBeat), totalBeats - 1.0);
                c->track = trackAt (e.position.y);
            }

            dragMoved = true;
            repaint();
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            seeking = false;

            if (dragId >= 0 && dragMoved)
                commit();

            dragId = -1;
            dragMoved = false;
            dragMode = DragMode::None;
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (e.x < headerW || e.y < rulerH)
                return;

            const int hit = clipAt (e.position);

            if (hit >= 0)
            {
                if (auto* c = project.find (hit))
                    if (c->isPattern() && onEditPattern)
                        onEditPattern (hit);

                return;
            }

            // Carril vacío: nuevo patrón de 1 compás
            const double totalBeats = (double) (kTotalBars * kBeatsPerBar);
            const double beat = std::min (snapBeat (xToBeat (e.position.x)), totalBeats - 4.0);
            selectedId = project.addPatternClip (trackAt (e.position.y), beat, 4.0);
            commit();

            if (onStatus)
                onStatus (tx ("Patrón creado. Edita las notas en el piano roll o en el secuenciador de pasos."));

            if (onEditPattern)
                onEditPattern (selectedId);
        }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            if (e.mods.isCtrlDown() || e.mods.isCommandDown())
            {
                const double before = xToBeat (e.position.x);
                ppb = juce::jlimit (6.0, 180.0, ppb * (wheel.deltaY > 0.0f ? 1.18 : 1.0 / 1.18));
                scrollBeat = before - ((double) e.position.x - (double) headerW) / ppb;
                clampScroll();
                repaint();
                return;
            }

            const float d = wheel.deltaX != 0.0f ? wheel.deltaX : wheel.deltaY;

            if (d != 0.0f)
            {
                scrollBeat -= (d > 0.0f ? 1.0 : -1.0) * (110.0 / ppb);
                clampScroll();
                repaint();
            }
        }

        bool keyPressed (const juce::KeyPress& k) override
        {
            if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && selectedId >= 0)
            {
                deleteClip (selectedId);
                return true;
            }

            return false;
        }

        //==============================================================================
        // Arrastrar desde el explorador de TAPDAW
        bool isInterestedInDragSource (const SourceDetails& d) override
        {
            return d.description.isString() && juce::File (d.description.toString()).existsAsFile();
        }

        void itemDragEnter (const SourceDetails& d) override { updateDropHint (d.localPosition.toFloat()); }
        void itemDragMove  (const SourceDetails& d) override { updateDropHint (d.localPosition.toFloat()); }
        void itemDragExit  (const SourceDetails&) override   { dropActive = false; repaint(); }

        void itemDropped (const SourceDetails& d) override
        {
            dropActive = false;
            addClipFromFile (juce::File (d.description.toString()), d.localPosition.toFloat());
            repaint();
        }

        //==============================================================================
        // Arrastrar desde el Explorador de Windows
        bool isInterestedInFileDrag (const juce::StringArray& files) override
        {
            for (const auto& f : files)
                if (juce::File (f).existsAsFile())
                    return true;

            return false;
        }

        void fileDragMove (const juce::StringArray&, int x, int y) override { updateDropHint ({ (float) x, (float) y }); }
        void fileDragExit (const juce::StringArray&) override { dropActive = false; repaint(); }

        void filesDropped (const juce::StringArray& files, int x, int y) override
        {
            dropActive = false;
            juce::Point<float> where { (float) x, (float) y };

            for (const auto& f : files)
            {
                if (addClipFromFile (juce::File (f), where) && selectedId >= 0)
                {
                    if (auto* c = project.find (selectedId))
                        where.x = beatToX (c->startBeat + project.clipLength (*c, engine.bpm.load()));
                }
            }

            repaint();
        }

    private:
        static constexpr int headerW = 170;
        static constexpr int rulerH = 30;

        enum class DragMode { None, Move, Resize };

        //==============================================================================
        float beatToX (double beat) const { return (float) headerW + (float) ((beat - scrollBeat) * ppb); }
        double xToBeat (float x) const { return scrollBeat + ((double) x - (double) headerW) / ppb; }

        int trackAt (float y) const
        {
            return juce::jlimit (0, kNumTracks - 1, (int) std::floor (((double) y - (double) rulerH) / (double) trackH));
        }

        double snapDivision() const { return ppb >= 90.0 ? 4.0 : (ppb >= 36.0 ? 2.0 : 1.0); }
        double snapStep() const { return 1.0 / snapDivision(); }

        double snapBeat (double b) const
        {
            const double d = snapDivision();
            return std::max (0.0, std::floor (b * d + 0.5) / d);
        }

        void clampScroll()
        {
            const double visible = (double) std::max (1, getWidth() - headerW) / ppb;
            const double maxScroll = std::max (0.0, (double) (kTotalBars * kBeatsPerBar) - visible);
            scrollBeat = juce::jlimit (0.0, maxScroll, scrollBeat);
        }

        const Pattern* findPatternConst (int id) const
        {
            for (const auto& p : project.patterns)
                if (p.id == id)
                    return &p;

            return nullptr;
        }

        juce::Rectangle<float> clipRect (const Clip& c, double bpmNow) const
        {
            const float x = beatToX (c.startBeat);
            const float w = (float) (project.clipLength (c, bpmNow) * ppb);
            return { x, (float) rulerH + (float) c.track * trackH + 3.0f, std::max (w, 3.0f), trackH - 7.0f };
        }

        int clipAt (juce::Point<float> p) const
        {
            const double bpmNow = engine.bpm.load();

            for (size_t k = project.clips.size(); k-- > 0;)
            {
                const auto& c = project.clips[k];

                if (clipRect (c, bpmNow).contains (p))
                    return c.id;
            }

            return -1;
        }

        void drawWave (juce::Graphics& g, const Sample& s, juce::Rectangle<float> r) const
        {
            const auto vis = r.getIntersection (juce::Rectangle<float> ((float) headerW, r.getY(),
                                                                        (float) (getWidth() - headerW), r.getHeight()));

            if (vis.isEmpty() || s.peaks.empty())
                return;

            const float mid = r.getCentreY() + 7.0f;
            const float maxHalf = (r.getHeight() - 22.0f) * 0.5f;

            if (maxHalf < 2.0f)
                return;

            const int np = (int) s.peaks.size();
            const int x0 = (int) std::floor (vis.getX());
            const int x1 = (int) std::ceil (vis.getRight());

            g.setColour (juce::Colours::black.withAlpha (0.78f));

            for (int x = x0; x < x1; ++x)
            {
                const double f0 = ((double) x - (double) r.getX()) / (double) r.getWidth();
                const double f1 = ((double) x + 1.0 - (double) r.getX()) / (double) r.getWidth();
                const int i0 = juce::jlimit (0, np - 1, (int) (f0 * (double) np));
                const int i1 = juce::jlimit (i0 + 1, np, (int) std::ceil (f1 * (double) np));

                float pk = 0.0f;

                for (int i = i0; i < i1; ++i)
                    pk = std::max (pk, s.peaks[(size_t) i]);

                const float a = std::max (1.0f, pk * maxHalf);
                g.fillRect ((float) x, mid - a, 1.0f, a * 2.0f);
            }
        }

        // Miniatura de las notas del patrón (repetida a lo largo del clip)
        void drawPatternPreview (juce::Graphics& g, const Pattern& pat, const Clip& c, juce::Rectangle<float> r) const
        {
            const float areaTop = r.getY() + 18.0f;
            const float areaH = r.getHeight() - 22.0f;

            if (pat.lengthBeats <= 0.0 || areaH < 4.0f)
                return;

            // Marcas donde el patrón vuelve a empezar
            g.setColour (theme::bg.withAlpha (0.35f));

            for (double off = pat.lengthBeats; off < c.lengthBeats; off += pat.lengthBeats)
                g.fillRect (beatToX (c.startBeat + off), r.getY() + 3.0f, 1.0f, r.getHeight() - 6.0f);

            if (pat.notes.empty())
                return;

            int lo = 127, hi = 0;

            for (const auto& n : pat.notes)
            {
                lo = std::min (lo, n.pitch);
                hi = std::max (hi, n.pitch);
            }

            if (hi - lo < 6)
            {
                const int mid = (hi + lo) / 2;
                lo = mid - 3;
                hi = mid + 3;
            }

            const float rowH = areaH / (float) (hi - lo + 1);
            g.setColour (juce::Colours::black.withAlpha (0.75f));

            for (double off = 0.0; off < c.lengthBeats; off += pat.lengthBeats)
            {
                for (const auto& n : pat.notes)
                {
                    const double s = off + n.start;

                    if (s >= c.lengthBeats)
                        continue;

                    const double e = std::min (off + n.start + n.length, c.lengthBeats);
                    const float x0 = beatToX (c.startBeat + s);
                    const float x1 = beatToX (c.startBeat + e);

                    if (x1 < (float) headerW || x0 > (float) getWidth())
                        continue;

                    g.fillRect (x0, areaTop + (float) (hi - n.pitch) * rowH,
                                std::max (1.5f, x1 - x0 - 0.5f), std::max (1.5f, rowH - 0.5f));
                }
            }
        }

        void updateDropHint (juce::Point<float> p)
        {
            dropActive = true;
            dropBeat = snapBeat (xToBeat (p.x));
            dropTrack = trackAt (p.y);
            repaint();
        }

        bool addClipFromFile (const juce::File& file, juce::Point<float> where)
        {
            juce::String err;
            const Sample* s = library.get (file, err);

            if (s == nullptr)
            {
                if (onStatus)
                    onStatus (err);

                return false;
            }

            const double beat = std::min (snapBeat (xToBeat (where.x)), (double) (kTotalBars * kBeatsPerBar) - 1.0);
            selectedId = project.add (trackAt (where.y), beat, s);
            commit();

            if (onStatus)
                onStatus (tx ("Añadido: ") + s->name + "  (" + juce::String (s->seconds(), 1) + " s)");

            return true;
        }

        void showClipMenu (int clipId)
        {
            const Clip* c = project.find (clipId);
            const bool isPat = c != nullptr && c->isPattern();

            juce::PopupMenu m;

            if (isPat)
                m.addItem (3, tx ("Editar patrón"));

            m.addItem (1, isPat ? tx ("Duplicar (comparte el patrón)") : juce::String ("Duplicar"));

            if (isPat)
                m.addItem (4, tx ("Duplicar como patrón nuevo"));

            m.addItem (2, "Eliminar");

            m.showMenuAsync (juce::PopupMenu::Options(),
                             [safe = juce::Component::SafePointer<PlaylistView> (this), clipId] (int result)
                             {
                                 if (auto* self = safe.getComponent())
                                     self->menuChoice (result, clipId);
                             });
        }

        void menuChoice (int result, int clipId)
        {
            if (result == 1)       duplicateClip (clipId, false);
            else if (result == 4)  duplicateClip (clipId, true);
            else if (result == 2)  deleteClip (clipId);
            else if (result == 3 && onEditPattern) onEditPattern (clipId);
        }

        void duplicateClip (int id, bool newPattern)
        {
            auto* c = project.find (id);

            if (c == nullptr)
                return;

            const double total = (double) (kTotalBars * kBeatsPerBar) - 1.0;
            const double start = std::min (std::ceil (c->startBeat + project.clipLength (*c, engine.bpm.load())), total);
            const int track = c->track;

            if (c->isPattern())
            {
                const double len = c->lengthBeats;
                const int patId = newPattern ? project.clonePattern (c->pattern) : c->pattern;
                selectedId = project.addPatternClip (track, start, len, patId);
            }
            else
            {
                selectedId = project.add (track, start, c->sample);
            }

            commit();
        }

        void deleteClip (int id)
        {
            project.remove (id);

            if (selectedId == id)
                selectedId = -1;

            commit();
        }

        void commit()
        {
            publishProject (project, engine);
            repaint();
        }

        //==============================================================================
        Project& project;
        AudioEngine& engine;
        SampleLibrary& library;

        juce::OwnedArray<TrackHeader> headers;

        double ppb = 44.0;          // píxeles por pulso
        double scrollBeat = 0.0;    // pulso que se ve a la izquierda
        float trackH = 64.0f;

        int selectedId = -1;
        int dragId = -1;
        DragMode dragMode = DragMode::None;
        double dragGrabBeat = 0.0;
        bool dragMoved = false;
        bool seeking = false;

        bool dropActive = false;
        double dropBeat = 0.0;
        int dropTrack = 0;
    };
}
