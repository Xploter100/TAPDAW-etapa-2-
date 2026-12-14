// TAPDAW - por TAPELAB
// Muestras de audio. Para gastar poca RAM se guardan en 16 bits estéreo
// (4 bytes por frame, la mitad que en float) y compartidas entre clips.
#pragma once

#include "Common.h"
#include "Core/EngineCore.h"

namespace tap
{
    // Muestra de audio: los datos viven en SampleCore; aquí se añaden el nombre y el archivo.
    struct Sample : SampleCore
    {
        juce::String name;
        juce::File file;
    };

    class SampleLibrary
    {
    public:
        SampleLibrary() { formats.registerBasicFormats(); }

        // Devuelve la muestra del archivo (la decodifica la primera vez y la comparte después).
        // El puntero es válido hasta que se cierra el programa.
        const Sample* get (const juce::File& file, juce::String& error)
        {
            const auto key = file.getFullPathName();
            auto it = cache.find (key);

            if (it != cache.end())
                return it->second.get();

            auto sample = load (file, error, 600.0);

            if (sample == nullptr)
                return nullptr;

            const Sample* raw = sample.get();
            cache[key] = std::move (sample);
            return raw;
        }

        // Decodifica sin guardar en la caché (lo usa la previsualización).
        std::unique_ptr<Sample> load (const juce::File& file, juce::String& error, double maxSeconds)
        {
            if (! file.existsAsFile())
            {
                error = "No se encuentra el archivo: " + file.getFileName();
                return nullptr;
            }

            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

            if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
            {
                error = "Formato de audio no compatible: " + file.getFileName();
                return nullptr;
            }

            const double seconds = (double) reader->lengthInSamples / reader->sampleRate;

            if (seconds > maxSeconds)
            {
                error = file.getFileName() + ": dura " + juce::String (seconds / 60.0, 1)
                        + " min y el limite es " + juce::String (maxSeconds / 60.0, 1) + " min";
                return nullptr;
            }

            auto s = std::make_unique<Sample>();
            s->name   = file.getFileNameWithoutExtension();
            s->file   = file;
            s->rate   = reader->sampleRate;
            s->frames = reader->lengthInSamples;
            s->pcm.resize ((size_t) s->frames * 2);
            s->peaks.reserve ((size_t) (s->frames / Sample::kPeakWindow) + 2);

            constexpr int kBlock = 16384;
            juce::AudioBuffer<float> block (2, kBlock);

            float peak = 0.0f;
            int inWindow = 0;

            for (juce::int64 pos = 0; pos < s->frames; pos += kBlock)
            {
                const int n = (int) std::min<juce::int64> (kBlock, s->frames - pos);

                block.clear();
                reader->read (&block, 0, n, pos, true, true);

                const float* l = block.getReadPointer (0);
                const float* r = block.getReadPointer (1);
                juce::int16* dst = s->pcm.data() + (size_t) pos * 2;

                for (int i = 0; i < n; ++i)
                {
                    dst[2 * i]     = toPcm (l[i]);
                    dst[2 * i + 1] = toPcm (r[i]);

                    peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });

                    if (++inWindow == Sample::kPeakWindow)
                    {
                        s->peaks.push_back (std::min (peak, 1.0f));
                        peak = 0.0f;
                        inWindow = 0;
                    }
                }
            }

            if (inWindow > 0)
                s->peaks.push_back (std::min (peak, 1.0f));

            return s;
        }

        // Memoria que ocupan las muestras guardadas, en bytes.
        size_t totalBytes() const
        {
            size_t total = 0;

            for (const auto& kv : cache)
                total += kv.second->bytes();

            return total;
        }

    private:
        static juce::int16 toPcm (float x) noexcept
        {
            return (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, x) * 32767.0f);
        }

        juce::AudioFormatManager formats;
        std::map<juce::String, std::unique_ptr<Sample>> cache;
    };
}
