#pragma once
// SaturMB - motor: EQ paralelo de 5 bandas -> diferencia -> (saturacion, mezcla, tono, dinamica, nivel) por banda
#include "Dsp.h"
#include "Saturators.h"

namespace saturmb
{
constexpr int kNumTone = 4; // graves, medios, agudos, presencia
constexpr float kMinLevelDb = -60.0f; // valor minimo = silencio

struct BandParams
{
    float freq = 1000.0f;
    float gainDb = 0.0f;
    float q = 0.71f;
    int algo = Tubo;
    int chan = 0;           // 0 = Estereo, 1 = Mid, 2 = Side
    float driveDb = 10.0f;  // 0..36 dB
    float levelDb = 0.0f;   // kMinLevelDb..+12 dB
    float mix = 1.0f;       // 0..1: diferencia limpia -> saturada
    float dyn = 0.0f;       // -1 (gate) .. +1 (compresion)
    float toneDb[kNumTone] = { 0, 0, 0, 0 };
    bool solo = false, mute = false, bypass = false;
};

// Gate/expansor (amount < 0) o compresor (amount > 0), con detector estereo enlazado
class BandDynamics
{
public:
    void prepare (double fs)
    {
        atk = (float) std::exp (-1.0 / (0.003 * fs));
        rel = (float) std::exp (-1.0 / (0.080 * fs));
        env = 0.0f;
    }
    void reset() { env = 0.0f; }

    inline float gain (float l, float r, float amount) noexcept
    {
        if (std::fabs (amount) < 0.002f)
            return 1.0f;

        const float lvl = std::max (std::fabs (l), std::fabs (r));
        const float c = lvl > env ? atk : rel;
        env = lvl + c * (env - lvl);
        const float envDb = 20.0f * std::log10 (env + 1.0e-9f);

        float gDb = 0.0f;
        if (amount > 0.0f)
        {
            const float ratio = 1.0f + 9.0f * amount, thr = -20.0f;
            if (envDb > thr)
                gDb = -(envDb - thr) * (1.0f - 1.0f / ratio);
            gDb += 6.0f * amount; // compensacion parcial
        }
        else
        {
            const float a = -amount, ratio = 1.0f + 9.0f * a, thr = -50.0f + 30.0f * a;
            if (envDb < thr)
                gDb = std::max (-80.0f, -(thr - envDb) * (ratio - 1.0f));
        }
        return std::pow (10.0f, gDb * 0.05f);
    }

private:
    float atk = 0.99f, rel = 0.999f, env = 0.0f;
};

class SaturEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        smoothAlpha32 = 1.0 - std::exp (-32.0 / (fs * 0.010));
        for (int b = 0; b < kNumBands; ++b)
        {
            dynamics[b].prepare (fs);
            for (auto& s : sat[b]) s.prepare (fs);
        }
        reset();
    }

    void reset()
    {
        for (auto& b : filt) for (auto& f : b) f.reset();
        for (auto& b : tone) for (auto& c : b) for (auto& f : c) f.reset();
        for (auto& b : sat) for (auto& s : b) s.reset();
        for (auto& d : dynamics) d.reset();
    }

    void setTarget (int band, const BandParams& p) { target[band] = p; }

    void snapToTargets()
    {
        for (int b = 0; b < kNumBands; ++b)
        {
            cur[b] = target[b];
            updateCoeffs (b);
        }
        refreshFlags();
    }

    // Llamar cada <= 32 muestras para suavizar parametros
    void advance (int numSamples)
    {
        const float a = (float) (1.0 - std::pow (1.0 - smoothAlpha32, numSamples / 32.0));
        for (int b = 0; b < kNumBands; ++b)
        {
            auto& c = cur[b];
            const auto& t = target[b];
            bool changed = false;

            float lf = std::log (c.freq);
            const float lt = std::log (t.freq);
            if (smooth (lf, lt, a, 1.0e-5f)) { changed = true; c.freq = std::exp (lf); }
            else c.freq = t.freq; // (si ya convergio, copia exacta)
            changed |= smooth (c.gainDb, t.gainDb, a, 1.0e-4f);
            changed |= smooth (c.q, t.q, a, 1.0e-4f);
            for (int k = 0; k < kNumTone; ++k)
                changed |= smooth (c.toneDb[k], t.toneDb[k], a, 1.0e-3f);
            smooth (c.driveDb, t.driveDb, a, 1.0e-3f);
            smooth (c.levelDb, t.levelDb, a, 1.0e-3f);
            smooth (c.mix, t.mix, a, 1.0e-4f);
            smooth (c.dyn, t.dyn, a, 1.0e-4f);

            c.algo = t.algo;
            c.chan = t.chan;
            c.solo = t.solo;
            c.mute = t.mute;
            c.bypass = t.bypass;

            if (changed)
                updateCoeffs (b);
            drvLin[b] = std::pow (10.0f, c.driveDb * 0.05f);
            lvlLin[b] = c.levelDb <= kMinLevelDb + 0.05f ? 0.0f : std::pow (10.0f, c.levelDb * 0.05f);
        }
        refreshFlags();
    }

    inline void process (float& l, float& r, float mix) noexcept
    {
        const double xl = l, xr = r;
        float addL = 0.0f, addR = 0.0f;

        for (int b = 0; b < kNumBands; ++b)
        {
            // los filtros siempre corren para mantener su estado
            const float dl = (float) (filt[b][0].process (xl) - xl);
            const float dr = (float) (filt[b][1].process (xr) - xr);

            if (! active[b])
                continue;

            const auto& P = cur[b];
            if (P.bypass)
            {
                addL += dl;
                addR += dr;
                continue;
            }

            const float drv = drvLin[b];
            float cl, cr, sl, sr;

            if (P.chan == 0)
            {
                cl = dl; cr = dr;
                sl = sat[b][0].process (P.algo, dl, drv);
                sr = sat[b][1].process (P.algo, dr, drv);
            }
            else if (P.chan == 1)
            {
                const float m = 0.5f * (dl + dr);
                cl = cr = m;
                sl = sr = sat[b][0].process (P.algo, m, drv);
            }
            else
            {
                const float s = 0.5f * (dl - dr);
                cl = s; cr = -s;
                const float y = sat[b][1].process (P.algo, s, drv);
                sl = y; sr = -y;
            }

            float wl = cl + P.mix * (sl - cl);
            float wr = cr + P.mix * (sr - cr);

            for (int k = 0; k < kNumTone; ++k)
            {
                wl = (float) tone[b][0][k].process ((double) wl);
                wr = (float) tone[b][1][k].process ((double) wr);
            }

            const float g = dynamics[b].gain (wl, wr, P.dyn) * lvlLin[b];
            addL += wl * g;
            addR += wr * g;
        }

        l = (float) (xl + (double) mix * addL);
        r = (float) (xr + (double) mix * addR);
    }

