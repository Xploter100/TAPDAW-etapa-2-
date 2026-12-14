// TAPDAW - por TAPELAB
// Mezclador: un canal por pista + master. Cada canal tiene 4 ranuras de efectos,
// panorama, mute/solo, fader y medidor. A la derecha se editan los parámetros del
// efecto seleccionado.
//  - Ranura vacía: clic para elegir un efecto.  Ranura con efecto: clic = editar,
//    clic derecho = cambiar o quitar el efecto.
#pragma once

#include "Common.h"
#include "Theme.h"
#include "Widgets.h"
#include "Engine.h"
#include "Project.h"
#include "Knob.h"

namespace tap
{
    // Botón de ranura: el clic derecho abre el menú de efectos.
    class FxSlotButton : public juce::TextButton
    {
    public:
        std::function<void()> onSecondary;

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
            {
                if (onSecondary)
                    onSecondary();

                return;
            }

            juce::TextButton::mouseDown (e);
        }
    };

    //==============================================================================
    class ChannelStrip : public juce::Component
    {
    public:
        // index: 0..7 = pista, -1 = master
        ChannelStrip (int idx, AudioEngine& e, Project& p,
                      std::function<void (int, int)> selectFn, std::function<void()> changedFn)
            : index (idx), engine (e), project (p),
              onSelect (std::move (selectFn)), onChanged (std::move (changedFn))
        {
            nameLabel.setJustificationType (juce::Justification::centred);
            nameLabel.setColour (juce::Label::textColourId, theme::text);
            nameLabel.setFont (nameLabel.getFont().withHeight (13.0f).boldened());
            nameLabel.setInterceptsMouseClicks (false, false);
            addAndMakeVisible (nameLabel);

            for (int s = 0; s < kNumFxSlots; ++s)
            {
                auto& b = slotBtns[(size_t) s];
                b.setClickingTogglesState (false);
                b.setWantsKeyboardFocus (false);
                b.setColour (juce::TextButton::buttonOnColourId, theme::panelHi.brighter (0.5f));
                b.setColour (juce::TextButton::textColourOnId, theme::text);

                b.onClick = [this, s]
                {
                    if (engine.getEffect (index, s) == nullptr)
                        showMenu (s);
                    else
                        onSelect (index, s);
                };
                b.onSecondary = [this, s] { showMenu (s); };
                addAndMakeVisible (b);
            }

            if (index >= 0)
            {
                pan = std::make_unique<Knob> ("Pan", [this] (float v)
                {
                    engine.tracks[(size_t) index].pan.store (v * 2.0f - 1.0f);
                }, 0.5);

                pan->setFormatter ([] (double v)
                {
                    const int d = juce::roundToInt ((v - 0.5) * 200.0);
                    return d == 0 ? juce::String ("Centro")
                                  : juce::String (d < 0 ? "Izq " : "Der ") + juce::String (std::abs (d));
                });
                addAndMakeVisible (*pan);

                muteBtn.setButtonText ("M");
                muteBtn.setClickingTogglesState (true);
                muteBtn.setColour (juce::TextButton::buttonOnColourId, theme::danger);
                muteBtn.setWantsKeyboardFocus (false);
                muteBtn.onClick = [this] { engine.tracks[(size_t) index].mute.store (muteBtn.getToggleState()); };
                addAndMakeVisible (muteBtn);

                soloBtn.setButtonText ("S");
                soloBtn.setClickingTogglesState (true);
                soloBtn.setColour (juce::TextButton::buttonOnColourId, theme::accent2);
                soloBtn.setWantsKeyboardFocus (false);
                soloBtn.onClick = [this] { engine.tracks[(size_t) index].solo.store (soloBtn.getToggleState()); };
                addAndMakeVisible (soloBtn);
            }

            fader.setSliderStyle (juce::Slider::LinearVertical);
            fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            fader.setRange (0.0, index >= 0 ? 1.25 : 1.0, 0.001);
            fader.setDoubleClickReturnValue (true, 0.8);
            fader.setColour (juce::Slider::trackColourId, index >= 0 ? theme::trackColour (index) : theme::accent);
            fader.setWantsKeyboardFocus (false);
            fader.onValueChange = [this]
            {
                if (index >= 0)
                    engine.tracks[(size_t) index].gain.store ((float) fader.getValue());
                else
                    engine.masterGain.store ((float) fader.getValue());
            };
            addAndMakeVisible (fader);

            refreshLive();
        }

        void setSelectedSlot (int slot)    // -1 = ninguna
        {
            for (int s = 0; s < kNumFxSlots; ++s)
                slotBtns[(size_t) s].setToggleState (s == slot, juce::dontSendNotification);
        }

        void refreshLive()
        {
            const juce::String name = index >= 0 ? project.trackNames[(size_t) index] : juce::String ("MASTER");

            if (nameLabel.getText() != name)
                nameLabel.setText (name, juce::dontSendNotification);

            if (! fader.isMouseButtonDown())
                fader.setValue (index >= 0 ? (double) engine.tracks[(size_t) index].gain.load()
                                           : (double) engine.masterGain.load(),
                                juce::dontSendNotification);

            if (index >= 0)
            {
                const auto& ts = engine.tracks[(size_t) index];
                muteBtn.setToggleState (ts.mute.load(), juce::dontSendNotification);
                soloBtn.setToggleState (ts.solo.load(), juce::dontSendNotification);
                pan->setValue ((double) (ts.pan.load() + 1.0f) * 0.5);
            }

            for (int s = 0; s < kNumFxSlots; ++s)
            {
                auto& b = slotBtns[(size_t) s];
                const Effect* fx = engine.getEffect (index, s);
                const FxSlot* slot = engine.slotRef (index, s);
                const bool bypassed = slot != nullptr && slot->bypass.load();

                const juce::String text = fx != nullptr ? tx (effectInfo (fx->kind()).name) : juce::String ("+");

                if (b.getButtonText() != text)
                    b.setButtonText (text);

                const auto colour = fx == nullptr ? theme::textDim
                                                  : (bypassed ? theme::textDim.darker (0.3f) : theme::text);
                b.setColour (juce::TextButton::textColourOffId, colour);
            }
        }

        void paint (juce::Graphics& g) override
        {
            g.setColour (theme::panel);
            g.fillRect (getLocalBounds());
            g.setColour (theme::line);
            g.fillRect (getWidth() - 1, 0, 1, getHeight());

            if (index >= 0)
            {
                g.setColour (theme::trackColour (index));
                g.fillRect (0, 0, getWidth() - 1, 3);
                drawVMeter (g, meterArea, engine.tracks[(size_t) index].peak.load(), theme::trackColour (index));
            }
            else
            {
                g.setColour (theme::accent);
                g.fillRect (0, 0, getWidth() - 1, 3);
                auto a = meterArea.withWidth (meterArea.getWidth() * 0.5f - 1.0f);
                drawVMeter (g, a, engine.peakL.load(), theme::accent);
                drawVMeter (g, a.translated (meterArea.getWidth() * 0.5f + 1.0f, 0.0f), engine.peakR.load(), theme::accent);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (5, 6);
            nameLabel.setBounds (r.removeFromTop (20));
            r.removeFromTop (4);

            for (int s = 0; s < kNumFxSlots; ++s)
                slotBtns[(size_t) s].setBounds (r.removeFromTop (24).reduced (0, 1));

            r.removeFromTop (4);

            if (pan != nullptr)
            {
                pan->setBounds (r.removeFromTop (54));

                auto ms = r.removeFromTop (24);
                muteBtn.setBounds (ms.removeFromLeft (ms.getWidth() / 2).reduced (1, 0));
                soloBtn.setBounds (ms.reduced (1, 0));
                r.removeFromTop (4);
            }
            else
            {
                r.removeFromTop (82);
            }

            auto meterRect = r.removeFromRight (std::max (10, r.getWidth() / 4));
            meterArea = meterRect.reduced (2, 4).toFloat();
            fader.setBounds (r);
        }

    private:
        void showMenu (int s)
        {
            onSelect (index, s);

            const Effect* cur = engine.getEffect (index, s);
            const int curKind = cur != nullptr ? (int) cur->kind() : 0;

            juce::PopupMenu m;

            for (int k = 0; k < (int) EffectKind::Count; ++k)
                m.addItem (k + 1, tx (effectInfo ((EffectKind) k).name), true, k == curKind);

            m.showMenuAsync (juce::PopupMenu::Options(),
                             [safe = juce::Component::SafePointer<ChannelStrip> (this), s] (int result)
                             {
                                 if (result <= 0)
                                     return;

                                 if (auto* self = safe.getComponent())
                                     self->chooseEffect (s, result - 1);
                             });
        }

        void chooseEffect (int s, int kind)
        {
            engine.setEffect (index, s, (EffectKind) kind);

            if (FxSlot* slot = engine.slotRef (index, s))
                slot->bypass.store (false);

            onSelect (index, s);
            refreshLive();

            if (onChanged)
                onChanged();
        }

        int index;
        AudioEngine& engine;
        Project& project;
        std::function<void (int, int)> onSelect;
        std::function<void()> onChanged;

        juce::Label nameLabel;
        std::array<FxSlotButton, (size_t) kNumFxSlots> slotBtns;
        std::unique_ptr<Knob> pan;
        juce::TextButton muteBtn, soloBtn;
        juce::Slider fader;
        juce::Rectangle<float> meterArea;
    };

    //==============================================================================
    class MixerView : public juce::Component
    {
    public:
        MixerView (Project& p, AudioEngine& e)
            : project (p), engine (e)
        {
            auto select = [this] (int track, int slot) { selectSlot (track, slot); };
            auto changed = [this] { rebuildEditor(); };

            for (int i = 0; i < kNumTracks; ++i)
            {
                strips.add (new ChannelStrip (i, engine, project, select, changed));
                addAndMakeVisible (strips.getLast());
            }

            strips.add (new ChannelStrip (-1, engine, project, select, changed));
            addAndMakeVisible (strips.getLast());

            editorTitle.setColour (juce::Label::textColourId, theme::text);
            editorTitle.setFont (editorTitle.getFont().withHeight (14.0f).boldened());
            addAndMakeVisible (editorTitle);

            activeBtn.setButtonText ("Activo");
            activeBtn.setClickingTogglesState (true);
            activeBtn.setWantsKeyboardFocus (false);
            activeBtn.onClick = [this]
            {
                if (FxSlot* slot = currentSlot())
                    slot->bypass.store (! activeBtn.getToggleState());
            };
            addAndMakeVisible (activeBtn);

            for (size_t i = 0; i < knobs.size(); ++i)
            {
                const int pi = (int) i;
                knobs[i] = std::make_unique<Knob> ("", [this, pi] (float v)
                {
                    if (Effect* fx = currentFx())
                        if (pi < effectInfo (fx->kind()).numParams)
                            fx->set (pi, v);
                }, 0.5);
                addAndMakeVisible (*knobs[i]);
            }

            rebuildEditor();
        }

        void selectSlot (int track, int slot)
        {
            selTrack = track;
            selSlot = slot;

            for (auto* s : strips)
                s->setSelectedSlot (-1);

            if (auto* s = stripFor (track))
                s->setSelectedSlot (slot);

            rebuildEditor();
        }

        // Tras abrir un proyecto o crear uno nuevo
        void refreshAll()
        {
            for (auto* s : strips)
                s->refreshLive();

            rebuildEditor();
        }

        void tick()
        {
            for (auto* s : strips)
            {
                s->refreshLive();
                s->repaint();
            }

            Effect* fx = currentFx();

            if (fx != shownFx)
            {
                rebuildEditor();
            }
            else if (fx != nullptr)
            {
                const int n = effectInfo (fx->kind()).numParams;

                for (int i = 0; i < n; ++i)
                    knobs[(size_t) i]->setValue ((double) fx->get (i));
            }
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::bg);

            const auto ed = editorArea();
            g.setColour (theme::panel);
            g.fillRect (ed);
            g.setColour (theme::line);
            g.fillRect (ed.getX(), 0, 1, getHeight());

            if (shownFx == nullptr)
            {
                g.setColour (theme::textDim);
                g.setFont (13.0f);
                g.drawText (tx ("Pulsa una ranura «+» de un canal para añadir un efecto."),
                            ed.reduced (16), juce::Justification::centred, true);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            const auto ed = editorArea();
            r.removeFromRight (ed.getWidth());

            const int n = strips.size();
            const int w = r.getWidth() / std::max (1, n);

            for (int i = 0; i < n; ++i)
                strips[i]->setBounds (r.removeFromLeft (w));

            auto e = ed.reduced (16, 12);
            auto top = e.removeFromTop (28);
            activeBtn.setBounds (top.removeFromRight (80));
            editorTitle.setBounds (top);
            e.removeFromTop (8);

            const int cw = e.getWidth() / 3;
            const int ch = std::min (96, e.getHeight() / 2);

            for (size_t i = 0; i < knobs.size(); ++i)
            {
                const int col = (int) i % 3;
                const int row = (int) i / 3;
                knobs[i]->setBounds (e.getX() + col * cw, e.getY() + row * ch, cw, ch);
            }
        }

    private:
        // -2 = nada seleccionado (no debe confundirse con el master, que es -1)
        Effect* currentFx() { return selTrack >= -1 ? engine.getEffect (selTrack, selSlot) : nullptr; }
        FxSlot* currentSlot() { return selTrack >= -1 ? engine.slotRef (selTrack, selSlot) : nullptr; }

        juce::Rectangle<int> editorArea() const
        {
            const int w = std::min (300, std::max (240, getWidth() / 4));
            return { getWidth() - w, 0, w, getHeight() };
        }

        ChannelStrip* stripFor (int track)
        {
            if (track >= 0 && track < kNumTracks)
                return strips[track];

            if (track == -1)
                return strips[kNumTracks];

            return nullptr;
        }

        void rebuildEditor()
        {
            Effect* fx = currentFx();
            shownFx = fx;

            const bool has = fx != nullptr;
            editorTitle.setVisible (has);
            activeBtn.setVisible (has);

            for (auto& k : knobs)
                k->setVisible (false);

            if (has)
            {
                const auto& info = effectInfo (fx->kind());
                const juce::String where = selTrack >= 0 ? project.trackNames[(size_t) selTrack] : juce::String ("Master");

                editorTitle.setText (where + "  -  " + tx (info.name), juce::dontSendNotification);

                if (const FxSlot* slot = currentSlot())
                    activeBtn.setToggleState (! slot->bypass.load(), juce::dontSendNotification);

                for (int i = 0; i < info.numParams && i < (int) knobs.size(); ++i)
                {
                    knobs[(size_t) i]->setLabelText (tx (info.paramNames[i]));
                    knobs[(size_t) i]->setValue ((double) fx->get (i));
                    knobs[(size_t) i]->setVisible (true);
                }
            }

            repaint();
        }

        Project& project;
        AudioEngine& engine;

        juce::OwnedArray<ChannelStrip> strips;
        juce::Label editorTitle;
        juce::TextButton activeBtn;
        std::array<std::unique_ptr<Knob>, 6> knobs;

        int selTrack = -2;          // -2 = nada seleccionado, -1 = master
        int selSlot = 0;
        Effect* shownFx = nullptr;
    };
}
