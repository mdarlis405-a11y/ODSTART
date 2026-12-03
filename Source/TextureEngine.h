#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Motor de texturas (FRISAO TEXTURE):
//   granular (captura/liberacion) -> glitch/stutter -> saturacion -> crush -> filtro -> delay
// La reverb se aplica aparte, por bloque, en el procesador.
class TextureEngine
{
public:
    struct Params
    {
        // granular
        bool gran = true, freeze = false;
        float density = 10.0f, sizeSec = 0.1f, pitchSt = 0.0f, offsetSec = 0.2f, spread = 0.3f, width = 0.7f;
        int dir = 0, shape = 0, quant = 0;
        float granLevel = 1.0f;   // nivel de la capa granular (macro GRANULATION)
        float grFb = 0.0f;        // realimentacion de los granos (0..0.7)
        int tuning = 1;           // 0 octavas, 1 quintas, 2 mayor, 3 menor
        double gridSamples = 11025.0;
        // saturacion
        bool sat = true;
        int satType = 0;
        float drive = 3.0f, tone = 1.0f;
        // crush
        bool crush = false;
        float crushLevels = 64.0f;
        int crushHold = 1;
        // filtro
        bool flt = false;
        int fltType = 0;
        float fltCut = 1000.0f, fltRes = 0.3f;
        // delay
        bool dly = false;
        float dlySamples = 10000.0f, dlyFb = 0.4f, dlyMix = 0.4f;
        // glitch
        bool glitch = false;
        double sliceSamples = 22050.0;
        float glProb = 0.5f, glRev = 0.3f;
        int glReps = 2;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& r : ring) r.assign ((size_t) ringSize, 0.0f);
        for (auto& d : dline) d.assign ((size_t) dlySize, 0.0f);
        fastRel  = std::exp (-1.0f / (0.003f * (float) sr));
        slowCoef = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
        toneA    = 1.0f - std::exp (-2.0f * 3.14159265f * 2500.0f / (float) sr);
        reset();
    }

    void reset()
    {
        for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f);
        for (auto& d : dline) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& g : grains) g.on = false;
        absWp = 0;
        grainCountdown = 0.0;
        gridCount = 0.0;
        envFast = envSlow = 0.0f;
        onsetCool = 0;
        lastGL = lastGR = 0.0f;
        granLevS = P.granLevel;
        glPhase = 0.0;
        glActive = false;
        glIdx = 0;
        for (int c = 0; c < 2; ++c)
        {
            toneLp[c] = 0.0f; crushHold[c] = 0.0f; crushCount[c] = 0;
            s1[c] = s2[c] = 0.0f; fbLp[c] = 0.0f;
        }
        dwp = 0;
        dlyCur = (double) P.dlySamples;
        dlyWasOn = false;
    }

    void setParams (const Params& p)
    {
        P = p;
        norm = (P.quant == 0) ? 0.9f / std::sqrt (std::max (1.0f, P.density * P.sizeSec)) : 0.8f;
        if (P.dly && ! dlyWasOn)
        {
            for (auto& d : dline) std::fill (d.begin(), d.end(), 0.0f);
            dlyCur = (double) P.dlySamples;
            fbLp[0] = fbLp[1] = 0.0f;
        }
        dlyWasOn = P.dly;
    }

    void syncGlitchPhase (double phase) { glPhase = phase; }

    // pitchMod en semitonos, fltOct en octavas (modulaciones de las curvas)
    void process (float inL, float inR, float wgt, float pitchMod, float fltOct, float& outL, float& outR)
    {
        // ---- grabar en el buffer circular
        if (! P.freeze)
        {
            const size_t w = (size_t) (absWp & ringMask);
            // la salida granular vuelve a la entrada: cascada de octavas/quintas (shimmer)
            const float fb = P.grFb;
            ring[0][w] = fb > 0.0f ? std::tanh (inL + fb * lastGL) : inL;
            ring[1][w] = fb > 0.0f ? std::tanh (inR + fb * lastGR) : inR;
            ++absWp;
        }

        // ---- detector de transitorios (para QUANTIZE = TRANS)
        const float lvl = std::max (std::abs (inL), std::abs (inR));
        envFast = lvl > envFast ? lvl : envFast * fastRel;
        envSlow += (lvl - envSlow) * slowCoef;
        if (onsetCool > 0) --onsetCool;
        bool onset = false;
        if (envFast > 0.02f && envFast > envSlow * 2.0f && onsetCool <= 0)
        {
            onset = true;
            onsetCool = (int) (0.08 * sr);
        }

        float xl = inL, xr = inR;

        // ---- granular
        if (P.gran)
        {
            int toSpawn = 0;
            if (P.quant == 1)
            {
                if (onset) toSpawn = 3;
            }
            else if (P.quant == 2)
            {
                gridCount -= 1.0;
                if (gridCount <= 0.0) { gridCount += juce::jmax (64.0, P.gridSamples); toSpawn = 1; }
            }
            else
            {
                grainCountdown -= 1.0;
                if (grainCountdown <= 0.0)
                {
                    toSpawn = 1;
                    const double iv = sr / (double) juce::jmax (1.0f, P.density);
                    grainCountdown += iv * (1.0 + (double) P.spread * 0.5 * (2.0 * rng.nextDouble() - 1.0));
                }
            }
            for (int k = 0; k < toSpawn; ++k) spawnGrain (pitchMod);

            float gl = 0.0f, gr = 0.0f;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const float t = (float) g.age / (float) g.len;
                float w;
                switch (P.shape)
                {
                    case 1:  w = 1.0f - std::abs (2.0f * t - 1.0f); break;
                    case 2:  w = (t < 0.03f) ? t / 0.03f : std::pow (1.0f - t, 2.5f); break;
                    default: w = 0.5f - 0.5f * std::cos (6.2831853f * t); break;
                }
                const int64_t i0 = (int64_t) std::floor (g.pos);
                const float fr = (float) (g.pos - (double) i0);
                const size_t im = (size_t) ((i0 - 1) & ringMask), a = (size_t) (i0 & ringMask),
                             b = (size_t) ((i0 + 1) & ringMask), c2 = (size_t) ((i0 + 2) & ringMask);
                const float sl = cubic (ring[0][im], ring[0][a], ring[0][b], ring[0][c2], fr);
                const float sr_ = cubic (ring[1][im], ring[1][a], ring[1][b], ring[1][c2], fr);
                gl += sl * w * g.gl;
                gr += sr_ * w * g.gr;
                g.pos += g.inc;
                if (++g.age >= g.len) g.on = false;
            }
            lastGL = gl * norm;
            lastGR = gr * norm;
            granLevS += (P.granLevel - granLevS) * 0.002f;
            xl = lastGL * granLevS;
            xr = lastGR * granLevS;
        }

        // ---- glitch / stutter
        if (P.glitch)
        {
            const double slice = juce::jmax (256.0, P.sliceSamples);
            glPhase += 1.0 / slice;
            if (glPhase >= 1.0) { glPhase -= 1.0; newSlice(); }
            if (glActive)
            {
                const int64_t pos = glRev ? glStart + (glSub - 1 - glIdx) : glStart + glIdx;
                const size_t a = (size_t) (pos & ringMask);
                const float fade = juce::jmin (1.0f, (float) glIdx / 48.0f, (float) (glSub - glIdx) / 48.0f);
                const float edge = (float) juce::jmin (1.0, juce::jmin (glPhase * slice / 64.0, (1.0 - glPhase) * slice / 64.0));
                const float gain = fade * edge;
                xl = ring[0][a] * gain;
                xr = ring[1][a] * gain;
                if (++glIdx >= glSub) glIdx = 0;
            }
        }

        // ---- la textura aparece segun la curva
        xl *= wgt;
        xr *= wgt;

        // ---- saturacion
        if (P.sat)
        {
            xl = satCh (0, xl);
            xr = satCh (1, xr);
        }

        // ---- crush
        if (P.crush)
        {
            xl = crushCh (0, xl);
            xr = crushCh (1, xr);
        }

        // ---- filtro (SVF)
        if (P.flt)
        {
            const float f = juce::jlimit (20.0f, 0.45f * (float) sr, P.fltCut * std::exp2 (fltOct));
            const float g = std::tan (3.14159265f * f / (float) sr);
            const float k = 2.0f * (1.0f - 0.95f * P.fltRes);
            const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            xl = svf (0, xl, k, a1, a2, a3);
            xr = svf (1, xr, k, a1, a2, a3);
        }

        // ---- delay ping-pong
        if (P.dly)
        {
            dlyCur += ((double) P.dlySamples - dlyCur) * 0.0004;
            const double cur = juce::jlimit (16.0, (double) (dlySize - 8), dlyCur);
            const double rp = (double) dwp - cur;
            const int64_t i0 = (int64_t) std::floor (rp);
            const float fr = (float) (rp - (double) i0);
            const size_t a = (size_t) (i0 & dMask), b = (size_t) ((i0 + 1) & dMask);
            const float rdL = dline[0][a] + (dline[0][b] - dline[0][a]) * fr;
            const float rdR = dline[1][a] + (dline[1][b] - dline[1][a]) * fr;
            fbLp[0] += 0.45f * (rdL - fbLp[0]);
            fbLp[1] += 0.45f * (rdR - fbLp[1]);
            dline[0][(size_t) (dwp & dMask)] = std::tanh (xl + P.dlyFb * fbLp[1]);
            dline[1][(size_t) (dwp & dMask)] = std::tanh (xr + P.dlyFb * fbLp[0]);
            ++dwp;
            xl += P.dlyMix * rdL;
            xr += P.dlyMix * rdR;
        }

        outL = softLimit (xl);
        outR = softLimit (xr);
    }

    Params P;