private:
    static inline bool smooth (float& cur, float tgt, float a, float eps) noexcept
    {
        const float d = tgt - cur;
        if (std::fabs (d) < eps)
        {
            const bool moved = cur != tgt;
            cur = tgt;
            return moved;
        }
        cur += a * d;
        return true;
    }

    void updateCoeffs (int b)
    {
        const auto c = makeBand (shapeForBand (b), fs, cur[b].freq, cur[b].q, cur[b].gainDb);
        filt[b][0].c = c;
        filt[b][1].c = c;

        static const BandShape shapes[kNumTone] = { BandShape::LowShelf, BandShape::Bell, BandShape::HighShelf, BandShape::HighShelf };
        static const double freqs[kNumTone] = { 120.0, 900.0, 4000.0, 10000.0 };
        for (int k = 0; k < kNumTone; ++k)
        {
            const auto tc = makeBand (shapes[k], fs, freqs[k], 0.71, cur[b].toneDb[k]);
            tone[b][0][k].c = tc;
            tone[b][1][k].c = tc;
        }
    }

    void refreshFlags()
    {
        bool anySolo = false;
        for (auto& p : cur) anySolo |= (p.solo && ! p.mute);
        for (int b = 0; b < kNumBands; ++b)
            active[b] = ! cur[b].mute && (! anySolo || cur[b].solo);
    }

    double fs = 88200.0, smoothAlpha32 = 0.1;
    BandParams target[kNumBands], cur[kNumBands];
    Biquad filt[kNumBands][2];
    Biquad tone[kNumBands][2][kNumTone];
    Saturator sat[kNumBands][2];
    BandDynamics dynamics[kNumBands];
    float drvLin[kNumBands] = { 3.0f, 3.0f, 3.0f, 3.0f, 3.0f };
    float lvlLin[kNumBands] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    bool active[kNumBands] = { true, true, true, true, true };
};
} // namespace saturmb
