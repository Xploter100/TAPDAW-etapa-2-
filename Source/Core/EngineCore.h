// TAPDAW - por TAPELAB
// Núcleo del motor de audio (solo C++ estándar, sin JUCE): transporte, clips de audio,
// patrones con instrumentos, efectos por pista, mezcla y metrónomo.
//
// Reglas del hilo de audio: no reserva memoria, no usa cerrojos.
//  - los controles son atómicos;
//  - la lista de clips y patrones se publica como una "foto" inmutable (Arrangement);
//  - los efectos se cambian intercambiando un puntero atómico.
#pragma once

#include "Constants.h"
#include "Dsp.h"
#include "Effects.h"
#include "Instrument.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace tap
{
    struct SampleCore
    {
        static constexpr int kPeakWindow = 256;   // frames por cada pico guardado

        double rate = 44100.0;
        int64_t frames = 0;
        std::vector<int16_t> pcm;     // L,R,L,R,... en 16 bits
        std::vector<float> peaks;     // pico máximo por ventana (para dibujar la onda)

        double seconds() const noexcept { return rate > 0.0 ? (double) frames / rate : 0.0; }
        size_t bytes() const noexcept   { return pcm.size() * sizeof (int16_t) + peaks.size() * sizeof (float); }
    };

    struct NoteRT
    {
        double start = 0.0;       // en pulsos, dentro del patrón
        double length = 0.25;     // en pulsos
        int pitch = 60;
        int velocity = 100;
    };

    struct PatternRT
    {
        double lengthBeats = 4.0;
        std::vector<NoteRT> notes;
    };

    struct ClipRT
    {
        int track = 0;
        double startBeat = 0.0;
        double lengthBeats = 0.0;                 // solo clips de patrón (se repite el patrón)
        const SampleCore* sample = nullptr;       // clip de audio
        int pattern = -1;                         // clip de patrón: índice en Arrangement::patterns
    };

    struct Arrangement
    {
        std::vector<ClipRT> clips;
        std::vector<PatternRT> patterns;
    };

    struct FxSlot
    {
        std::atomic<Effect*> fx { nullptr };
        std::atomic<bool> bypass { false };
    };

    struct TrackState
    {
        std::atomic<float> gain { 0.8f };
        std::atomic<float> pan  { 0.0f };      // -1 (izquierda) .. 1 (derecha)
        std::atomic<float> peak { 0.0f };
        std::atomic<bool>  mute { false };
        std::atomic<bool>  solo { false };
        InstrumentState inst;
        std::array<FxSlot, (size_t) kNumFxSlots> fx;
    };

    class EngineCore
    {
    public:
        static constexpr int kChunk = 512;

        EngineCore() : bus ((size_t) kNumTracks * 2 * (size_t) kChunk, 0.0f)
        {
            setSampleRate (44100.0);
        }

        // Se llama con el audio parado (al abrir o cambiar de dispositivo).
        void setSampleRate (double sr)
        {
            const double rate = sr > 0.0 ? sr : 44100.0;
            deviceRate.store (rate);

            for (auto& ins : instruments)
                ins.prepare (rate);

            for (auto& t : tracks)
                for (auto& s : t.fx)
                    if (Effect* fx = s.fx.load())
                        fx->prepare (rate);

            for (auto& s : masterFx)
                if (Effect* fx = s.fx.load())
                    fx->prepare (rate);
        }

        //==============================================================================
        // Hilo de mensajes

        // Publica una nueva lista de clips y patrones para el hilo de audio.
        void publish (Arrangement a)
        {
            auto arr = std::make_unique<Arrangement> (std::move (a));
            const Arrangement* raw = arr.get();
            owned.push_back (std::move (arr));
            live.store (raw, std::memory_order_release);

            // Se conservan las últimas fotos por si el hilo de audio aún usa una anterior.
            while (owned.size() > 24)
                owned.erase (owned.begin());
        }

        // track = -1 → cadena del master.
        FxSlot* slotRef (int track, int slot) noexcept
        {
            if (slot < 0 || slot >= kNumFxSlots || track >= kNumTracks)
                return nullptr;

            return track < 0 ? &masterFx[(size_t) slot] : &tracks[(size_t) track].fx[(size_t) slot];
        }

        Effect* getEffect (int track, int slot) noexcept
        {
            FxSlot* s = slotRef (track, slot);
            return s != nullptr ? s->fx.load (std::memory_order_acquire) : nullptr;
        }

        // Cambia el efecto de una ranura (EffectKind::None la vacía).
        Effect* setEffect (int track, int slot, EffectKind kind)
        {
            FxSlot* s = slotRef (track, slot);

            if (s == nullptr)
                return nullptr;

            std::unique_ptr<Effect> fresh = createEffect (kind, deviceRate.load());
            Effect* raw = fresh.get();
            Effect* old = s->fx.exchange (raw, std::memory_order_acq_rel);

            if (fresh != nullptr)
                effectsOwned.push_back (std::move (fresh));

            if (old != nullptr)
            {
                for (size_t i = 0; i < effectsOwned.size(); ++i)
                {
                    if (effectsOwned[i].get() == old)
                    {
                        effectsRetired.push_back (std::move (effectsOwned[i]));
                        effectsOwned.erase (effectsOwned.begin() + (std::ptrdiff_t) i);
                        break;
                    }
                }

                // El hilo de audio puede estar usando el efecto anterior unos instantes más.
                while (effectsRetired.size() > 16)
                    effectsRetired.erase (effectsRetired.begin());
            }

            return raw;
        }

        double samplesPerBeat() const noexcept
        {
            return 60.0 / std::max (1.0, bpm.load()) * deviceRate.load();
        }

        double getPositionBeats() const noexcept
        {
            return (double) position.load() / samplesPerBeat();
        }

        void seekBeats (double beats)
        {
            position.store ((int64_t) std::llround (std::max (0.0, beats) * samplesPerBeat()));
        }

        bool isPlaying() const noexcept { return playing.load(); }

        void togglePlay()
        {
            if (playing.load())
            {
                playing.store (false);
                return;
            }

            if ((double) position.load() >= endSample())
                position.store (0);

            playing.store (true);
        }

        void stopAndRewind()
        {
            playing.store (false);
            position.store (0);
        }

        void startPreview (const SampleCore* s)
        {
            previewPos.store (0);
            previewSample.store (s);
        }

        void stopPreview() { previewSample.store (nullptr); }

        // Hace sonar una nota del instrumento de la pista (al pulsar en el piano roll, etc.).
        void audition (int track, int pitch, int velocity = 100)
        {
            if (track < 0 || track >= kNumTracks)
                return;

            const unsigned w = qWrite.load (std::memory_order_relaxed);
            const unsigned next = (w + 1) % kQueue;

            if (next == qRead.load (std::memory_order_acquire))
                return;   // cola llena

            queue[w] = { track, pitch, velocity };
            qWrite.store (next, std::memory_order_release);
        }

        //==============================================================================
        // Hilo de audio: escribe numSamples muestras (outR puede ser nullptr = salida mono).
        void renderBlock (float* outL, float* outR, int numSamples)
        {
            int done = 0;

            while (done < numSamples)
            {
                const int n = std::min (kChunk, numSamples - done);
                renderChunk (n);

                for (int i = 0; i < n; ++i)
                {
                    if (outR != nullptr)
                    {
                        outL[done + i] = mixL[(size_t) i];
                        outR[done + i] = mixR[(size_t) i];
                    }
                    else
                    {
                        outL[done + i] = 0.5f * (mixL[(size_t) i] + mixR[(size_t) i]);
                    }
                }

                done += n;
            }
        }

        //==============================================================================
        // Estado compartido (atómico)
        std::atomic<bool>   playing    { false };
        std::atomic<bool>   metronome  { false };
        std::atomic<double> bpm        { 120.0 };
        std::atomic<float>  masterGain { 0.8f };
        std::atomic<float>  peakL      { 0.0f };
        std::atomic<float>  peakR      { 0.0f };
        std::atomic<int64_t> position  { 0 };
        std::array<TrackState, (size_t) kNumTracks> tracks;
        std::array<FxSlot, (size_t) kNumFxSlots> masterFx;

    private:
        static constexpr int kFadeSamples = 64;
        static constexpr unsigned kQueue = 64;

        struct AuditionEvent { int track = 0, pitch = 60, velocity = 100; };

        double endSample() const noexcept
        {
            return (double) (kTotalBars * kBeatsPerBar) * samplesPerBeat();
        }

        float* busL (int t) noexcept { return bus.data() + (size_t) (t * 2) * (size_t) kChunk; }
        float* busR (int t) noexcept { return bus.data() + (size_t) (t * 2 + 1) * (size_t) kChunk; }

        // Interpolación lineal sobre un frame fraccionario (0 <= srcPos < frames).
        static inline void readLinear (const SampleCore& s, double srcPos, float& l, float& r) noexcept
        {
            const int64_t ip = (int64_t) srcPos;
            const float fr = (float) (srcPos - (double) ip);
            const int64_t ip1 = std::min<int64_t> (ip + 1, s.frames - 1);
            const int16_t* a = s.pcm.data() + (size_t) ip * 2;
            const int16_t* b = s.pcm.data() + (size_t) ip1 * 2;
            constexpr float k = 1.0f / 32768.0f;
            l = ((float) a[0] + ((float) b[0] - (float) a[0]) * fr) * k;
            r = ((float) a[1] + ((float) b[1] - (float) a[1]) * fr) * k;
        }

        void processChain (std::array<FxSlot, (size_t) kNumFxSlots>& chain, float* l, float* r, int n, double curBpm) noexcept
        {
            for (auto& slot : chain)
            {
                Effect* fx = slot.fx.load (std::memory_order_acquire);

                if (fx != nullptr && ! slot.bypass.load (std::memory_order_relaxed))
                    fx->process (l, r, n, curBpm);
            }
        }

        void renderChunk (int n)
        {
            mixL.fill (0.0f);
            mixR.fill (0.0f);
            std::fill (bus.begin(), bus.end(), 0.0f);

            const double rate = deviceRate.load();
            const double spb = samplesPerBeat();
            const double curBpm = bpm.load();
            const bool isPlaying = playing.load();
            const int64_t pos = position.load();

            // Cambios de transporte: al parar o saltar, las notas se sueltan.
            if ((isPlaying && (! wasPlaying || pos != expectedPos)) || (! isPlaying && wasPlaying))
                for (auto& ins : instruments)
                    ins.releaseAll();

            wasPlaying = isPlaying;
            expectedPos = pos + n;

            // Notas lanzadas desde la interfaz
            AuditionEvent ev;

            for (;;)
            {
                const unsigned r0 = qRead.load (std::memory_order_relaxed);

                if (r0 == qWrite.load (std::memory_order_acquire))
                    break;

                ev = queue[r0];
                qRead.store ((r0 + 1) % kQueue, std::memory_order_release);

                const bool drum = tracks[(size_t) ev.track].inst.type.load() == 1;
                instruments[(size_t) ev.track].noteOn (ev.pitch, ev.velocity, (int) (0.3 * rate), 0, drum);
            }

            if (isPlaying)
            {
                if (const Arrangement* arr = live.load (std::memory_order_acquire))
                {
                    for (const ClipRT& c : arr->clips)
                    {
                        if (c.track < 0 || c.track >= kNumTracks)
                            continue;

                        if (c.sample != nullptr)
                            renderAudioClip (c, pos, n, rate, spb);
                        else if (c.pattern >= 0 && c.pattern < (int) arr->patterns.size())
                            triggerPattern (c, arr->patterns[(size_t) c.pattern], pos, n, rate, spb);
                    }
                }
            }

            // Instrumentos, efectos de pista y mezcla
            bool anySolo = false;

            for (const auto& t : tracks)
                if (t.solo.load())
                    anySolo = true;

            for (int t = 0; t < kNumTracks; ++t)
            {
                TrackState& ts = tracks[(size_t) t];
                float* bl = busL (t);
                float* br = busR (t);

                instruments[(size_t) t].render (bl, br, n, ts.inst);
                processChain (ts.fx, bl, br, n, curBpm);

                const bool audible = ! ts.mute.load() && (! anySolo || ts.solo.load());
                const float gain = ts.gain.load();
                const float angle = (dsp::clamp01 ((ts.pan.load() + 1.0f) * 0.5f)) * (float) (dsp::kPi * 0.5);
                const float gl = std::cos (angle) * 1.41421356f * gain;
                const float gr = std::sin (angle) * 1.41421356f * gain;
                float pk = 0.0f;

                for (int i = 0; i < n; ++i)
                {
                    const float l = bl[i] * gl;
                    const float r = br[i] * gr;
                    pk = std::max ({ pk, std::abs (l), std::abs (r) });

                    if (audible)
                    {
                        mixL[(size_t) i] += l;
                        mixR[(size_t) i] += r;
                    }
                }

                ts.peak.store (std::max (ts.peak.load() * 0.90f, pk));
            }

            processChain (masterFx, mixL.data(), mixR.data(), n, curBpm);

            // Metrónomo
            if (isPlaying && metronome.load())
            {
                const double nextBeat = std::ceil ((double) pos / spb) * spb;

                if (nextBeat < (double) (pos + n))
                {
                    const long long beatIndex = std::llround (nextBeat / spb);
                    clickAge = -(int) (nextBeat - (double) pos);
                    clickLen = (int) (0.045 * rate);
                    clickActive = true;
                    clickPhase = 0.0f;
                    const float freq = (beatIndex % kBeatsPerBar == 0) ? 1600.0f : 1000.0f;
                    clickInc = (float) (dsp::kTwoPi * freq / rate);
                }

                if (clickActive)
                {
                    for (int i = 0; i < n; ++i)
                    {
                        if (clickAge >= 0)
                        {
                            const float env = std::exp (-5.0f * (float) clickAge / (float) clickLen);
                            const float v = std::sin (clickPhase) * env * 0.35f;
                            clickPhase += clickInc;
                            mixL[(size_t) i] += v;
                            mixR[(size_t) i] += v;
                        }

                        if (++clickAge >= clickLen)
                        {
                            clickActive = false;
                            break;
                        }
                    }
                }
            }

            // Previsualización del explorador
            if (const SampleCore* ps = previewSample.load())
            {
                const double ratio = ps->rate / rate;
                const int64_t pp = previewPos.load();
                int i = 0;

                for (; i < n; ++i)
                {
                    const double sp = ((double) pp + (double) i) * ratio;

                    if ((int64_t) sp >= ps->frames)
                    {
                        previewSample.store (nullptr);
                        break;
                    }

                    float l = 0.0f, r = 0.0f;
                    readLinear (*ps, sp, l, r);
                    mixL[(size_t) i] += l * 0.8f;
                    mixR[(size_t) i] += r * 0.8f;
                }

                previewPos.store (pp + i);
            }

            // Volumen general, limitador duro y medidores
            const float mg = masterGain.load();
            float pl = 0.0f, pr = 0.0f;

            for (int i = 0; i < n; ++i)
            {
                const float l = std::min (1.0f, std::max (-1.0f, dsp::sanitize (mixL[(size_t) i]) * mg));
                const float r = std::min (1.0f, std::max (-1.0f, dsp::sanitize (mixR[(size_t) i]) * mg));
                mixL[(size_t) i] = l;
                mixR[(size_t) i] = r;
                pl = std::max (pl, std::abs (l));
                pr = std::max (pr, std::abs (r));
            }

            peakL.store (std::max (peakL.load() * 0.90f, pl));
            peakR.store (std::max (peakR.load() * 0.90f, pr));

            if (isPlaying)
            {
                const double newPos = (double) pos + (double) n;

                if (newPos >= endSample())
                {
                    playing.store (false);
                    position.store ((int64_t) endSample());
                }
                else
                {
                    position.store (pos + n);
                }
            }
        }

        void renderAudioClip (const ClipRT& c, int64_t pos, int n, double rate, double spb) noexcept
        {
            const SampleCore* s = c.sample;

            if (s->frames <= 0)
                return;

            const double ratio = s->rate / rate;               // frames de origen por muestra de salida
            const double startS = c.startBeat * spb;           // inicio del clip (muestras de salida)
            const double lenS = (double) s->frames / ratio;    // duración del clip (muestras de salida)

            if (startS >= (double) (pos + n) || startS + lenS <= (double) pos)
                return;

            const int i0 = (int) std::max (0.0, std::ceil (startS - (double) pos));
            const int i1 = (int) std::min ((double) n, std::ceil (startS + lenS - (double) pos));

            float* bl = busL (c.track);
            float* br = busR (c.track);

            for (int i = i0; i < i1; ++i)
            {
                const double rel = ((double) pos + (double) i) - startS;
                const double sp = rel * ratio;

                if ((int64_t) sp >= s->frames)
                    break;

                float l = 0.0f, r = 0.0f;
                readLinear (*s, sp, l, r);

                // Fundidos de 64 muestras al inicio y al final: evitan clics.
                const double toEnd = lenS - rel;
                const float g = (float) std::min ({ 1.0, rel / (double) kFadeSamples, toEnd / (double) kFadeSamples });

                bl[i] += l * g;
                br[i] += r * g;
            }
        }

        // Lanza las notas del patrón cuyo inicio cae dentro de este bloque.
        void triggerPattern (const ClipRT& c, const PatternRT& pat, int64_t pos, int n, double rate, double spb) noexcept
        {
            (void) rate;

            const double clipStartS = c.startBeat * spb;
            const double clipEndS = clipStartS + c.lengthBeats * spb;
            const double patLenS = pat.lengthBeats * spb;

            if (patLenS <= 0.0 || clipStartS >= (double) (pos + n) || clipEndS <= (double) pos)
                return;

            Instrument& ins = instruments[(size_t) c.track];
            const bool drum = tracks[(size_t) c.track].inst.type.load() == 1;

            for (const NoteRT& note : pat.notes)
            {
                if (note.start < 0.0 || note.start >= pat.lengthBeats)
                    continue;

                const double base = clipStartS + note.start * spb;
                const int kc = (int) std::floor (((double) pos - base) / patLenS);
                const double maxLen = std::min (note.length, pat.lengthBeats - note.start);
                const int len = std::max (1, (int) std::lround (maxLen * spb));

                for (int k = std::max (0, kc - 1); k <= kc + 2; ++k)
                {
                    const double s = base + (double) k * patLenS;

                    if (s < (double) pos || s >= (double) (pos + n) || s >= clipEndS)
                        continue;

                    ins.noteOn (note.pitch, note.velocity, len, (int) (s - (double) pos), drum);
                }
            }
        }

        //==============================================================================
        std::atomic<const Arrangement*> live { nullptr };
        std::vector<std::unique_ptr<Arrangement>> owned;
        std::vector<std::unique_ptr<Effect>> effectsOwned, effectsRetired;

        std::atomic<double> deviceRate { 44100.0 };

        std::atomic<const SampleCore*> previewSample { nullptr };
        std::atomic<int64_t> previewPos { 0 };

        std::array<AuditionEvent, kQueue> queue;
        std::atomic<unsigned> qWrite { 0 }, qRead { 0 };

        std::array<Instrument, (size_t) kNumTracks> instruments;
        std::vector<float> bus;
        std::array<float, (size_t) kChunk> mixL {}, mixR {};

        // Solo hilo de audio
        bool wasPlaying = false;
        int64_t expectedPos = 0;
        bool clickActive = false;
        int clickAge = 0, clickLen = 1;
        float clickPhase = 0.0f, clickInc = 0.0f;
    };
}
