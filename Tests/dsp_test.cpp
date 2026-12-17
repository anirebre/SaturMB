// Prueba del motor DSP (sin JUCE):  g++ -std=c++17 -O2 -ISource Tests/dsp_test.cpp -o dsp_test
#include "../Source/Engine.h"
#include <cstdio>
#include <vector>

using namespace saturmb;

static const double kFs = 88200.0, kPi = 3.14159265358979323846;
static int failures = 0;

static void check (bool ok, const char* what)
{
    std::printf ("  [%s] %s\n", ok ? "ok" : "FALLO", what);
    if (! ok) ++failures;
}

static double rms (const std::vector<float>& v, size_t from)
{
    double s = 0;
    for (size_t i = from; i < v.size(); ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) (v.size() - from));
}

static SaturEngine makeEngine (BandParams base, int onlyBand = -1)
{
    SaturEngine e;
    e.prepare (kFs);
    for (int b = 0; b < kNumBands; ++b)
    {
        BandParams p = base;
        p.freq = 100.0f * std::pow (3.0f, (float) b);
        if (onlyBand >= 0 && b != onlyBand) { p.gainDb = 0.0f; p.algo = Limpio; }
        e.setTarget (b, p);
    }
    e.snapToTargets();
    return e;
}

// Devuelve la salida izquierda para un seno estereo
static std::vector<float> run (SaturEngine& e, double f, double amp, int n, float mix = 1.0f)
{
    std::vector<float> out;
    for (int i = 0; i < n; ++i)
    {
        float l = (float) (amp * std::sin (2 * kPi * f * i / kFs)), r = l;
        e.advance (1);
        e.process (l, r, mix);
        out.push_back (l);
    }
    return out;
}

