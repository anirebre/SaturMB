#pragma once
// SaturMB - motor: EQ paralelo de 5 bandas -> diferencia -> saturacion por banda
#include "Dsp.h"
#include "Saturators.h"

namespace saturmb
{
struct BandParams
{
    float freq = 1000.0f;
    float gainDb = 0.0f;
    float q = 0.71f;
    int algo = Tubo;
    int chan = 0; // 0 = Stereo, 1 = Mid, 2 = Side
};

class SaturEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        smoothAlpha32 = 1.0 - std::exp (-32.0 / (fs * 0.010));
        for (auto& b : sat)
            for (auto& s : b)
                s.prepare (fs);
        reset();
    }

    void reset()
    {
        for (auto& b : filt)
            for (auto& f : b)
                f.reset();
        for (auto& b : sat)
            for (auto& s : b)
                s.reset();
    }

    void setTarget (int band, const BandParams& p) { target[band] = p; }

    void snapToTargets()
    {
        for (int b = 0; b < kNumBands; ++b)
        {
            cur[b] = target[b];
            updateCoeffs (b);
        }
    }

    // Llamar cada <= 32 muestras para suavizar parametros
    void advance (int numSamples)
    {
        const double a = 1.0 - std::pow (1.0 - smoothAlpha32, numSamples / 32.0);
        for (int b = 0; b < kNumBands; ++b)
        {
            cur[b].freq = (float) std::exp (std::log ((double) cur[b].freq)
                                            + a * (std::log ((double) target[b].freq) - std::log ((double) cur[b].freq)));
            cur[b].gainDb += (float) a * (target[b].gainDb - cur[b].gainDb);
            cur[b].q += (float) a * (target[b].q - cur[b].q);
            cur[b].algo = target[b].algo;
            cur[b].chan = target[b].chan;
            updateCoeffs (b);
        }
    }

    inline void process (float& l, float& r, float mix) noexcept
    {
        const double xl = l, xr = r;
        float addL = 0.0f, addR = 0.0f;

        for (int b = 0; b < kNumBands; ++b)
        {
            const float dl = (float) (filt[b][0].process (xl) - xl);
            const float dr = (float) (filt[b][1].process (xr) - xr);
            const int algo = cur[b].algo;

            if (cur[b].chan == 0)
            {
                addL += sat[b][0].process (algo, dl);
                addR += sat[b][1].process (algo, dr);
            }
            else
            {
                const float m = 0.5f * (dl + dr), s = 0.5f * (dl - dr);
                if (cur[b].chan == 1)
                {
                    const float y = sat[b][0].process (algo, m);
                    addL += y;
                    addR += y;
                }
                else
                {
                    const float y = sat[b][1].process (algo, s);
                    addL += y;
                    addR -= y;
                }
            }
        }

        l = (float) (xl + (double) mix * addL);
        r = (float) (xr + (double) mix * addR);
    }

private:
    void updateCoeffs (int b)
    {
        const auto c = makeBand (shapeForBand (b), fs, cur[b].freq, cur[b].q, cur[b].gainDb);
        filt[b][0].c = c;
        filt[b][1].c = c;
    }

    double fs = 88200.0, smoothAlpha32 = 0.1;
    BandParams target[kNumBands], cur[kNumBands];
    Biquad filt[kNumBands][2];
    Saturator sat[kNumBands][2];
};
} // namespace saturmb
