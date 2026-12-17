#pragma once
// SaturMB - algoritmos de saturacion (C++ puro)
#include <algorithm>
#include <cmath>

namespace saturmb
{
// El orden es parte del formato de presets: los nuevos se agregan al final.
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
    Ampli,        // preamplificador de guitarra con bocina
    Transformador,// transformador, satura mas los graves
    Foldback,     // plegado de onda
    Difuso,       // emborrona y estira el audio
    OctavaAbajo,  // sub-octava + distorsion agresiva
    Destruir,     // bits + reduccion de frecuencia de muestreo + recorte
    NumAlgos
};

static const char* const algoNames[NumAlgos] = {
    "Limpio", "Tubo", "C\xC3\xA1lido", "Duro", "Cinta", "Diodo",
    "Cruce", "Bits", "Recorte", "Onda Completa", "Media Onda",
    "Ampli", "Transformador", "Foldback", "Difuso", "Octava Abajo", "Destruir"
};

// Estado por banda y canal
class Saturator
{
public:
    void prepare (double sampleRate)
    {
        const double pi = 3.14159265358979323846;
        auto onePole = [&] (double hz) { return (float) (1.0 - std::exp (-2.0 * pi * hz / sampleRate)); };
        tapeCoef = onePole (9000.0);
        ampCoef = onePole (5000.0);
        xfCoef = onePole (200.0);
        subCoef = onePole (1500.0);
        dcCoef = (float) (1.0 - 2.0 * pi * 12.0 / sampleRate);
        holdN = std::max (1, (int) std::lround (sampleRate / 16000.0));
        reset();
    }

    void reset()
    {
        tapeLp = dcX = dcY = ampLp = xfLp = slew = subLp = hold = 0.0f;
        prevX = 0.0f;
        flip = 1.0f;
        cnt = 0;
    }

    // d = diferencia (EQ - original) de la banda; drive = ganancia lineal previa
    inline float process (int algo, float d, float drive) noexcept
    {
        if (algo <= Limpio || algo >= NumAlgos)
            return d;

        const float x = d * drive;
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
            case Ampli:
            {
                // preamp asimetrico + recorte de bocina (paso bajo ~5 kHz)
                const float s = std::tanh (1.8f * x + 0.35f * x * x);
                ampLp += ampCoef * (s - ampLp);
                y = ampLp;
                break;
            }
            case Transformador:
            {
                // el nucleo satura primero en graves: se realza <200 Hz antes del recorte
                xfLp += xfCoef * (x - xfLp);
                const float pre = x + 0.7f * xfLp;
                y = std::tanh (0.8f * pre) * 1.1f;
                break;
            }
            case Foldback:
            {
                // onda triangular de periodo 4: identica a x cerca de 0 y se pliega en +-1
                const float t = 0.25f * x + 0.25f;
                y = 4.0f * std::fabs (t - std::round (t)) - 1.0f;
                break;
            }
            case Difuso:
            {
                // limitador de velocidad: estira y emborrona los transitorios
                const float maxStep = 0.12f;
                slew += std::clamp (x - slew, -maxStep, maxStep);
                y = std::tanh (slew * 1.3f);
                break;
            }
            case OctavaAbajo:
            {
                // divisor de frecuencia: cada cruce ascendente por cero invierte la sub-octava
                if (prevX <= 0.0f && x > 0.0f)
                    flip = -flip;
                prevX = x;
                const float sub = flip * std::fabs (x);
                subLp += subCoef * (sub - subLp);
                y = 0.6f * std::tanh (2.0f * x) + 0.9f * std::tanh (subLp);
                break;
            }
            case Destruir:
            {
                if (cnt++ % holdN == 0)
                    hold = std::round (std::clamp (x, -1.5f, 1.5f) * 48.0f) / 48.0f;
                y = std::clamp (hold * 1.5f, -1.0f, 1.0f);
                break;
            }
            default:
                y = x;
                break;
        }

        // Bloqueador de continua (diodo, rectificadores, ampli, etc.)
        const float out = y - dcX + dcCoef * dcY;
        dcX = y;
        dcY = out;
        return out / drive; // compensacion de nivel: la zona lineal conserva su ganancia
    }

private:
    float tapeCoef = 0.5f, ampCoef = 0.3f, xfCoef = 0.02f, subCoef = 0.1f, dcCoef = 0.999f;
    float tapeLp = 0, dcX = 0, dcY = 0, ampLp = 0, xfLp = 0, slew = 0, subLp = 0, hold = 0, prevX = 0, flip = 1.0f;
    int holdN = 4, cnt = 0;
};
} // namespace saturmb
