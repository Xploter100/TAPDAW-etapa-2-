// TAPDAW - por TAPELAB
// Utilidades de DSP (solo C++ estándar, sin JUCE).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tap::dsp
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kTwoPi = 2.0 * kPi;

    inline float clamp01 (float x) noexcept { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
    inline float gainToDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }

    // Elimina valores no numéricos o enormes (protege los oídos y los altavoces).
    inline float sanitize (float x) noexcept
    {
        if (! (x == x)) return 0.0f;                 // NaN
        return x > 8.0f ? 8.0f : (x < -8.0f ? -8.0f : x);
    }

    // Ruido blanco (xorshift)
    struct Rng
    {
        uint32_t s = 22222u;
        float next() noexcept
        {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            return (float) s * (1.0f / 2147483648.0f) - 1.0f;
        }
    };

    // Filtro biquad (fórmulas del "Audio EQ Cookbook" de R. Bristow-Johnson)
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void reset() noexcept { z1 = z2 = 0.0f; }

        float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void set (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
        {
            b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
            a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
        }

        static double limitFreq (double sr, double f) noexcept { return std::min (std::max (f, 10.0), sr * 0.45); }

        void setLowpass (double sr, double f, double q) noexcept
        {
            const double w = kTwoPi * limitFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            set ((1 - c) * 0.5, 1 - c, (1 - c) * 0.5, 1 + al, -2 * c, 1 - al);
        }
        void setHighpass (double sr, double f, double q) noexcept
        {
            const double w = kTwoPi * limitFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            set ((1 + c) * 0.5, -(1 + c), (1 + c) * 0.5, 1 + al, -2 * c, 1 - al);
        }
        void setBandpass (double sr, double f, double q) noexcept
        {
            const double w = kTwoPi * limitFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            set (al, 0.0, -al, 1 + al, -2 * c, 1 - al);
        }
        void setPeak (double sr, double f, double q, double gainDb) noexcept
        {
            const double A = std::pow (10.0, gainDb / 40.0);
            const double w = kTwoPi * limitFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
        }
        void setLowShelf (double sr, double f, double gainDb) noexcept
        {
            const double A = std::pow (10.0, gainDb / 40.0);
            const double w = kTwoPi * limitFreq (sr, f) / sr, c = std::cos (w);
            const double al = std::sin (w) * 0.5 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al;
            set (A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
                 (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
        }
        void setHighShelf (double sr, double f, double gainDb) noexcept
        {
            const double A = std::pow (10.0, gainDb / 40.0);
            const double w = kTwoPi * limitFreq (sr, f) / sr, c = std::cos (w);
            const double al = std::sin (w) * 0.5 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al;
            set (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
                 (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
        }
    };

    // Corrección PolyBLEP: reduce el aliasing de sierra y cuadrada.
    inline float polyBlep (double t, double dt) noexcept
    {
        if (t < dt)       { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }

    // Coeficiente de un suavizador de un polo para un tiempo en segundos.
    inline float onePoleCoef (double seconds, double sr) noexcept
    {
        return (float) (1.0 - std::exp (-1.0 / std::max (1.0e-6, seconds * sr)));
    }
}
