#pragma once
// SaturMB - algoritmos de saturacion (C++ puro)
#include <algorithm>
#include <cmath>

namespace saturmb
{
enum Algo
{
    Limpio = 0,   // EQ paralelo sin procesar
    Tubo,         // valvula, asimetrica y suave
    Calido,       // valvula calida, armonicos pares suaves
    Duro,         // transistor / soft-clip cubico
    Cinta,        // cinta, redondeada y con perdida de agudos
    Diodo,        // diodo, recorte asimetrico
    Cruce,        // clase B, distorsion de cruce
    Bits,         // reduccion de bits
    Recorte,      // clipping digital duro
    OndaCompleta, // rectificacion de onda completa
    MediaOnda,    // rectificacion de media onda
    NumAlgos
};

static const char* const algoNames[NumAlgos] = {
    "Limpio", "Tubo", "C\xC3\xA1lido", "Duro", "Cinta", "Diodo",
    "Cruce", "Bits", "Recorte", "Onda Completa", "Media Onda"
};

// Estado por banda y canal: filtro de cinta + bloqueador de continua
class Saturator
{
public:
    void prepare (double sampleRate)
    {
        const double pi = 3.14159265358979323846;
        tapeCoef = (float) (1.0 - std::exp (-2.0 * pi * 9000.0 / sampleRate));
        dcCoef = (float) (1.0 - 2.0 * pi * 12.0 / sampleRate);
        reset();
    }

    void reset() { tapeLp = dcX = dcY = 0.0f; }

    // d = diferencia (EQ - original) de la banda
    inline float process (int algo, float d) noexcept
    {
        if (algo <= Limpio || algo >= NumAlgos)
            return d;

        const float x = d * kDrive;
        float y = 0.0f;

        switch (algo)
        {
            case Tubo:
                y = x >= 0.0f ? 1.0f - std::exp (-x)
                              : -0.8f * (1.0f - std::exp (x / 0.8f));
                break;
            case Calido:
            {
                const float t = std::tanh (x);
                y = t + 0.2f * t * t;
                break;
            }
            case Duro:
            {
                const float c = std::clamp (x, -1.0f, 1.0f);
                y = 1.5f * (c - (c * c * c) / 3.0f);
                break;
            }
            case Cinta:
            {
                const float s = 0.63661977f * std::atan (1.6f * x);
                tapeLp += tapeCoef * (s - tapeLp);
                y = tapeLp;
                break;
            }
            case Diodo:
                y = x >= 0.0f ? x / (1.0f + x) : 0.35f * std::tanh (x / 0.35f);
                break;
            case Cruce:
            {
                const float ax = std::fabs (x);
                const float v = ax < 0.12f ? 0.0f : ax - 0.12f;
                y = std::tanh (1.5f * (x < 0.0f ? -v : v));
                break;
            }
            case Bits:
                y = std::round (std::clamp (x, -1.0f, 1.0f) * 16.0f) / 16.0f;
                break;
            case Recorte:
                y = std::clamp (x, -1.0f, 1.0f);
                break;
            case OndaCompleta:
                y = std::fabs (x);
                break;
            case MediaOnda:
                y = std::max (x, 0.0f);
                break;
            default:
                y = x;
                break;
        }

        // Bloqueador de continua (necesario para diodo, rectificadores, etc.)
        const float out = y - dcX + dcCoef * dcY;
        dcX = y;
        dcY = out;
        return out / kDrive;
    }

private:
    static constexpr float kDrive = 3.0f;
    float tapeCoef = 0.5f, dcCoef = 0.999f;
    float tapeLp = 0.0f, dcX = 0.0f, dcY = 0.0f;
};
} // namespace saturmb
