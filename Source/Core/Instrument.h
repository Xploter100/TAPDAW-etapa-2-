// TAPDAW - por TAPELAB
// Instrumentos integrados (solo C++ estándar): sintetizador polifónico y batería sintética.
// No usan samples, así que casi no ocupan memoria.
#pragma once

#include "Dsp.h"
#include <array>
#include <atomic>

namespace tap
{
    // Ajustes de la pista (la interfaz los escribe, el hilo de audio los lee).
    struct InstrumentState
    {
        std::atomic<int> type { 0 };           // 0 = sintetizador, 1 = batería
        std::atomic<int> wave { 1 };           // 0 seno, 1 sierra, 2 cuadrada, 3 triangular
        std::atomic<float> attack  { 0.02f };
        std::atomic<float> decay   { 0.35f };
        std::atomic<float> sustain { 0.6f };
        std::atomic<float> release { 0.3f };
        std::atomic<float> cutoff  { 0.9f };
        std::atomic<float> resonance { 0.1f };
    };

    namespace drums
    {
        enum : int { Kick = 0, Snare, HatClosed, HatOpen, Clap, TomLow, TomHigh, Rim, Count };

        // Mapa de notas (parecido al estándar General MIDI)
        inline int typeForPitch (int pitch) noexcept
        {
            switch (pitch)
            {
                case 35: case 36: return Kick;
                case 37:          return Rim;
                case 38: case 40: return Snare;
                case 39:          return Clap;
                case 41: case 43: return TomLow;
                case 42: case 44: return HatClosed;
                case 45: case 47: case 48: case 50: return TomHigh;
                case 46:          return HatOpen;
                default:          return ((pitch % 8) + 8) % 8;
            }
        }
    }

    class Instrument
    {
    public:
        static constexpr int kVoices = 16;

        void prepare (double sampleRate)
        {
            sr = sampleRate > 0.0 ? sampleRate : 44100.0;

            for (auto& v : voices)
                v.active = false;
        }

        // lengthSamples: cuánto dura la nota pulsada (los sonidos de batería ignoran este valor).
        // delaySamples: retraso dentro del bloque actual, para que la nota suene exacta.
        void noteOn (int pitch, int velocity, int lengthSamples, int delaySamples, bool drum) noexcept
        {
            Voice* v = nullptr;

            for (auto& c : voices)
                if (! c.active) { v = &c; break; }

            if (v == nullptr)    // sin voces libres: se roba la más antigua
            {
                v = &voices[0];

                for (auto& c : voices)
                    if (c.order < v->order)
                        v = &c;
            }

            *v = Voice();
            v->active = true;
            v->drum = drum;
            v->pitch = pitch;
            v->vel = std::min (1.0f, std::max (0.0f, (float) velocity / 127.0f));
            v->delay = std::max (0, delaySamples);
            v->remaining = std::max (1, lengthSamples);
            v->order = ++counter;

            if (drum)
            {
                v->drumType = drums::typeForPitch (pitch);
            }
            else
            {
                v->inc = 440.0 * std::pow (2.0, ((double) pitch - 69.0) / 12.0) / sr;
                v->phase2 = 0.37;
            }
        }

        // Suelta todas las notas del sintetizador (la batería termina sola).
        void releaseAll() noexcept
        {
            for (auto& v : voices)
                if (v.active && ! v.drum && v.stage < 3)
                {
                    v.stage = 3;
                    v.remaining = 0;
                }
        }

        void render (float* l, float* r, int n, const InstrumentState& st) noexcept
        {
            const int wave = st.wave.load (std::memory_order_relaxed);
            const float a  = st.attack.load (std::memory_order_relaxed);
            const float d  = st.decay.load (std::memory_order_relaxed);
            const float s  = st.sustain.load (std::memory_order_relaxed);
            const float rl = st.release.load (std::memory_order_relaxed);

            const double atkSec = 0.002 + (double) a * a * 2.0;
            const double decSec = 0.01 + (double) d * d * 3.0;
            const double relSec = 0.01 + (double) rl * rl * 3.0;
            const float attackInc = (float) (1.0 / (atkSec * sr));
            const float decayStep = (float) ((1.0 - s) / (decSec * sr));
            const float relCoef = (float) std::exp (-6.9 / (relSec * sr));

            dsp::Biquad f;
            f.setLowpass (sr, 40.0 * std::pow (2.0, (double) st.cutoff.load (std::memory_order_relaxed) * 9.0),
                          0.6 + (double) st.resonance.load (std::memory_order_relaxed) * 8.0);

            for (auto& v : voices)
            {
                if (! v.active)
                    continue;

                for (int i = 0; i < n; ++i)
                {
                    if (v.delay > 0) { --v.delay; continue; }

                    float out = 0.0f;

                    if (v.drum)
                    {
                        out = renderDrum (v);
                    }
                    else
                    {
                        switch (v.stage)
                        {
                            case 0:  v.env += attackInc; if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 1; } break;
                            case 1:  v.env -= decayStep; if (v.env <= s)    { v.env = s;    v.stage = 2; } break;
                            case 2:  break;
                            default: v.env *= relCoef;   if (v.env < 1.0e-4f) v.active = false; break;
                        }

                        if (! v.active)
                            break;

                        if (v.remaining > 0 && --v.remaining == 0 && v.stage < 3)
                            v.stage = 3;

                        const float o1 = osc (wave, v.phase, v.inc);
                        const float o2 = osc (wave, v.phase2, v.inc * 1.004);
                        v.phase += v.inc;   if (v.phase >= 1.0)  v.phase -= 1.0;
                        v.phase2 += v.inc * 1.004; if (v.phase2 >= 1.0) v.phase2 -= 1.0;

                        const float x = (o1 + o2) * 0.5f;
                        const float y = f.b0 * x + v.z1;
                        v.z1 = f.b1 * x - f.a1 * y + v.z2;
                        v.z2 = f.b2 * x - f.a2 * y;

                        out = y * v.env * v.vel * 0.22f;
                    }

                    if (! v.active)
                        break;

                    l[i] += out;
                    r[i] += out;
                }
            }
        }

