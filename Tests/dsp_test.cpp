// Prueba rapida del motor DSP (sin JUCE):  g++ -std=c++17 -O2 -ISource Tests/dsp_test.cpp -o dsp_test
#include "../Source/Engine.h"
#include <cstdio>
#include <vector>

using namespace saturmb;

static double rms (const std::vector<float>& v, size_t from)
{
    double s = 0;
    for (size_t i = from; i < v.size(); ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) (v.size() - from));
}

int main()
{
    const double fs = 88200.0;
    int failures = 0;
    const double pi = 3.14159265358979323846;

    // 1) Modo Limpio: la salida debe ser exactamente el EQ paralelo (+gain de la banda en su frecuencia)
    {
        SaturEngine e;
        e.prepare (fs);
        for (int b = 0; b < kNumBands; ++b)
        {
            BandParams p; p.freq = 1000.0f * (b + 1); p.gainDb = b == 2 ? 6.0f : 0.0f; p.q = 1.0f; p.algo = Limpio;
            e.setTarget (b, p);
        }
        e.snapToTargets();
        std::vector<float> out;
        const double f = 3000.0;
        for (int n = 0; n < 44100; ++n)
        {
            float l = (float) (0.25 * std::sin (2 * pi * f * n / fs)), r = l;
            e.process (l, r, 1.0f);
            out.push_back (l);
        }
        const double gainDb = 20 * std::log10 (rms (out, 20000) / (0.25 / std::sqrt (2.0)));
        std::printf ("Limpio: ganancia a 3 kHz = %.2f dB (esperado ~6.00)\n", gainDb);
        if (std::fabs (gainDb - 6.0) > 0.1) ++failures;
    }

    // 2) Todos los algoritmos: salida finita, sin DC, acotada
    for (int a = 0; a < NumAlgos; ++a)
    {
        SaturEngine e;
        e.prepare (fs);
        for (int b = 0; b < kNumBands; ++b)
        {
            BandParams p; p.freq = 100.0f * std::pow (3.0f, (float) b); p.gainDb = 9.0f; p.q = 0.71f; p.algo = a; p.chan = b % 3;
            e.setTarget (b, p);
        }
        e.snapToTargets();
        double sum = 0, peak = 0; bool finite = true;
        const int N = 88200;
        for (int n = 0; n < N; ++n)
        {
            float l = (float) (0.5 * std::sin (2 * pi * 440.0 * n / fs) + 0.2 * std::sin (2 * pi * 2500.0 * n / fs)), r = -l;
            e.advance (1);
            e.process (l, r, 1.0f);
            if (! std::isfinite (l) || ! std::isfinite (r)) finite = false;
            if (n > N / 2) { sum += l; peak = std::max (peak, (double) std::fabs (l)); }
        }
        const double dc = sum / (N / 2);
        std::printf ("%-14s finito=%d  DC=%+.5f  pico=%.3f\n", algoNames[a], finite, dc, peak);
        if (! finite || std::fabs (dc) > 0.01 || peak > 8.0) ++failures;
    }

    std::printf (failures ? "FALLO (%d)\n" : "OK\n", failures);
    return failures ? 1 : 0;
}
