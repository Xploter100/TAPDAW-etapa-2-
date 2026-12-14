// TAPDAW - por TAPELAB
// Componente principal: barra de transporte, explorador, playlist y un panel inferior
// con pestañas (piano roll, secuenciador de pasos, mezclador). También guarda y abre
// proyectos (.tapdaw).
#pragma once

#include "Common.h"
#include "Theme.h"
#include "Sample.h"
#include "Engine.h"
#include "Project.h"
#include "TransportBar.h"
#include "BrowserPanel.h"
#include "PlaylistView.h"
#include "PianoRollView.h"
#include "StepSeqView.h"
#include "MixerView.h"

namespace tap
{
    // Barra fina que se arrastra para cambiar la altura del panel inferior.
    class DockSplitter : public juce::Component
    {
    public:
        std::function<void (int)> onDrag;     // desplazamiento vertical en píxeles

        DockSplitter() { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }

        void paint (juce::Graphics& g) override
        {
            g.setColour (isMouseOverOrDragging() ? theme::line.brighter (0.5f) : theme::line);
            g.fillRect (getLocalBounds());
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { lastY = e.getScreenY(); }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            const int y = e.getScreenY();

            if (onDrag)
                onDrag (y - lastY);

            lastY = y;
        }

    private:
        int lastY = 0;
    };

