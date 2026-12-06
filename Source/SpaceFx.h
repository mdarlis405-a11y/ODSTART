#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <vector>

// Espacio profundo: reverb FDN de 16 lineas (cola mas densa y suave) con pre-delay, entrada filtrada (sin barro), modulacion
// y shimmer (octava arriba) que tambien sale por su cuenta, sin depender del nivel de la reverb.
class SpaceFx
{
public:
    struct Params { float size = 0.7f, damp = 0.5f, shimmer = 0.0f; };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const double k = sr / 48000.0;
        for (int i = 0; i < N; ++i)
        {
            baseLen[i] = (float) (baseLens[i] * k);
            const int need = (int) (baseLen[i] * 3.1f) + 64;
            int cap = 1; while (cap < need) cap <<= 1;
            line[i].assign ((size_t) cap, 0.0f);
            mask[i] = cap - 1;
            lfoInc[i] = 6.2831853f * (0.09f + 0.037f * (float) i) / (float) sr;
        }
        const int apLen[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) { ap[i].buf.assign ((size_t) juce::jmax (8, (int) (apLen[i] * k)), 0.0f); ap[i].idx = 0; }
        int pd = 1; while (pd < (int) (0.08 * sr)) pd <<= 1;
        preL.assign ((size_t) pd, 0.0f); preR.assign ((size_t) pd, 0.0f); preMask = pd - 1;
        winLen = (int) (0.06 * sr);
        int cap = 1; while (cap < winLen * 2 + 8) cap <<= 1;
        shBuf.assign ((size_t) cap, 0.0f); shMask = cap - 1;
        int wd = 1; while (wd < (int) (0.03 * sr)) wd <<= 1;
        widL.assign ((size_t) wd, 0.0f); widMask = wd - 1;
        inHpA = 1.0f - std::exp (-6.2831853f * 220.0f / (float) sr);
        shHpA = 1.0f - std::exp (-6.2831853f * 450.0f / (float) sr);
        smK   = 1.0f - std::exp (-1.0f / (0.05f * (float) sr));
        reset();
        setParams ({});
        for (int i = 0; i < N; ++i) { lenS[i] = len[i]; }
        dampS = dampK; shimS = P.shimmer;
    }

    void reset()
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& a : ap) std::fill (a.buf.begin(), a.buf.end(), 0.0f);
        std::fill (preL.begin(), preL.end(), 0.0f); std::fill (preR.begin(), preR.end(), 0.0f);
        std::fill (shBuf.begin(), shBuf.end(), 0.0f); std::fill (widL.begin(), widL.end(), 0.0f);
        for (int i = 0; i < N; ++i) { wp[i] = 0; lp[i] = 0.0f; lfo[i] = 0.7f * (float) i; }
        pw = 0; shW = 0; shPh = 0.0f; shLp1 = shLp2 = shHp = 0.0f; shOut = 0.0f; hpL = hpR = 0.0f; ww = 0;
    }

    void setParams (const Params& p)
    {
        P = p;
        const float sz = 0.55f + P.size * 2.3f;
        const float rt = 0.7f + P.size * P.size * 8.0f;
        for (int i = 0; i < N; ++i)
        {
            len[i] = juce::jmin (baseLen[i] * sz, (float) line[i].size() - 40.0f);
            gain[i] = std::pow (10.0f, -3.0f * len[i] / (rt * (float) sr));
        }
        dampK = 0.05f + P.damp * 0.8f;
    }

    // outL/R = cola de reverb, shL/R = shimmer (octava arriba) en estereo
    void process (float inL, float inR, float& outL, float& outR, float& shL, float& shR)
    {
        // entrada sin graves + pre-delay (la reverb aparece despues del ataque, no encima)
        hpL += inHpA * (inL - hpL); hpR += inHpA * (inR - hpR);
        const float cl = inL - hpL, cr = inR - hpR;
        preL[(size_t) (pw & preMask)] = cl; preR[(size_t) (pw & preMask)] = cr;
        const int pdl = (int) (0.022 * sr);
        const float dl0 = preL[(size_t) ((pw - pdl) & preMask)], dr0 = preR[(size_t) ((pw - pdl) & preMask)];
        ++pw;
        const float dl = allpass (ap[0], allpass (ap[1], dl0));
        const float dr = allpass (ap[2], allpass (ap[3], dr0));

        for (int i = 0; i < N; ++i) lenS[i] += (len[i] - lenS[i]) * 0.0004f;
        dampS += (dampK - dampS) * smK;
        shimS += (P.shimmer - shimS) * smK;

        const float shIn = softClip (shOut * shimS * 0.5f);
        float v[N];
        const float depth = 4.0f * (float) (sr / 48000.0);
        for (int i = 0; i < N; ++i)
        {
            lfo[i] += lfoInc[i];
            if (lfo[i] > 6.2831853f) lfo[i] -= 6.2831853f;
            const float d = juce::jlimit (4.0f, (float) line[i].size() - 4.0f, lenS[i] + depth * std::sin (lfo[i]));
            const float rp = (float) wp[i] - d;
            const int i0 = (int) std::floor (rp);
            const float fr = rp - (float) i0;
            const float y0 = line[i][(size_t) ((i0 - 1) & mask[i])], y1 = line[i][(size_t) (i0 & mask[i])],
                        y2 = line[i][(size_t) ((i0 + 1) & mask[i])], y3 = line[i][(size_t) ((i0 + 2) & mask[i])];
            const float y = y1 + 0.5f * fr * (y2 - y0 + fr * (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3 + fr * (3.0f * (y1 - y2) + y3 - y0)));
            lp[i] = y + (lp[i] - y) * dampS;
            v[i] = lp[i] * gain[i];
        }

        float oL = 0.0f, oR = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            oL += v[i] * (((i >> 1) & 1) ? -1.0f : 1.0f) * 0.25f;
            oR += v[i] * (i < N / 2 ? 1.0f : -1.0f) * 0.25f;
        }
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j) { const float x = v[j], y = v[j + h]; v[j] = x + y; v[j + h] = x - y; }
        const float sc = 0.25f;
        for (int i = 0; i < N; ++i)
        {
            const float in = (i < N / 2 ? dl : dr) * 0.354f + shIn;
            line[i][(size_t) (wp[i] & mask[i])] = juce::jlimit (-6.0f, 6.0f, v[i] * sc + in);
            ++wp[i];
        }
        outL = oL; outR = oR;

        // shimmer: sale en estereo (un lado retrasado ~11 ms)
        shOut = shift (0.5f * (oL + oR) + 0.25f * (dl + dr));
        widL[(size_t) (ww & widMask)] = shOut;
        const float late = widL[(size_t) ((ww - (int) (0.011 * sr)) & widMask)];
        ++ww;
        shL = shOut; shR = late;
    }

