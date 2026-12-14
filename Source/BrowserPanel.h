// TAPDAW - por TAPELAB
// Explorador de samples: carpetas y archivos de audio, con buscador. Un clic en un
// sample lo previsualiza; arrastrarlo a la playlist crea un clip.
#pragma once

#include "Common.h"
#include "Theme.h"

namespace tap
{
    class BrowserPanel : public juce::Component,
                         private juce::ListBoxModel
    {
    public:
        std::function<void (const juce::File&)> onPreview;

        BrowserPanel()
            : list ("browser", this)
        {
            title.setText ("EXPLORADOR", juce::dontSendNotification);
            title.setColour (juce::Label::textColourId, theme::textDim);
            title.setFont (title.getFont().withHeight (12.0f).boldened());
            addAndMakeVisible (title);

            places.setTextWhenNothingSelected (tx ("Ir a..."));
            places.addItem (tx ("Música"), 1);
            places.addItem ("Escritorio", 2);
            places.addItem ("Documentos", 3);
            places.addItem ("Descargas", 4);
            places.addItem ("Inicio", 5);
            places.onChange = [this]
            {
                const int id = places.getSelectedId();
                places.setSelectedId (0, juce::dontSendNotification);

                if (id == 1) setDirectory (juce::File::getSpecialLocation (juce::File::userMusicDirectory));
                else if (id == 2) setDirectory (juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
                else if (id == 3) setDirectory (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
                else if (id == 4) setDirectory (juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"));
                else if (id == 5) setDirectory (juce::File::getSpecialLocation (juce::File::userHomeDirectory));
            };
            addAndMakeVisible (places);

            chooseBtn.setButtonText ("Carpeta...");
            chooseBtn.onClick = [this] { chooseFolder(); };
            addAndMakeVisible (chooseBtn);

            search.setTextToShowWhenEmpty (tx ("Buscar en esta carpeta"), theme::textDim);
            search.setColour (juce::TextEditor::backgroundColourId, theme::bg);
            search.setColour (juce::TextEditor::textColourId, theme::text);
            search.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            search.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent.withAlpha (0.5f));
            search.setMultiLine (false);
            search.setReturnKeyStartsNewLine (false);
            search.onTextChange = [this] { applyFilter(); };
            addAndMakeVisible (search);

            pathLabel.setColour (juce::Label::textColourId, theme::textDim);
            pathLabel.setFont (pathLabel.getFont().withHeight (11.0f));
            addAndMakeVisible (pathLabel);

            list.setRowHeight (44);
            list.setColour (juce::ListBox::backgroundColourId, theme::panel);
            addAndMakeVisible (list);

            infoLabel.setColour (juce::Label::textColourId, theme::textDim);
            infoLabel.setFont (infoLabel.getFont().withHeight (11.0f));
            addAndMakeVisible (infoLabel);
        }

        void setInfo (const juce::String& s)
        {
            if (infoLabel.getText() != s)
                infoLabel.setText (s, juce::dontSendNotification);
        }

        void setDirectory (const juce::File& dir)
        {
            if (! dir.isDirectory())
                return;

            currentDir = dir;
            allEntries.clear();

            if (dir.getParentDirectory() != dir)
                allEntries.push_back ({ dir.getParentDirectory(), true, true, juce::String() });

            juce::Array<juce::File> dirs, files;
            dir.findChildFiles (dirs, juce::File::findDirectories | juce::File::ignoreHiddenFiles, false);
            dir.findChildFiles (files, juce::File::findFiles | juce::File::ignoreHiddenFiles, false);

            auto byName = [] (const juce::File& a, const juce::File& b)
            {
                return a.getFileName().compareNatural (b.getFileName()) < 0;
            };

            std::sort (dirs.begin(), dirs.end(), byName);
            std::sort (files.begin(), files.end(), byName);

            for (const auto& d : dirs)
                allEntries.push_back ({ d, true, false, tx ("Carpeta") });

            for (const auto& f : files)
            {
                if (isAudio (f))
                {
                    const juce::String ext = f.getFileExtension().trimCharactersAtStart (".").toUpperCase();
                    allEntries.push_back ({ f, false, false, ext + "  -  " + juce::File::descriptionOfSizeInBytes (f.getSize()) });
                }
            }

            pathLabel.setText (dir.getFullPathName(), juce::dontSendNotification);
            search.setText ("", false);
            applyFilter();
            list.scrollToEnsureRowIsOnscreen (0);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::panel);
            g.setColour (theme::line);
            g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (10, 8);
            title.setBounds (r.removeFromTop (20));
            r.removeFromTop (4);

            auto row = r.removeFromTop (28);
            chooseBtn.setBounds (row.removeFromRight (86));
            row.removeFromRight (6);
            places.setBounds (row);

            r.removeFromTop (6);
            search.setBounds (r.removeFromTop (28));
            r.removeFromTop (4);
            pathLabel.setBounds (r.removeFromTop (18));
            r.removeFromTop (4);

            infoLabel.setBounds (r.removeFromBottom (20));
            list.setBounds (r);
        }

    private:
        struct Entry
        {
            juce::File file;
            bool isDir;
            bool isUp;
            juce::String info;     // segunda línea (formato y tamaño)
        };

        static bool isAudio (const juce::File& f)
        {
            const auto e = f.getFileExtension().toLowerCase();
            return e == ".wav" || e == ".aif" || e == ".aiff" || e == ".flac"
                || e == ".ogg" || e == ".mp3";
        }

        // Aplica el texto del buscador a la lista (sin texto se muestra todo).
        void applyFilter()
        {
            const juce::String q = search.getText().trim();
            entries.clear();

            for (const auto& e : allEntries)
                if (q.isEmpty() || (! e.isUp && e.file.getFileName().containsIgnoreCase (q)))
                    entries.push_back (e);

            list.updateContent();
            list.deselectAllRows();
            list.repaint();
        }

        void chooseFolder()
        {
            chooser = std::make_unique<juce::FileChooser> (tx ("Elegir carpeta de samples"), currentDir);
            const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories;

            chooser->launchAsync (flags, [safe = juce::Component::SafePointer<BrowserPanel> (this)] (const juce::FileChooser& fc)
            {
                if (auto* self = safe.getComponent())
                {
                    const auto result = fc.getResult();

                    if (result.isDirectory())
                        self->setDirectory (result);
                }
            });
        }

        //==============================================================================
        // ListBoxModel
        int getNumRows() override { return (int) entries.size(); }

        void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
        {
            if (row < 0 || row >= (int) entries.size())
                return;

            const auto& e = entries[(size_t) row];
            const float cy = (float) height * 0.5f;

            if (selected)
            {
                g.setColour (theme::panelHi);
                g.fillRect (0, 0, width, height);
            }

            g.setColour (theme::line.withAlpha (0.6f));
            g.fillRect (10, height - 1, width - 20, 1);

            // Miniatura cuadrada (como la portada de un sample)
            const juce::Rectangle<float> thumb (12.0f, cy - 15.0f, 30.0f, 30.0f);
            g.setColour (theme::bg);
            g.fillRoundedRectangle (thumb, 4.0f);

            if (e.isDir)
            {
                g.setColour (theme::accent2);
                g.fillRoundedRectangle (thumb.getX() + 6.0f, cy - 6.0f, 18.0f, 12.0f, 2.5f);
                g.fillRoundedRectangle (thumb.getX() + 6.0f, cy - 9.0f, 8.0f, 4.0f, 1.5f);
            }
            else
            {
                g.setColour (theme::accent);

                for (int i = 0; i < 5; ++i)
                {
                    const float h = (i == 2) ? 16.0f : ((i == 1 || i == 3) ? 11.0f : 6.0f);
                    g.fillRect (thumb.getX() + 6.0f + (float) i * 4.0f, cy - h * 0.5f, 2.0f, h);
                }
            }

            const int textX = 52;
            g.setColour (selected ? theme::text : theme::text.withAlpha (0.92f));
            g.setFont (13.5f);
            g.drawText (e.isUp ? juce::String ("..") : e.file.getFileName(),
                        textX, 5, width - textX - 10, 18, juce::Justification::centredLeft, true);

            if (e.info.isNotEmpty())
            {
                g.setColour (theme::textDim);
                g.setFont (11.0f);
                g.drawText (e.info, textX, 23, width - textX - 10, 16, juce::Justification::centredLeft, true);
            }
        }

        void listBoxItemClicked (int row, const juce::MouseEvent&) override
        {
            if (row < 0 || row >= (int) entries.size())
                return;

            const auto e = entries[(size_t) row];

            if (e.isDir)
            {
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<BrowserPanel> (this), dir = e.file]
                {
                    if (auto* self = safe.getComponent())
                        self->setDirectory (dir);
                });
            }
            else if (onPreview)
            {
                onPreview (e.file);
            }
        }

        juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
        {
            if (rows.size() != 1)
                return {};

            const int row = rows[0];

            if (row < 0 || row >= (int) entries.size() || entries[(size_t) row].isDir)
                return {};

            return entries[(size_t) row].file.getFullPathName();
        }

        //==============================================================================
        juce::Label title, pathLabel, infoLabel;
        juce::ComboBox places;
        juce::TextButton chooseBtn;
        juce::TextEditor search;
        juce::ListBox list;
        juce::File currentDir;
        std::vector<Entry> allEntries, entries;
        std::unique_ptr<juce::FileChooser> chooser;
    };
}
