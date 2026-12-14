// TAPDAW - por TAPELAB
// Modelo del proyecto: pistas, clips de audio, patrones y notas
// (solo se toca desde el hilo de mensajes).
#pragma once

#include "Common.h"
#include "Engine.h"

namespace tap
{
    struct Note
    {
        int pitch = 60;
        double start = 0.0;       // en pulsos, dentro del patrón
        double length = 0.25;     // en pulsos
        int velocity = 100;
    };

    struct Pattern
    {
        int id = 0;
        juce::String name;
        double lengthBeats = 4.0;
        std::vector<Note> notes;
    };

    // Un clip es de audio (sample != nullptr) o de patrón (pattern >= 0).
    struct Clip
    {
        int id = 0;
        int track = 0;
        double startBeat = 0.0;
        const Sample* sample = nullptr;
        int pattern = -1;             // id del patrón
        double lengthBeats = 0.0;     // solo clips de patrón

        bool isPattern() const noexcept { return pattern >= 0; }
    };

    class Project
    {
    public:
        std::array<juce::String, (size_t) kNumTracks> trackNames;
        std::vector<Clip> clips;
        std::vector<Pattern> patterns;

        Project() { reset(); }

        void reset()
        {
            clips.clear();
            patterns.clear();
            nextId = 1;
            nextPatternId = 1;

            for (int i = 0; i < kNumTracks; ++i)
                trackNames[(size_t) i] = "Pista " + juce::String (i + 1);
        }

        //==============================================================================
        int add (int track, double startBeat, const Sample* sample)
        {
            Clip c;
            c.id = nextId++;
            c.track = juce::jlimit (0, kNumTracks - 1, track);
            c.startBeat = std::max (0.0, startBeat);
            c.sample = sample;
            clips.push_back (c);
            return c.id;
        }

        // Crea un clip de patrón. Con patternId < 0 (o inexistente) se crea un patrón nuevo vacío.
        int addPatternClip (int track, double startBeat, double lengthBeats, int patternId = -1)
        {
            if (patternId < 0 || findPattern (patternId) == nullptr)
            {
                Pattern p;
                p.id = nextPatternId++;
                p.name = tx ("Patrón ") + juce::String (p.id);
                patterns.push_back (p);
                patternId = p.id;
            }

            Clip c;
            c.id = nextId++;
            c.track = juce::jlimit (0, kNumTracks - 1, track);
            c.startBeat = std::max (0.0, startBeat);
            c.pattern = patternId;
            c.lengthBeats = std::max (1.0, lengthBeats);
            clips.push_back (c);
            return c.id;
        }

        // Copia independiente de un patrón (devuelve el id nuevo, o -1).
        int clonePattern (int id)
        {
            const Pattern* src = findPattern (id);

            if (src == nullptr)
                return -1;

            Pattern p = *src;
            p.id = nextPatternId++;
            p.name = src->name + " (copia)";
            patterns.push_back (p);
            return p.id;
        }

        // Para cargar proyectos guardados (conserva el id original).
        void addPatternRaw (const Pattern& p)
        {
            patterns.push_back (p);
            nextPatternId = std::max (nextPatternId, p.id + 1);
        }

        Clip* find (int id)
        {
            for (auto& c : clips)
                if (c.id == id)
                    return &c;

            return nullptr;
        }

        const Clip* findConst (int id) const
        {
            for (const auto& c : clips)
                if (c.id == id)
                    return &c;

            return nullptr;
        }

        Pattern* findPattern (int id)
        {
            for (auto& p : patterns)
                if (p.id == id)
                    return &p;

            return nullptr;
        }

        void remove (int id)
        {
            clips.erase (std::remove_if (clips.begin(), clips.end(),
                                         [id] (const Clip& c) { return c.id == id; }),
                         clips.end());
        }

        // Duración de un clip en pulsos (el audio depende del tempo).
        double clipLength (const Clip& c, double bpm) const
        {
            if (c.isPattern())
                return c.lengthBeats;

            return c.sample != nullptr ? c.sample->seconds() * bpm / 60.0 : 0.0;
        }

        // Foto inmutable para el hilo de audio.
        Arrangement toArrangement() const
        {
            Arrangement a;
            std::map<int, int> indexOf;

            for (const auto& p : patterns)
            {
                indexOf[p.id] = (int) a.patterns.size();

                PatternRT pr;
                pr.lengthBeats = p.lengthBeats;

                for (const auto& n : p.notes)
                    pr.notes.push_back ({ n.start, n.length, n.pitch, n.velocity });

                a.patterns.push_back (std::move (pr));
            }

            for (const auto& c : clips)
            {
                ClipRT r;
                r.track = c.track;
                r.startBeat = c.startBeat;

                if (c.isPattern())
                {
                    const auto it = indexOf.find (c.pattern);

                    if (it == indexOf.end())
                        continue;

                    r.pattern = it->second;
                    r.lengthBeats = c.lengthBeats;
                }
                else
                {
                    if (c.sample == nullptr)
                        continue;

                    r.sample = c.sample;
                }

                a.clips.push_back (r);
            }

            return a;
        }

    private:
        int nextId = 1;
        int nextPatternId = 1;
    };

    // Envía el estado actual del proyecto al hilo de audio.
    inline void publishProject (const Project& p, AudioEngine& e)
    {
        e.publish (p.toArrangement());
    }
}