private:
    static constexpr int N = 16;
    struct AP { std::vector<float> buf; int idx = 0; };

    static float softClip (float x) { return x / (1.0f + 0.3f * std::abs (x)); }

    float allpass (AP& a, float x)
    {
        const float d = a.buf[(size_t) a.idx];
        const float y = d - 0.6f * x;
        a.buf[(size_t) a.idx] = x + 0.6f * y;
        if (++a.idx >= (int) a.buf.size()) a.idx = 0;
        return y;
    }

    float shift (float x)
    {
        shBuf[(size_t) (shW & shMask)] = x;
        float out = 0.0f;
        for (int t = 0; t < 2; ++t)
        {
            float ph = shPh + 0.5f * (float) t;
            if (ph >= 1.0f) ph -= 1.0f;
            const float d = 2.0f + ph * (float) winLen;
            const float rp = (float) shW - d;
            const int i0 = (int) std::floor (rp);
            const float fr = rp - (float) i0;
            const float a = shBuf[(size_t) (i0 & shMask)], b = shBuf[(size_t) ((i0 + 1) & shMask)];
            const float s = std::sin (3.14159265f * ph);
            out += (a + (b - a) * fr) * s * s;
        }
        shPh -= 1.0f / (float) winLen;
        if (shPh < 0.0f) shPh += 1.0f;
        ++shW;
        shLp1 += 0.33f * (out - shLp1);
        shLp2 += 0.33f * (shLp1 - shLp2);
        shHp += shHpA * (shLp2 - shHp);
        return shLp2 - shHp;                    // sin graves ni chirridos
    }

    static constexpr int baseLens[16] = { 1051, 1129, 1217, 1301, 1409, 1493, 1597, 1693, 1789, 1889, 1993, 2087, 2179, 2273, 2371, 2467 };

    Params P;
    double sr = 44100.0;
    std::vector<float> line[N], preL, preR, shBuf, widL;
    int mask[N] {}, preMask = 0, shMask = 0, widMask = 0;
    int64_t wp[N] {}, pw = 0, shW = 0, ww = 0;
    float baseLen[N] {}, len[N] {}, lenS[N] {}, gain[N] {}, lp[N] {}, lfo[N] {}, lfoInc[N] {};
    float dampK = 0.5f, dampS = 0.5f, shimS = 0.0f, smK = 0.001f, inHpA = 0.03f, shHpA = 0.05f, hpL = 0.0f, hpR = 0.0f;
    AP ap[4];
    int winLen = 2048;
    float shPh = 0.0f, shLp1 = 0.0f, shLp2 = 0.0f, shHp = 0.0f, shOut = 0.0f;
};
