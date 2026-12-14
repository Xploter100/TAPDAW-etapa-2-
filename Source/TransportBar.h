// TAPDAW - por TAPELAB
// Barra superior: logo, reproducir/pausa, detener, metrónomo, tempo,
// posición, volumen general con medidores y botones de proyecto.
#pragma once

#include "Common.h"
#include "Theme.h"
#include "Widgets.h"
#include "VinylLogo.h"
#include "Engine.h"

namespace tap
{
    class TransportBar : public juce::Component
    {
    public:
        std::function<void()> onPlayToggle, onStop, onNew, onOpen, onSave, onAudioSettings;

        explicit TransportBar (AudioEngine& e)
            : engine (e),
              playBtn (IconButton::Kind::Play),
              stopBtn (IconButton::Kind::Stop),
              metroBtn (IconButton::Kind::Metronome)
        {
            playBtn.setTooltip ("Reproducir / pausa (Espacio)");
            playBtn.onClick = [this] { if (onPlayToggle) onPlayToggle(); };
            addAndMakeVisible (playBtn);

            stopBtn.setTooltip ("Detener y volver al inicio");
            stopBtn.onClick = [this] { if (onStop) onStop(); };
            addAndMakeVisible (stopBtn);

            metroBtn.setClickingTogglesState (true);
            metroBtn.setTooltip (tx ("Metrónomo"));
            metroBtn.onClick = [this] { engine.metronome.store (metroBtn.getToggleState()); };
            addAndMakeVisible (metroBtn);

            bpm.setSliderStyle (juce::Slider::LinearBar);
            bpm.setTextBoxStyle (juce::Slider::TextBoxRight, false, 90, 22);
            bpm.setRange (40.0, 300.0, 0.01);
            bpm.setNumDecimalPlacesToDisplay (2);
            bpm.setTextValueSuffix (" BPM");
            bpm.setValue (engine.bpm.load(), juce::dontSendNotification);
            bpm.setColour (juce::Slider::trackColourId, theme::panelHi.brighter (0.12f));
            bpm.setColour (juce::Slider::backgroundColourId, theme::bg);
            bpm.setWantsKeyboardFocus (false);
            bpm.setMouseClickGrabsKeyboardFocus (false);
            bpm.onValueChange = [this] { engine.bpm.store (bpm.getValue()); };
            addAndMakeVisible (bpm);

            master.setSliderStyle (juce::Slider::LinearHorizontal);
            master.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            master.setRange (0.0, 1.0, 0.001);
            master.setValue ((double) engine.masterGain.load(), juce::dontSendNotification);
            master.setDoubleClickReturnValue (true, 0.8);
            master.setWantsKeyboardFocus (false);
            master.setMouseClickGrabsKeyboardFocus (false);
            master.onValueChange = [this] { engine.masterGain.store ((float) master.getValue()); };
            addAndMakeVisible (master);

            setupButton (newBtn,   "Nuevo",    [this] { if (onNew) onNew(); });
            setupButton (openBtn,  "Abrir",    [this] { if (onOpen) onOpen(); });
            setupButton (saveBtn,  "Guardar",  [this] { if (onSave) onSave(); });
            setupButton (audioBtn, "Audio",    [this] { if (onAudioSettings) onAudioSettings(); });
        }

        void setPlaying (bool p)
        {
            if (playBtn.getToggleState() != p)
                playBtn.setToggleState (p, juce::dontSendNotification);
        }

        void syncFromEngine()
        {
            bpm.setValue (engine.bpm.load(), juce::dontSendNotification);
            master.setValue ((double) engine.masterGain.load(), juce::dontSendNotification);
            metroBtn.setToggleState (engine.metronome.load(), juce::dontSendNotification);
        }

        void tick() { repaint(); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::panel);
            g.setColour (theme::line);
            g.fillRect (0, getHeight() - 1, getWidth(), 1);

            // Logo: disco de vinilo (la etiqueta gira con la reproducción) + nombre
            auto logo = logoArea;
            const auto disc = logo.removeFromLeft (46).withSizeKeepingCentre (44, 44).toFloat();
            drawVinyl (g, disc, (float) (engine.getPositionBeats() * juce::MathConstants<double>::halfPi));
            logo.removeFromLeft (10);

            g.setColour (theme::accent);
            g.setFont (g.getCurrentFont().withHeight (22.0f).boldened());
            g.drawText ("TAPDAW", logo.removeFromTop (30), juce::Justification::centredLeft, false);
            g.setColour (theme::textDim);
            g.setFont (g.getCurrentFont().withHeight (11.0f));
            g.drawText ("por TAPELAB", logo, juce::Justification::topLeft, false);

