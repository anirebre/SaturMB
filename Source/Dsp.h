#pragma once
// SaturMB - utilidades DSP en C++ puro (sin dependencias de JUCE)
#include <algorithm>
#include <cmath>
#include <complex>

namespace saturmb
{
constexpr int kNumBands = 5;
constexpr float kMinGainDb = 0.0f;
constexpr float kMaxGainDb = 15.0f;

enum class BandShape { LowShelf, Bell, HighShelf };

inline BandShape shapeForBand (int band)
{
    return band == 0 ? BandShape::LowShelf : (band == kNumBands - 1 ? BandShape::HighShelf : BandShape::Bell);
}

struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};

// Coeficientes RBJ (Audio EQ Cookbook), normalizados por a0
inline BiquadCoeffs makeBand (BandShape shape, double fs, double freq, double q, double gainDb)
{
    const double pi = 3.14159265358979323846;
    freq = std::clamp (freq, 10.0, fs * 0.49);
    q = std::max (q, 0.05);

    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * pi * freq / fs;
    const double cw = std::cos (w0), sw = std::sin (w0);
    const double alpha = sw / (2.0 * q);
    double b0, b1, b2, a0, a1, a2;

    switch (shape)
    {
        case BandShape::Bell:
            b0 = 1.0 + alpha * A;  b1 = -2.0 * cw;  b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A;  a1 = -2.0 * cw;  a2 = 1.0 - alpha / A;
            break;
        case BandShape::LowShelf:
        {
            const double t = 2.0 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) - (A - 1) * cw + t);
            b1 = 2.0 * A * ((A - 1) - (A + 1) * cw);
            b2 = A * ((A + 1) - (A - 1) * cw - t);
            a0 = (A + 1) + (A - 1) * cw + t;
            a1 = -2.0 * ((A - 1) + (A + 1) * cw);
            a2 = (A + 1) + (A - 1) * cw - t;
            break;
        }
        default: // HighShelf
        {
            const double t = 2.0 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) + (A - 1) * cw + t);
            b1 = -2.0 * A * ((A - 1) + (A + 1) * cw);
            b2 = A * ((A + 1) + (A - 1) * cw - t);
            a0 = (A + 1) - (A - 1) * cw + t;
            a1 = 2.0 * ((A - 1) - (A + 1) * cw);
            a2 = (A + 1) - (A - 1) * cw - t;
            break;
        }
    }

    BiquadCoeffs c;
    c.b0 = b0 / a0;  c.b1 = b1 / a0;  c.b2 = b2 / a0;
    c.a1 = a1 / a0;  c.a2 = a2 / a0;
    return c;
}

// Forma transpuesta II en doble precision
struct Biquad
{
    BiquadCoeffs c;
    double z1 = 0.0, z2 = 0.0;

    void reset() { z1 = z2 = 0.0; }

    inline double process (double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
};

// Respuesta en magnitud (dB) a la frecuencia f
inline double magnitudeDb (const BiquadCoeffs& c, double f, double fs)
{
    const double w = 2.0 * 3.14159265358979323846 * f / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    const std::complex<double> num = c.b0 + c.b1 * z1 + c.b2 * z2;
    const std::complex<double> den = 1.0 + c.a1 * z1 + c.a2 * z2;
    return 20.0 * std::log10 (std::abs (num / den) + 1.0e-12);
}
} // namespace saturmb