    //==============================================================================
    class MainComponent : public juce::Component,
                          public juce::DragAndDropContainer,
                          private juce::Timer
    {
    public:
        MainComponent()
            : transport (engine),
              playlist (project, engine, library),
              pianoRoll (project, engine),
              stepSeq (project, engine),
              mixer (project, engine)
        {
            setWantsKeyboardFocus (true);

            addAndMakeVisible (transport);
            addAndMakeVisible (browser);
            addAndMakeVisible (playlist);
            addAndMakeVisible (pianoRoll);
            addAndMakeVisible (stepSeq);
            addAndMakeVisible (mixer);
            addAndMakeVisible (splitter);

            setupTab (tabRoll,  "Piano roll", Tab::Roll);
            setupTab (tabSteps, "Pasos",      Tab::Steps);
            setupTab (tabMixer, "Mezclador",  Tab::Mixer);

            status.setColour (juce::Label::textColourId, theme::textDim);
            status.setColour (juce::Label::backgroundColourId, theme::panel);
            status.setFont (status.getFont().withHeight (12.0f));
            status.setBorderSize (juce::BorderSize<int> (0, 14, 0, 14));
            addAndMakeVisible (status);

            splitter.onDrag = [this] (int dy)
            {
                dockH -= dy;
                resized();
            };

            transport.onPlayToggle    = [this] { engine.togglePlay(); };
            transport.onStop          = [this] { engine.stopAndRewind(); playlist.scrollToStart(); };
            transport.onNew           = [this] { newProject(); };
            transport.onOpen          = [this] { openProject(); };
            transport.onSave          = [this] { saveProject(); };
            transport.onAudioSettings = [this] { showAudioSettings(); };

            browser.onPreview = [this] (const juce::File& f) { previewFile (f); };
            playlist.onStatus = [this] (const juce::String& s) { setStatus (s); };
            playlist.onEditPattern = [this] (int clipId) { openPattern (clipId); };

            auto start = juce::File::getSpecialLocation (juce::File::userMusicDirectory);

            if (! start.isDirectory())
                start = juce::File::getSpecialLocation (juce::File::userHomeDirectory);

            browser.setDirectory (start);

            showTab (Tab::Roll);
            setSize (1280, 780);

            const juce::String err = engine.start();

            if (err.isNotEmpty())
                setStatus ("Audio: " + err);
            else
                setStatus (tx ("Listo. Arrastra un sample a la playlist, o haz doble clic en un carril vacío para crear un patrón."));

            publishProject (project, engine);
            startTimerHz (30);
        }

        ~MainComponent() override
        {
            stopTimer();
            engine.stop();
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::bg);
            g.setColour (theme::panel);
            g.fillRect (tabBar);
            g.setColour (theme::line);
            g.fillRect (tabBar.getX(), tabBar.getBottom() - 1, tabBar.getWidth(), 1);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            transport.setBounds (r.removeFromTop (64));
            status.setBounds (r.removeFromBottom (26));
            browser.setBounds (r.removeFromLeft (270));

            dockH = juce::jlimit (150, std::max (150, r.getHeight() - 190), dockH);

            auto dock = r.removeFromBottom (dockH);
            splitter.setBounds (r.removeFromBottom (6));
            playlist.setBounds (r);

            tabBar = dock.removeFromTop (32);
            auto tabs = tabBar.reduced (8, 3);
            tabRoll.setBounds (tabs.removeFromLeft (110));
            tabs.removeFromLeft (4);
            tabSteps.setBounds (tabs.removeFromLeft (90));
            tabs.removeFromLeft (4);
            tabMixer.setBounds (tabs.removeFromLeft (110));

            pianoRoll.setBounds (dock);
            stepSeq.setBounds (dock);
            mixer.setBounds (dock);
        }

        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::spaceKey)
            {
                engine.togglePlay();
                return true;
            }

            return false;
        }

    private:
        enum class Tab { Roll, Steps, Mixer };

        void setupTab (juce::TextButton& b, const juce::String& text, Tab t)
        {
            b.setButtonText (text);
            b.setClickingTogglesState (true);
            b.setRadioGroupId (1001);
            b.setWantsKeyboardFocus (false);
            b.setMouseClickGrabsKeyboardFocus (false);
            b.onClick = [this, t] { showTab (t); };
            addAndMakeVisible (b);
        }

        void showTab (Tab t)
        {
            currentTab = t;

            pianoRoll.setVisible (t == Tab::Roll);
            stepSeq.setVisible (t == Tab::Steps);
            mixer.setVisible (t == Tab::Mixer);

            tabRoll.setToggleState (t == Tab::Roll, juce::dontSendNotification);
            tabSteps.setToggleState (t == Tab::Steps, juce::dontSendNotification);
            tabMixer.setToggleState (t == Tab::Mixer, juce::dontSendNotification);

            if (t == Tab::Mixer)
                mixer.refreshAll();
        }

        void openPattern (int clipId)
        {
            const Clip* c = project.find (clipId);

            if (c == nullptr || ! c->isPattern())
                return;

            pianoRoll.setContext (c->pattern, c->track, clipId);
            stepSeq.setContext (c->pattern, c->track, clipId);

            showTab (currentTab == Tab::Mixer ? Tab::Roll : currentTab);
        }

        void timerCallback() override
        {
            if (! focusTaken && isShowing())
            {
                grabKeyboardFocus();
                focusTaken = true;
            }

            transport.setPlaying (engine.isPlaying());
            transport.tick();
            playlist.tick();

            switch (currentTab)
            {
                case Tab::Roll:  pianoRoll.tick(); break;
                case Tab::Steps: stepSeq.tick(); break;
                case Tab::Mixer: mixer.tick(); break;
            }

            if (++infoCounter >= 10)
            {
                infoCounter = 0;
                const double mb = (double) library.totalBytes() / (1024.0 * 1024.0);
                browser.setInfo (tx ("Samples en RAM: ") + juce::String (mb, 1) + " MB");
            }
        }

        void setStatus (const juce::String& s)
        {
            status.setText (s, juce::dontSendNotification);
        }

        void previewFile (const juce::File& f)
        {
            juce::String err;
            auto s = library.load (f, err, 180.0);

            if (s == nullptr)
            {
                setStatus (err);
                return;
            }

            // Se guardan las últimas 3 previsualizaciones: el hilo de audio puede seguir
            // leyendo la anterior unos milisegundos después de cambiar de sample.
            engine.stopPreview();
            previewRing[(size_t) previewIdx] = std::move (s);
            engine.startPreview (previewRing[(size_t) previewIdx].get());
            previewIdx = (previewIdx + 1) % (int) previewRing.size();
        }

        //==============================================================================
        // Estado del mezclador y de los instrumentos
        void resetEngineState()
        {
            engine.stopAndRewind();

            for (auto& t : engine.tracks)
            {
                t.gain.store (0.8f);
                t.pan.store (0.0f);
                t.mute.store (false);
                t.solo.store (false);
                t.inst.type.store (0);
                t.inst.wave.store (1);
                t.inst.attack.store (0.02f);
                t.inst.decay.store (0.35f);
                t.inst.sustain.store (0.6f);
                t.inst.release.store (0.3f);
                t.inst.cutoff.store (0.9f);
                t.inst.resonance.store (0.1f);
            }

            for (int s = 0; s < kNumFxSlots; ++s)
            {
                for (int t = -1; t < kNumTracks; ++t)
                {
                    engine.setEffect (t, s, EffectKind::None);

                    if (FxSlot* slot = engine.slotRef (t, s))
                        slot->bypass.store (false);
                }
            }

            engine.bpm.store (120.0);
            engine.masterGain.store (0.8f);
            engine.metronome.store (false);
        }

        void refreshAllViews()
        {
            transport.syncFromEngine();
            playlist.syncHeaders();
            playlist.scrollToStart();
            pianoRoll.setContext (-1, 0, -1);
            stepSeq.setContext (-1, 0, -1);
            mixer.refreshAll();
        }

        void newProject()
        {
            resetEngineState();
            project.reset();
            currentFile = juce::File();
            refreshAllViews();
            setStatus ("Proyecto nuevo.");
        }

        //==============================================================================
        void saveProject()
        {
            if (currentFile != juce::File())
            {
                writeProject (currentFile);
                return;
            }

            chooser = std::make_unique<juce::FileChooser> (tx ("Guardar proyecto"),
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                               .getChildFile ("Proyecto.tapdaw"),
                                                           "*.tapdaw");

            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::FileChooser& fc)
                                  {
                                      auto* self = safe.getComponent();
                                      auto f = fc.getResult();

                                      if (self == nullptr || f == juce::File())
                                          return;

                                      self->writeProject (f.withFileExtension ("tapdaw"));
                                  });
        }

        void writeFx (juce::XmlElement& parent, const char* tag, int track, int slot)
        {
            Effect* fx = engine.getEffect (track, slot);
            FxSlot* sl = engine.slotRef (track, slot);

            if (fx == nullptr || sl == nullptr)
                return;

            auto* e = parent.createNewChildElement (tag);
            e->setAttribute ("slot", slot);
            e->setAttribute ("kind", (int) fx->kind());
            e->setAttribute ("bypass", sl->bypass.load() ? 1 : 0);

            const int n = effectInfo (fx->kind()).numParams;

            for (int i = 0; i < n; ++i)
                e->setAttribute ("p" + juce::String (i), (double) fx->get (i));
        }

        void readFx (const juce::XmlElement& e, int track)
        {
            const int slot = e.getIntAttribute ("slot", -1);
            const int kind = e.getIntAttribute ("kind", 0);

            if (slot < 0 || slot >= kNumFxSlots || kind <= 0 || kind >= (int) EffectKind::Count)
                return;

            Effect* fx = engine.setEffect (track, slot, (EffectKind) kind);

            if (fx == nullptr)
                return;

            const auto& info = effectInfo (fx->kind());

            for (int i = 0; i < info.numParams; ++i)
                fx->set (i, (float) e.getDoubleAttribute ("p" + juce::String (i), (double) info.defaults[i]));

            if (FxSlot* sl = engine.slotRef (track, slot))
                sl->bypass.store (e.getIntAttribute ("bypass", 0) != 0);
        }

        void writeProject (const juce::File& f)
        {
            juce::XmlElement root ("TAPDAWPROJECT");
            root.setAttribute ("version", 2);
            root.setAttribute ("bpm", engine.bpm.load());
            root.setAttribute ("master", (double) engine.masterGain.load());

            for (int s = 0; s < kNumFxSlots; ++s)
                writeFx (root, "MasterFx", -1, s);

            for (int i = 0; i < kNumTracks; ++i)
            {
                const auto& ts = engine.tracks[(size_t) i];
                auto* t = root.createNewChildElement ("Track");
                t->setAttribute ("index", i);
                t->setAttribute ("name", project.trackNames[(size_t) i]);
                t->setAttribute ("gain", (double) ts.gain.load());
                t->setAttribute ("pan", (double) ts.pan.load());
                t->setAttribute ("mute", ts.mute.load() ? 1 : 0);
                t->setAttribute ("solo", ts.solo.load() ? 1 : 0);
                t->setAttribute ("inst", ts.inst.type.load());
                t->setAttribute ("wave", ts.inst.wave.load());
                t->setAttribute ("atk", (double) ts.inst.attack.load());
                t->setAttribute ("dec", (double) ts.inst.decay.load());
                t->setAttribute ("sus", (double) ts.inst.sustain.load());
                t->setAttribute ("rel", (double) ts.inst.release.load());
                t->setAttribute ("cut", (double) ts.inst.cutoff.load());
                t->setAttribute ("res", (double) ts.inst.resonance.load());

                for (int s = 0; s < kNumFxSlots; ++s)
                    writeFx (*t, "Fx", i, s);
            }

            for (const auto& p : project.patterns)
            {
                auto* pe = root.createNewChildElement ("Pattern");
                pe->setAttribute ("id", p.id);
                pe->setAttribute ("name", p.name);
                pe->setAttribute ("length", p.lengthBeats);

                for (const auto& n : p.notes)
                {
                    auto* ne = pe->createNewChildElement ("Note");
                    ne->setAttribute ("pitch", n.pitch);
                    ne->setAttribute ("start", n.start);
                    ne->setAttribute ("len", n.length);
                    ne->setAttribute ("vel", n.velocity);
                }
            }

            for (const auto& c : project.clips)
            {
                if (c.isPattern())
                {
                    auto* e = root.createNewChildElement ("PatternClip");
                    e->setAttribute ("pattern", c.pattern);
                    e->setAttribute ("track", c.track);
                    e->setAttribute ("beat", c.startBeat);
                    e->setAttribute ("length", c.lengthBeats);
                }
                else if (c.sample != nullptr)
                {
                    auto* e = root.createNewChildElement ("Clip");
                    e->setAttribute ("file", c.sample->file.getFullPathName());
                    e->setAttribute ("track", c.track);
                    e->setAttribute ("beat", c.startBeat);
                }
            }

            if (root.writeTo (f))
            {
                currentFile = f;
                setStatus ("Guardado: " + f.getFullPathName());
            }
            else
            {
                setStatus ("No se pudo guardar el archivo.");
            }
        }

        void openProject()
        {
            chooser = std::make_unique<juce::FileChooser> (tx ("Abrir proyecto"),
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                           "*.tapdaw");

            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::FileChooser& fc)
                                  {
                                      auto* self = safe.getComponent();
                                      auto f = fc.getResult();

                                      if (self == nullptr || ! f.existsAsFile())
                                          return;

                                      self->readProject (f);
                                  });
        }

        void readProject (const juce::File& f)
        {
            auto xml = juce::parseXML (f);

            if (xml == nullptr || ! xml->hasTagName ("TAPDAWPROJECT"))
            {
                setStatus (tx ("El archivo no es un proyecto válido."));
                return;
            }

            resetEngineState();
            project.reset();

            engine.bpm.store (juce::jlimit (40.0, 300.0, xml->getDoubleAttribute ("bpm", 120.0)));
            engine.masterGain.store ((float) xml->getDoubleAttribute ("master", 0.8));

            // 1.ª pasada: pistas, efectos y patrones
            for (auto* e = xml->getFirstChildElement(); e != nullptr; e = e->getNextElement())
            {
                if (e->hasTagName ("MasterFx"))
                {
                    readFx (*e, -1);
                }
                else if (e->hasTagName ("Track"))
                {
                    const int i = e->getIntAttribute ("index", -1);

                    if (i < 0 || i >= kNumTracks)
                        continue;

                    auto& ts = engine.tracks[(size_t) i];
                    project.trackNames[(size_t) i] = e->getStringAttribute ("name", "Pista " + juce::String (i + 1));
                    ts.gain.store ((float) e->getDoubleAttribute ("gain", 0.8));
                    ts.pan.store ((float) e->getDoubleAttribute ("pan", 0.0));
                    ts.mute.store (e->getIntAttribute ("mute", 0) != 0);
                    ts.solo.store (e->getIntAttribute ("solo", 0) != 0);
                    ts.inst.type.store (e->getIntAttribute ("inst", 0) == 1 ? 1 : 0);
                    ts.inst.wave.store (juce::jlimit (0, 3, e->getIntAttribute ("wave", 1)));
                    ts.inst.attack.store ((float) e->getDoubleAttribute ("atk", 0.02));
                    ts.inst.decay.store ((float) e->getDoubleAttribute ("dec", 0.35));
                    ts.inst.sustain.store ((float) e->getDoubleAttribute ("sus", 0.6));
                    ts.inst.release.store ((float) e->getDoubleAttribute ("rel", 0.3));
                    ts.inst.cutoff.store ((float) e->getDoubleAttribute ("cut", 0.9));
                    ts.inst.resonance.store ((float) e->getDoubleAttribute ("res", 0.1));

                    for (auto* fe = e->getFirstChildElement(); fe != nullptr; fe = fe->getNextElement())
                        if (fe->hasTagName ("Fx"))
                            readFx (*fe, i);
                }
                else if (e->hasTagName ("Pattern"))
                {
                    Pattern p;
                    p.id = e->getIntAttribute ("id", 0);
                    p.name = e->getStringAttribute ("name", "Patron");
                    p.lengthBeats = juce::jlimit (4.0, 32.0, e->getDoubleAttribute ("length", 4.0));

                    for (auto* ne = e->getFirstChildElement(); ne != nullptr; ne = ne->getNextElement())
                    {
                        if (! ne->hasTagName ("Note"))
                            continue;

                        Note n;
                        n.pitch = juce::jlimit (0, 127, ne->getIntAttribute ("pitch", 60));
                        n.start = ne->getDoubleAttribute ("start", 0.0);
                        n.length = std::max (0.0625, ne->getDoubleAttribute ("len", 0.25));
                        n.velocity = juce::jlimit (1, 127, ne->getIntAttribute ("vel", 100));
                        p.notes.push_back (n);
                    }

                    project.addPatternRaw (p);
                }
            }

            // 2.ª pasada: clips
            int missing = 0;

            for (auto* e = xml->getFirstChildElement(); e != nullptr; e = e->getNextElement())
            {
                if (e->hasTagName ("Clip"))
                {
                    juce::String err;
                    const Sample* s = library.get (juce::File (e->getStringAttribute ("file")), err);

                    if (s != nullptr)
                        project.add (e->getIntAttribute ("track", 0), e->getDoubleAttribute ("beat", 0.0), s);
                    else
                        ++missing;
                }
                else if (e->hasTagName ("PatternClip"))
                {
                    const int patId = e->getIntAttribute ("pattern", -1);

                    if (project.findPattern (patId) != nullptr)
                        project.addPatternClip (e->getIntAttribute ("track", 0), e->getDoubleAttribute ("beat", 0.0),
                                                e->getDoubleAttribute ("length", 4.0), patId);
                }
            }

            currentFile = f;
            refreshAllViews();

            setStatus (missing == 0 ? "Abierto: " + f.getFileName()
                                    : "Abierto: " + f.getFileName() + "  (" + juce::String (missing) + " samples no encontrados)");
        }

        void showAudioSettings()
        {
            auto* selector = new juce::AudioDeviceSelectorComponent (engine.deviceManager, 0, 0, 0, 2,
                                                                     false, false, true, false);
            selector->setSize (520, 420);

            juce::DialogWindow::LaunchOptions o;
            o.content.setOwned (selector);
            o.dialogTitle = "Audio - TAPDAW";
            o.dialogBackgroundColour = theme::panel;
            o.escapeKeyTriggersCloseButton = true;
            o.useNativeTitleBar = true;
            o.resizable = false;
            o.launchAsync();
        }

        //==============================================================================
        SampleLibrary library;     // se declara primero: se destruye el último
        Project project;
        AudioEngine engine;

        TransportBar transport;
        BrowserPanel browser;
        PlaylistView playlist;
        PianoRollView pianoRoll;
        StepSeqView stepSeq;
        MixerView mixer;

        juce::TextButton tabRoll, tabSteps, tabMixer;
        DockSplitter splitter;
        juce::Label status;

        Tab currentTab = Tab::Roll;
        int dockH = 340;
        juce::Rectangle<int> tabBar;

        std::array<std::unique_ptr<Sample>, 3> previewRing;
        int previewIdx = 0;

        std::unique_ptr<juce::FileChooser> chooser;
        juce::File currentFile;

        bool focusTaken = false;
        int infoCounter = 0;
    };
}