            // Pantalla de posición
            g.setColour (theme::bg);
            g.fillRoundedRectangle (timeArea.toFloat(), 8.0f);
            g.setColour (theme::line);
            g.drawRoundedRectangle (timeArea.toFloat().reduced (0.5f), 8.0f, 1.0f);

            const double beats = engine.getPositionBeats();
            const int bar = (int) (beats / (double) kBeatsPerBar) + 1;
            const int beat = (int) std::fmod (beats, (double) kBeatsPerBar) + 1;
            const int ticks = (int) ((beats - std::floor (beats)) * 100.0);
            const juce::String t = juce::String::formatted ("%03d:%d:%02d", bar, beat, ticks);

            g.setColour (theme::text);
            g.setFont (g.getCurrentFont().withHeight (26.0f).boldened());
            constexpr int cell = 17;
            const int totalW = t.length() * cell;
            int x = timeArea.getX() + (timeArea.getWidth() - totalW) / 2;

            for (int i = 0; i < t.length(); ++i)
            {
                g.drawText (juce::String::charToString (t[i]), x, timeArea.getY(), cell, timeArea.getHeight(),
                            juce::Justification::centred, false);
                x += cell;
            }

            // Volumen general y medidores
            g.setColour (theme::textDim);
            g.setFont (g.getCurrentFont().withHeight (10.5f));
            g.drawText ("VOLUMEN", masterArea.withHeight (14), juce::Justification::centredLeft, false);

            const auto meters = masterArea.withTrimmedTop (34).toFloat();
            drawHMeter (g, meters.withHeight (4.0f), engine.peakL.load());
            drawHMeter (g, meters.withHeight (4.0f).translated (0.0f, 7.0f), engine.peakR.load());
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (14, 8);

            logoArea = r.removeFromLeft (160);
            r.removeFromLeft (10);

            const int bw = 46;
            auto transportRow = r.removeFromLeft (bw * 3 + 12);
            playBtn.setBounds (transportRow.removeFromLeft (bw).withSizeKeepingCentre (bw, 44));
            transportRow.removeFromLeft (6);
            stopBtn.setBounds (transportRow.removeFromLeft (bw).withSizeKeepingCentre (bw, 44));
            transportRow.removeFromLeft (6);
            metroBtn.setBounds (transportRow.removeFromLeft (bw).withSizeKeepingCentre (bw, 44));

            r.removeFromLeft (14);
            timeArea = r.removeFromLeft (140).withSizeKeepingCentre (140, 44);
            r.removeFromLeft (10);
            bpm.setBounds (r.removeFromLeft (150).withSizeKeepingCentre (150, 32));
            r.removeFromLeft (14);

            // Botones de proyecto, a la derecha
            const int cell = 74;
            const int bh = 32;
            auto right = r.removeFromRight (cell * 4);
            newBtn.setBounds   (right.removeFromLeft (cell).reduced (3, 0).withSizeKeepingCentre (68, bh));
            openBtn.setBounds  (right.removeFromLeft (cell).reduced (3, 0).withSizeKeepingCentre (68, bh));
            saveBtn.setBounds  (right.removeFromLeft (cell).reduced (3, 0).withSizeKeepingCentre (68, bh));
            audioBtn.setBounds (right.removeFromLeft (cell).reduced (3, 0).withSizeKeepingCentre (68, bh));

            // Volumen general en el espacio que queda (hasta 160 px)
            auto m = r.removeFromLeft (std::max (0, std::min (r.getWidth(), 160)));
            masterArea = m.withSizeKeepingCentre (m.getWidth(), 46);
            master.setBounds (masterArea.withTrimmedTop (14).withHeight (20));
        }

    private:
        template <typename Fn>
        void setupButton (juce::TextButton& b, const juce::String& label, Fn fn)
        {
            b.setButtonText (label);
            b.setWantsKeyboardFocus (false);
            b.setMouseClickGrabsKeyboardFocus (false);
            b.onClick = std::move (fn);
            addAndMakeVisible (b);
        }

        AudioEngine& engine;

        IconButton playBtn, stopBtn, metroBtn;
        juce::Slider bpm, master;
        juce::TextButton newBtn, openBtn, saveBtn, audioBtn;

        juce::Rectangle<int> logoArea, timeArea, masterArea;
    };
}
