// TAPDAW - por TAPELAB
// Efectos de audio (solo C++ estándar). Todos los parámetros son valores 0..1
// guardados como atómicos: la interfaz los mueve y el hilo de audio los lee.
#pragma once

#include "Dsp.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace tap
{
    enum class EffectKind : int { None = 0, Filter, EQ, Compressor, Distortion, Delay, Reverb, Chorus, Count };

    struct EffectInfo
    {
        const char* name;
        int numParams;
        const char* paramNames[6];
        float defaults[6];
    };

    inline const EffectInfo& effectInfo (EffectKind k)
    {
        static const EffectInfo table[] = {
            { "Ninguno",      0, {}, {} },
            { "Filtro",       3, { "Corte", "Resonancia", "Tipo" },                                { 0.7f, 0.2f, 0.0f } },
            { "Ecualizador",  4, { "Graves", "Medios", "Agudos", "Frec. medios" },                 { 0.5f, 0.5f, 0.5f, 0.5f } },
            { "Compresor",    5, { "Umbral", "Ratio", "Ataque", "Relajación", "Ganancia" },        { 0.6f, 0.2f, 0.15f, 0.3f, 0.2f } },
            { "Distorsión",   4, { "Drive", "Tono", "Mezcla", "Nivel" },                           { 0.3f, 0.7f, 1.0f, 0.5f } },
            { "Delay",        4, { "Tiempo", "Realim.", "Mezcla", "Tono" },                        { 0.45f, 0.4f, 0.3f, 0.7f } },
            { "Reverb",       4, { "Tamaño", "Amortig.", "Ancho", "Mezcla" },                      { 0.6f, 0.4f, 1.0f, 0.25f } },
            { "Chorus",       3, { "Velocidad", "Profundidad", "Mezcla" },                         { 0.25f, 0.5f, 0.5f } },
        };

        const int i = (int) k;
        return table[(i >= 0 && i < (int) EffectKind::Count) ? i : 0];
    }

    //==============================================================================
    class Effect
    {
    public:
        static constexpr int kMaxParams = 6;

        explicit Effect (EffectKind k) : kind_ (k)
        {
            const EffectInfo& info = effectInfo (k);

            for (int p = 0; p < kMaxParams; ++p)
                params[(size_t) p].store (p < info.numParams ? info.defaults[p] : 0.0f);
        }

        virtual ~Effect() = default;

        virtual void prepare (double sampleRate) { sr = sampleRate > 0.0 ? sampleRate : 44100.0; }
        virtual void process (float* l, float* r, int n, double bpm) = 0;

        EffectKind kind() const noexcept { return kind_; }
        float get (int i) const noexcept { return params[(size_t) i].load (std::memory_order_relaxed); }
        void set (int i, float v) noexcept { params[(size_t) i].store (dsp::clamp01 (v), std::memory_order_relaxed); }

    protected:
        static void copyCoefs (dsp::Biquad& dst, const dsp::Biquad& src) noexcept
        {
            dst.b0 = src.b0; dst.b1 = src.b1; dst.b2 = src.b2; dst.a1 = src.a1; dst.a2 = src.a2;
        }

        double sr = 44100.0;

    private:
        EffectKind kind_;
        std::array<std::atomic<float>, kMaxParams> params;
    };

    //==============================================================================
    class FilterFx : public Effect
    {
    public:
        FilterFx() : Effect (EffectKind::Filter) {}

        void prepare (double s) override { Effect::prepare (s); fl.reset(); fr.reset(); }

        void process (float* l, float* r, int n, double) override
        {
            const double f = 20.0 * std::pow (2.0, (double) get (0) * 10.0);
            const double q = 0.5 + (double) get (1) * 9.0;
            const float type = get (2);

            if (type < 0.34f)      fl.setLowpass (sr, f, q);
            else if (type < 0.67f) fl.setBandpass (sr, f, q);
            else                   fl.setHighpass (sr, f, q);

            copyCoefs (fr, fl);

            for (int i = 0; i < n; ++i)
            {
                l[i] = fl.process (l[i]);
                r[i] = fr.process (r[i]);
            }
        }

    private:
        dsp::Biquad fl, fr;
    };

    //==============================================================================
    class EqFx : public Effect
    {
    public:
        EqFx() : Effect (EffectKind::EQ) {}

        void prepare (double s) override
        {
            Effect::prepare (s);
            for (auto* b : { &lowL, &lowR, &midL, &midR, &highL, &highR }) b->reset();
        }

        void process (float* l, float* r, int n, double) override
        {
            const double lowDb  = ((double) get (0) - 0.5) * 24.0;
            const double midDb  = ((double) get (1) - 0.5) * 24.0;
            const double highDb = ((double) get (2) - 0.5) * 24.0;
            const double midF   = 200.0 * std::pow (2.0, (double) get (3) * 5.0);

            lowL.setLowShelf (sr, 120.0, lowDb);
            midL.setPeak (sr, midF, 0.9, midDb);
            highL.setHighShelf (sr, 6000.0, highDb);
            copyCoefs (lowR, lowL); copyCoefs (midR, midL); copyCoefs (highR, highL);

            for (int i = 0; i < n; ++i)
            {
                l[i] = highL.process (midL.process (lowL.process (l[i])));
                r[i] = highR.process (midR.process (lowR.process (r[i])));
            }
        }

    private:
        dsp::Biquad lowL, lowR, midL, midR, highL, highR;
    };

    //==============================================================================
    class CompressorFx : public Effect
    {
    public:
        CompressorFx() : Effect (EffectKind::Compressor) {}

        void prepare (double s) override { Effect::prepare (s); env = 0.0f; }

        void process (float* l, float* r, int n, double) override
        {
            const float thr    = -60.0f + get (0) * 60.0f;
            const float ratio  = 1.0f + get (1) * 19.0f;
            const double atk   = 0.0005 + (double) get (2) * (double) get (2) * 0.0995;
            const double rel   = 0.02 + (double) get (3) * (double) get (3) * 0.48;
            const float makeup = dsp::dbToGain (get (4) * 24.0f);
            const float ca = dsp::onePoleCoef (atk, sr);
            const float cr = dsp::onePoleCoef (rel, sr);

            for (int i = 0; i < n; ++i)
            {
                const float lev = std::max (std::abs (l[i]), std::abs (r[i]));
                env += (lev > env ? ca : cr) * (lev - env);

                const float over = dsp::gainToDb (env) - thr;
                const float gr = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
                const float g = dsp::dbToGain (-gr) * makeup;

                l[i] *= g;
                r[i] *= g;
            }
        }

    private:
        float env = 0.0f;
    };

    //==============================================================================
    class DistortionFx : public Effect
    {
    public:
        DistortionFx() : Effect (EffectKind::Distortion) {}

        void prepare (double s) override { Effect::prepare (s); lpL = lpR = 0.0f; }

        void process (float* l, float* r, int n, double) override
        {
            const float pre = 1.0f + get (0) * 40.0f;
            const double fc = 500.0 * std::pow (2.0, (double) get (1) * 6.0);
            const float a = (float) (1.0 - std::exp (-dsp::kTwoPi * std::min (fc, sr * 0.45) / sr));
            const float mix = get (2);
            const float level = get (3) * 2.0f;

            for (int i = 0; i < n; ++i)
            {
                const float dl = l[i], dr = r[i];
                lpL += a * (std::tanh (dl * pre) * 0.8f - lpL);
                lpR += a * (std::tanh (dr * pre) * 0.8f - lpR);
                l[i] = (dl * (1.0f - mix) + lpL * mix) * level;
                r[i] = (dr * (1.0f - mix) + lpR * mix) * level;
            }
        }

    private:
        float lpL = 0.0f, lpR = 0.0f;
    };

    //==============================================================================
    class DelayFx : public Effect
    {
    public:
        DelayFx() : Effect (EffectKind::Delay) {}

        void prepare (double s) override
        {
            Effect::prepare (s);
            len = (size_t) (3.3 * sr) + 8;
            bufL.assign (len, 0.0f);
            bufR.assign (len, 0.0f);
            w = 0;
            cur = -1.0;
            lpL = lpR = 0.0f;
        }

        void process (float* l, float* r, int n, double bpm) override
        {
            static const double kBeats[8] = { 0.125, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0 };

            const int idx = std::min (7, (int) (get (0) * 7.999f));
            double target = kBeats[idx] * 60.0 / std::max (20.0, bpm) * sr;
            target = std::min (target, (double) (len - 4));

            if (cur < 0.0)
                cur = target;

            const float fb = get (1) * 0.92f;
            const float mix = get (2);
            const double fc = 1000.0 * std::pow (2.0, (double) get (3) * 4.3);
            const float a = (float) (1.0 - std::exp (-dsp::kTwoPi * std::min (fc, sr * 0.45) / sr));

            for (int i = 0; i < n; ++i)
            {
                cur += (target - cur) * 0.0008;

                double rp = (double) w - cur;
                if (rp < 0.0) rp += (double) len;

                const size_t i0 = (size_t) rp % len;
                const size_t i1 = (i0 + 1) % len;
                const float fr = (float) (rp - std::floor (rp));

                const float dl = bufL[i0] + (bufL[i1] - bufL[i0]) * fr;
                const float dr = bufR[i0] + (bufR[i1] - bufR[i0]) * fr;

                lpL += a * (dl - lpL);
                lpR += a * (dr - lpR);

                bufL[w] = l[i] + lpL * fb;
                bufR[w] = r[i] + lpR * fb;
                if (++w >= len) w = 0;

                l[i] += dl * mix;
                r[i] += dr * mix;
            }
        }

    private:
        std::vector<float> bufL, bufR;
        size_t len = 8, w = 0;
        double cur = -1.0;
        float lpL = 0.0f, lpR = 0.0f;
    };

    //==============================================================================
    // Reverb tipo "Freeverb": 8 peines en paralelo + 4 pasa-todo en serie por canal.
    class ReverbFx : public Effect
    {
    public:
        ReverbFx() : Effect (EffectKind::Reverb) {}

        void prepare (double s) override
        {
            Effect::prepare (s);
            static const int combs[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
            static const int aps[4] = { 556, 441, 341, 225 };
            const double k = sr / 44100.0;

            for (int i = 0; i < 8; ++i)
            {
                combL[(size_t) i].init ((size_t) std::max (8.0, combs[i] * k));
                combR[(size_t) i].init ((size_t) std::max (8.0, (combs[i] + 23) * k));
            }

            for (int i = 0; i < 4; ++i)
            {
                apL[(size_t) i].init ((size_t) std::max (8.0, aps[i] * k));
                apR[(size_t) i].init ((size_t) std::max (8.0, (aps[i] + 23) * k));
            }
        }

        void process (float* l, float* r, int n, double) override
        {
            const float fb = 0.7f + get (0) * 0.28f;
            const float damp = get (1) * 0.4f;
            const float width = get (2);
            const float mix = get (3);
            const float wet = mix * 3.0f;
            const float wet1 = wet * (width * 0.5f + 0.5f);
            const float wet2 = wet * ((1.0f - width) * 0.5f);
            const float dry = 1.0f - mix;

            for (int i = 0; i < n; ++i)
            {
                const float in = (l[i] + r[i]) * 0.015f;
                float oL = 0.0f, oR = 0.0f;

                for (size_t c = 0; c < 8; ++c)
                {
                    oL += combL[c].process (in, fb, damp);
                    oR += combR[c].process (in, fb, damp);
                }

                for (size_t a = 0; a < 4; ++a)
                {
                    oL = apL[a].process (oL);
                    oR = apR[a].process (oR);
                }

                l[i] = l[i] * dry + oL * wet1 + oR * wet2;
                r[i] = r[i] * dry + oR * wet1 + oL * wet2;
            }
        }

    private:
        struct Comb
        {
            std::vector<float> buf;
            size_t idx = 0;
            float store = 0.0f;

            void init (size_t n) { buf.assign (n, 0.0f); idx = 0; store = 0.0f; }

            float process (float in, float fb, float damp) noexcept
            {
                const float out = buf[idx];
                store = out * (1.0f - damp) + store * damp;
                if (std::abs (store) < 1.0e-20f) store = 0.0f;
                buf[idx] = in + store * fb;
                if (++idx >= buf.size()) idx = 0;
                return out;
            }
        };

        struct Allpass
        {
            std::vector<float> buf;
            size_t idx = 0;

            void init (size_t n) { buf.assign (n, 0.0f); idx = 0; }

            float process (float in) noexcept
            {
                const float b = buf[idx];
                const float out = -in + b;
                buf[idx] = in + b * 0.5f;
                if (++idx >= buf.size()) idx = 0;
                return out;
            }
        };

        std::array<Comb, 8> combL, combR;
        std::array<Allpass, 4> apL, apR;
    };

    //==============================================================================
    class ChorusFx : public Effect
    {
    public:
        ChorusFx() : Effect (EffectKind::Chorus) {}

        void prepare (double s) override
        {
            Effect::prepare (s);
            len = (size_t) (0.08 * sr) + 8;
            bufL.assign (len, 0.0f);
            bufR.assign (len, 0.0f);
            w = 0;
            phase = 0.0;
        }

        void process (float* l, float* r, int n, double) override
        {
            const double rate = 0.1 + (double) get (0) * (double) get (0) * 5.0;
            const double depthMs = 1.0 + (double) get (1) * 7.0;
            const float mix = get (2);
            const double baseS = 0.012 * sr;
            const double depthS = depthMs * 0.001 * sr;
            const double inc = rate / sr;

            for (int i = 0; i < n; ++i)
            {
                bufL[w] = l[i];
                bufR[w] = r[i];

                const double lfoL = std::sin (dsp::kTwoPi * phase);
                const double lfoR = std::sin (dsp::kTwoPi * (phase + 0.25));
                const float wl = readFrac (bufL, baseS + depthS * lfoL);
                const float wr = readFrac (bufR, baseS + depthS * lfoR);

                l[i] = l[i] * (1.0f - mix * 0.4f) + wl * mix;
                r[i] = r[i] * (1.0f - mix * 0.4f) + wr * mix;

                phase += inc;
                if (phase >= 1.0) phase -= 1.0;
                if (++w >= len) w = 0;
            }
        }

    private:
        float readFrac (const std::vector<float>& b, double delay) const noexcept
        {
            double rp = (double) w - delay;
            while (rp < 0.0) rp += (double) len;

            const size_t i0 = (size_t) rp % len;
            const size_t i1 = (i0 + 1) % len;
            const float fr = (float) (rp - std::floor (rp));
            return b[i0] + (b[i1] - b[i0]) * fr;
        }

        std::vector<float> bufL, bufR;
        size_t len = 8, w = 0;
        double phase = 0.0;
    };

    //==============================================================================
    inline std::unique_ptr<Effect> createEffect (EffectKind k, double sampleRate)
    {
        std::unique_ptr<Effect> fx;

        switch (k)
        {
            case EffectKind::Filter:      fx = std::make_unique<FilterFx>(); break;
            case EffectKind::EQ:          fx = std::make_unique<EqFx>(); break;
            case EffectKind::Compressor:  fx = std::make_unique<CompressorFx>(); break;
            case EffectKind::Distortion:  fx = std::make_unique<DistortionFx>(); break;
            case EffectKind::Delay:       fx = std::make_unique<DelayFx>(); break;
            case EffectKind::Reverb:      fx = std::make_unique<ReverbFx>(); break;
            case EffectKind::Chorus:      fx = std::make_unique<ChorusFx>(); break;
            default: break;
        }

        if (fx != nullptr)
            fx->prepare (sampleRate);

        return fx;
    }
}