int main()
{
    // 1) Limpio: salida = EQ paralelo exacto (+6 dB en la banda 3)
    std::printf ("Limpio / EQ paralelo\n");
    {
        BandParams p; p.q = 1.0f; p.algo = Limpio;
        SaturEngine e;
        e.prepare (kFs);
        for (int b = 0; b < kNumBands; ++b)
        {
            BandParams q = p; q.freq = 1000.0f * (b + 1); q.gainDb = b == 2 ? 6.0f : 0.0f;
            e.setTarget (b, q);
        }
        e.snapToTargets();
        auto out = run (e, 3000.0, 0.25, 44100);
        const double g = 20 * std::log10 (rms (out, 20000) / (0.25 / std::sqrt (2.0)));
        std::printf ("  ganancia a 3 kHz = %.2f dB\n", g);
        check (std::fabs (g - 6.0) < 0.1, "ganancia ~6 dB");
    }

    // 2) Todos los algoritmos: finitos, sin DC, acotados, en todos los modos de canal
    std::printf ("Algoritmos\n");
    for (int a = 0; a < NumAlgos; ++a)
    {
        BandParams base; base.gainDb = 9.0f; base.q = 0.71f; base.algo = a;
        SaturEngine e;
        e.prepare (kFs);
        for (int b = 0; b < kNumBands; ++b)
        {
            BandParams p = base; p.freq = 100.0f * std::pow (3.0f, (float) b); p.chan = b % 3;
            p.driveDb = 6.0f + 6.0f * (float) b; // 6..30 dB
            e.setTarget (b, p);
        }
        e.snapToTargets();
        double sum = 0, peak = 0; bool finite = true;
        const int N = 88200;
        for (int n = 0; n < N; ++n)
        {
            float l = (float) (0.5 * std::sin (2 * kPi * 440.0 * n / kFs) + 0.2 * std::sin (2 * kPi * 2500.0 * n / kFs)), r = -l;
            e.advance (1);
            e.process (l, r, 1.0f);
            if (! std::isfinite (l) || ! std::isfinite (r)) finite = false;
            if (n > N / 2) { sum += l; peak = std::max (peak, (double) std::fabs (l)); }
        }
        const double dc = sum / (N / 2);
        std::printf ("  %-14s finito=%d  DC=%+.5f  pico=%.3f\n", algoNames[a], finite, dc, peak);
        if (! finite || std::fabs (dc) > 0.01 || peak > 8.0) { ++failures; std::printf ("  [FALLO] %s\n", algoNames[a]); }
    }

    // 3) Drive: mas drive => mas armonicos (la salida se aleja de la del drive bajo)
    std::printf ("Drive\n");
    {
        BandParams p; p.gainDb = 9.0f; p.algo = Duro; p.driveDb = 0.0f;
        auto e1 = makeEngine (p);
        p.driveDb = 30.0f;
        auto e2 = makeEngine (p);
        auto o1 = run (e1, 300.0, 0.4, 44100), o2 = run (e2, 300.0, 0.4, 44100);
        double diff = 0;
        for (size_t i = 20000; i < o1.size(); ++i) diff += std::fabs (o1[i] - o2[i]);
        check (diff / 24100 > 1e-3, "drive 0 dB vs 30 dB producen salidas distintas");
    }

    // 4) Mix por banda: mix 0 equivale a Limpio
    std::printf ("Mix por banda\n");
    {
        BandParams p; p.gainDb = 9.0f; p.algo = Destruir; p.mix = 0.0f;
        auto e1 = makeEngine (p);
        p.algo = Limpio; p.mix = 1.0f;
        auto e2 = makeEngine (p);
        auto o1 = run (e1, 440.0, 0.3, 30000), o2 = run (e2, 440.0, 0.3, 30000);
        double maxd = 0;
        for (size_t i = 0; i < o1.size(); ++i) maxd = std::max (maxd, (double) std::fabs (o1[i] - o2[i]));
        std::printf ("  diferencia maxima = %.6f\n", maxd);
        check (maxd < 1e-4, "mix 0 == Limpio");
    }

    // 5) Level: -60 dB silencia la contribucion, +6 dB la duplica
    std::printf ("Level por banda\n");
    {
        BandParams p; p.gainDb = 9.0f; p.algo = Limpio;
        auto eRef = makeEngine (p);
        p.levelDb = kMinLevelDb;
        auto eOff = makeEngine (p);
        p.levelDb = 6.0206f;
        auto eUp = makeEngine (p);
        auto oRef = run (eRef, 440.0, 0.2, 44100);
        auto oOff = run (eOff, 440.0, 0.2, 44100);
        auto oUp = run (eUp, 440.0, 0.2, 44100);
        const double dry = 0.2 / std::sqrt (2.0);
        std::printf ("  rms dry=%.4f off=%.4f ref=%.4f up=%.4f\n", dry, rms (oOff, 20000), rms (oRef, 20000), rms (oUp, 20000));
        check (std::fabs (rms (oOff, 20000) - dry) < 1e-3, "level -inf => solo señal seca");
        check (rms (oUp, 20000) - dry > 1.7 * (rms (oRef, 20000) - dry), "level +6 dB ~ duplica lo añadido");
    }

    // 6) Mute / Solo / Bypass
    std::printf ("Solo / Mute / Bypass\n");
    {
        BandParams p; p.gainDb = 9.0f; p.algo = Tubo; p.driveDb = 18.0f;
        const double dry = 0.2 / std::sqrt (2.0);

        BandParams m = p; m.mute = true;
        auto eMute = makeEngine (m);
        check (std::fabs (rms (run (eMute, 440.0, 0.2, 44100), 20000) - dry) < 1e-3, "todas silenciadas => señal seca");

        // solo en la banda 1 (300 Hz): una senal de 3 kHz (banda 4) no debe cambiar
        SaturEngine e;
        e.prepare (kFs);
        for (int b = 0; b < kNumBands; ++b)
        {
            BandParams q = p; q.freq = 100.0f * std::pow (3.0f, (float) b); q.solo = (b == 0);
            e.setTarget (b, q);
        }
        e.snapToTargets();
        auto o = run (e, 8000.0, 0.2, 44100);
        std::printf ("  solo banda 1 con seno de 8 kHz: rms=%.4f dry=%.4f\n", rms (o, 20000), dry);
        check (std::fabs (rms (o, 20000) - dry) < 0.02 * dry + 1e-3, "solo aisla la banda grave");

        BandParams by = p; by.bypass = true;
        BandParams cl = p; cl.algo = Limpio;
        auto eBy = makeEngine (by), eCl = makeEngine (cl);
        auto oBy = run (eBy, 440.0, 0.3, 30000), oCl = run (eCl, 440.0, 0.3, 30000);
        double maxd = 0;
        for (size_t i = 0; i < oBy.size(); ++i) maxd = std::max (maxd, (double) std::fabs (oBy[i] - oCl[i]));
        check (maxd < 1e-4, "bypass == EQ limpio");
    }

    // 7) Tone: +12 dB de agudos sube el nivel de un seno de 8 kHz
    std::printf ("Tone\n");
    {
        BandParams p; p.gainDb = 12.0f; p.algo = Limpio;
        auto e0 = makeEngine (p);
        p.toneDb[2] = 12.0f;
        auto e1 = makeEngine (p);
        // freq banda 5 = 8100 Hz (100*3^4): el seno cae dentro de la banda
        const double r0 = rms (run (e0, 8100.0, 0.1, 44100), 20000), r1 = rms (run (e1, 8100.0, 0.1, 44100), 20000);
        std::printf ("  rms sin tone=%.4f con +12 dB agudos=%.4f\n", r0, r1);
        check (r1 > r0 * 1.3, "tone agudos aumenta lo añadido");
    }

    // 8) Dynamics: compresion reduce picos; gate atenua señal baja
    std::printf ("Dynamics\n");
    {
        BandParams p; p.gainDb = 12.0f; p.algo = Limpio; p.dyn = 0.0f;
        auto eN = makeEngine (p);
        p.dyn = 1.0f;
        auto eC = makeEngine (p);
        p.dyn = -1.0f;
        auto eG = makeEngine (p);

        const double dry = 0.8 / std::sqrt (2.0);
        const double loudN = rms (run (eN, 300.0, 0.8, 44100), 20000) - dry;
        const double loudC = rms (run (eC, 300.0, 0.8, 44100), 20000) - dry;
        std::printf ("  añadido fuerte: sin dyn=%.4f compresion=%.4f\n", loudN, loudC);
        check (std::fabs (loudC - loudN) > 1e-3, "compresion modifica el nivel añadido");

        auto eN2 = makeEngine ([] { BandParams q; q.gainDb = 12.0f; q.algo = Limpio; return q; }());
        const double dry2 = 0.004 / std::sqrt (2.0);
        const double quietN = rms (run (eN2, 300.0, 0.004, 44100), 20000) - dry2;
        const double quietG = rms (run (eG, 300.0, 0.004, 44100), 20000) - dry2;
        std::printf ("  añadido suave: sin dyn=%.6f gate=%.6f\n", quietN, quietG);
        check (quietG < quietN * 0.5, "gate atenua señal baja");
    }

    // 9) Variaciones rapidas de parametros no generan NaN
    std::printf ("Automatizacion\n");
    {
        BandParams p; p.gainDb = 9.0f; p.algo = OctavaAbajo;
        SaturEngine e = makeEngine (p);
        bool finite = true;
        for (int n = 0; n < 88200; ++n)
        {
            if (n % 441 == 0)
                for (int b = 0; b < kNumBands; ++b)
                {
                    BandParams q = p;
                    q.algo = (n / 441 + b) % NumAlgos;
                    q.freq = 50.0f + (float) ((n / 441 * 397 + b * 811) % 15000);
                    q.driveDb = (float) ((n / 441) % 37);
                    q.dyn = ((n / 441) % 5 - 2) * 0.5f;
                    q.toneDb[(n / 441) % 4] = (float) ((n / 441) % 25 - 12);
                    q.levelDb = (float) ((n / 441) % 73 - 60);
                    q.solo = (n / 441) % 7 == 0;
                    e.setTarget (b, q);
                }
            float l = (float) (0.4 * std::sin (2 * kPi * 330.0 * n / kFs)), r = l;
            e.advance (1);
            e.process (l, r, 1.0f);
            if (! std::isfinite (l) || ! std::isfinite (r)) finite = false;
        }
        check (finite, "salida finita con automatizacion extrema");
    }

    std::printf (failures ? "FALLO (%d)\n" : "OK\n", failures);
    return failures ? 1 : 0;
}