    private:
        struct Voice
        {
            bool active = false, drum = false;
            int drumType = 0, pitch = 60;
            float vel = 1.0f;
            int delay = 0, remaining = 0, stage = 0, age = 0;
            float env = 0.0f, z1 = 0.0f, z2 = 0.0f, aux1 = 0.0f;
            double phase = 0.0, phase2 = 0.0, inc = 0.0;
            uint64_t order = 0;
        };

        static float osc (int wave, double ph, double dt) noexcept
        {
            switch (wave)
            {
                case 0:  return (float) std::sin (dsp::kTwoPi * ph);
                case 1:  return (float) (2.0 * ph - 1.0) - dsp::polyBlep (ph, dt);
                case 2:
                {
                    float v = ph < 0.5 ? 1.0f : -1.0f;
                    v += dsp::polyBlep (ph, dt);
                    double p2 = ph + 0.5;
                    if (p2 >= 1.0) p2 -= 1.0;
                    return v - dsp::polyBlep (p2, dt);
                }
                default: return (float) (4.0 * std::fabs (ph - 0.5) - 1.0);
            }
        }

        float renderDrum (Voice& v) noexcept
        {
            const int age = v.age++;
            const double t = (double) age / sr;
            float out = 0.0f;

            switch (v.drumType)
            {
                case drums::Kick:
                {
                    v.phase += (45.0 + 130.0 * std::exp (-t / 0.03)) / sr;
                    out = (float) (std::sin (dsp::kTwoPi * v.phase) * std::exp (-t / 0.18));
                    if (age < 96) out += rng.next() * 0.25f * (1.0f - (float) age / 96.0f);
                    if (t > 0.9) v.active = false;
                    break;
                }
                case drums::Snare:
                {
                    const float nz = rng.next();
                    v.aux1 += 0.35f * (nz - v.aux1);
                    const float tone = (float) (std::sin (dsp::kTwoPi * 190.0 * t) * std::exp (-t / 0.07)) * 0.55f;
                    out = tone + (nz - v.aux1) * (float) std::exp (-t / 0.12) * 0.8f;
                    if (t > 0.6) v.active = false;
                    break;
                }
                case drums::HatClosed:
                case drums::HatOpen:
                {
                    const bool open = (v.drumType == drums::HatOpen);
                    const float nz = rng.next();
                    v.aux1 += 0.7f * (nz - v.aux1);
                    out = (nz - v.aux1) * (float) std::exp (-t / (open ? 0.28 : 0.03)) * 0.6f;
                    if (t > (open ? 1.2 : 0.2)) v.active = false;
                    break;
                }
                case drums::Clap:
                {
                    const float nz = rng.next();
                    v.aux1 += 0.3f * (nz - v.aux1);
                    const double env = t < 0.033 ? std::exp (-std::fmod (t, 0.011) / 0.0035)
                                                 : std::exp (-(t - 0.033) / 0.09) * 0.85;
                    out = (nz - v.aux1) * (float) env * 0.9f;
                    if (t > 0.6) v.active = false;
                    break;
                }
                case drums::TomLow:
                case drums::TomHigh:
                {
                    const double f0 = (v.drumType == drums::TomLow) ? 95.0 : 150.0;
                    v.phase += (f0 + 70.0 * std::exp (-t / 0.045)) / sr;
                    out = (float) (std::sin (dsp::kTwoPi * v.phase) * std::exp (-t / 0.2)) * 0.9f;
                    if (t > 0.8) v.active = false;
                    break;
                }
                default:   // Rim
                {
                    out = (float) ((std::sin (dsp::kTwoPi * 480.0 * t) + 0.6 * std::sin (dsp::kTwoPi * 1650.0 * t))
                                   * std::exp (-t / 0.012)) * 0.6f;
                    if (t > 0.08) v.active = false;
                    break;
                }
            }

            return out * v.vel;
        }

        double sr = 44100.0;
        uint64_t counter = 0;
        dsp::Rng rng;
        std::array<Voice, kVoices> voices;
    };
}