private:
    struct Grain
    {
        bool on = false;
        double pos = 0.0, inc = 1.0;
        int age = 0, len = 1;
        float gl = 1.0f, gr = 1.0f;
    };

    static float cubic (float y0, float y1, float y2, float y3, float t)
    {
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    static float softLimit (float x)
    {
        if (! (std::abs (x) < 16.0f)) return 0.0f;
        const float a = std::abs (x);
        if (a < 0.9f) return x;
        const float y = 0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f);
        return x < 0.0f ? -y : y;
    }

    void spawnGrain (float pitchMod)
    {
        Grain* g = nullptr;
        for (auto& x : grains)
            if (! x.on) { g = &x; break; }
        if (g == nullptr) return;

        auto rnd = [this] { return (float) (2.0 * rng.nextDouble() - 1.0); };

        double len = juce::jmax (32.0, (double) P.sizeSec * sr * (1.0 + (double) P.spread * 0.5 * (double) rnd()));
        // el tono NUNCA es aleatorio libre: solo intervalos consonantes (octavas, quintas, terceras)
        static const int pal[4][6] = { { 12, -12, 12, 24, -12, 12 },
                                       { 7, 12, -12, 19, 7, -5 },
                                       { 4, 7, 12, -12, 16, 19 },
                                       { 3, 7, 12, -12, 15, 19 } };
        float interval = 0.0f;
        if (rng.nextFloat() < 0.12f + 0.7f * P.spread)
            interval = (float) pal[juce::jlimit (0, 3, P.tuning)][rng.nextInt (6)];
        const double semis = (double) (P.pitchSt + pitchMod + interval + 0.07f * rnd());   // +-7 cents: brillo, no desafine
        const double inc = juce::jlimit (0.25, 4.0, std::exp2 (semis / 12.0));
        const bool rev = (P.dir == 1) || (P.dir == 2 && rng.nextBool());

        const double maxBack = (double) (ringSize - 16);
        if (len * inc > maxBack * 0.5) len = maxBack * 0.5 / inc;
        double off = (double) P.offsetSec * sr * (1.0 + (double) P.spread * 0.7 * (double) rnd());
        off = juce::jlimit (0.0, juce::jmax (0.0, maxBack - len * inc - 1.0), off);

        g->pos = rev ? (double) absWp - off : (double) absWp - off - len * inc;
        g->inc = rev ? -inc : inc;
        g->len = (int) len;
        g->age = 0;

        const float pan = juce::jlimit (-1.0f, 1.0f, P.width * rnd());
        const float ang = (pan + 1.0f) * 0.7853982f;
        g->gl = std::cos (ang) * 1.4142135f;
        g->gr = std::sin (ang) * 1.4142135f;
        g->on = true;
    }

    void newSlice()
    {
        glActive = rng.nextFloat() < P.glProb;
        if (! glActive) return;
        static const int reps[6] = { 1, 2, 3, 4, 6, 8 };
        const int r = reps[juce::jlimit (0, 5, P.glReps)];
        glSub = juce::jlimit (128, ringSize / 2, (int) (P.sliceSamples / (double) r));
        glStart = absWp - glSub;
        glIdx = 0;
        glRev = rng.nextFloat() < P.glRev;
    }

    float satCh (int c, float x)
    {
        const float v = x * P.drive;
        float y;
        switch (P.satType)
        {
            case 1:  y = juce::jlimit (-0.85f, 0.85f, v); break;
            case 2:  y = std::sin (v * 1.2f) * 0.9f; break;
            default: y = std::tanh (v) * 0.9f; break;
        }
        toneLp[c] += toneA * (y - toneLp[c]);
        return toneLp[c] + (y - toneLp[c]) * P.tone;
    }

    float crushCh (int c, float x)
    {
        if (crushCount[c]-- <= 0)
        {
            crushCount[c] = P.crushHold - 1;
            crushHold[c] = std::round (x * P.crushLevels) / P.crushLevels;
        }
        return crushHold[c];
    }

    float svf (int c, float x, float k, float a1, float a2, float a3)
    {
        const float v3 = x - s2[c];
        const float v1 = a1 * s1[c] + a2 * v3;
        const float v2 = s2[c] + a2 * s1[c] + a3 * v3;
        s1[c] = 2.0f * v1 - s1[c];
        s2[c] = 2.0f * v2 - s2[c];
        switch (P.fltType)
        {
            case 1:  return v1 * k;                 // paso banda
            case 2:  return x - k * v1 - v2;        // paso alto
            default: return v2;                     // paso bajo
        }
    }

    static constexpr int ringSize = 1 << 19;
    static constexpr int64_t ringMask = ringSize - 1;
    static constexpr int dlySize = 1 << 18;
    static constexpr int64_t dMask = dlySize - 1;

    double sr = 44100.0;
    std::array<std::vector<float>, 2> ring, dline;
    int64_t absWp = 0, dwp = 0;

    std::array<Grain, 64> grains;
    double grainCountdown = 0.0, gridCount = 0.0;
    float norm = 0.5f;

    float envFast = 0.0f, envSlow = 0.0f, fastRel = 0.99f, slowCoef = 0.001f;
    int onsetCool = 0;
    float lastGL = 0.0f, lastGR = 0.0f, granLevS = 1.0f;

    double glPhase = 0.0;
    bool glActive = false, glRev = false;
    int glSub = 1024, glIdx = 0;
    int64_t glStart = 0;

    float toneLp[2] = { 0, 0 }, toneA = 0.3f;
    float crushHold[2] = { 0, 0 };
    int crushCount[2] = { 0, 0 };
    float s1[2] = { 0, 0 }, s2[2] = { 0, 0 };
    float fbLp[2] = { 0, 0 };
    double dlyCur = 10000.0;
    bool dlyWasOn = false;

    juce::Random rng { 1234567 };
};
