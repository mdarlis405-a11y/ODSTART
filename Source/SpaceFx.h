#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <vector>

// Espacio profundo: reverb FDN de 8 lineas con modulacion + shimmer (octava arriba realimentada).
class SpaceFx
{
public:
    struct Params { float size = 0.7f, damp = 0.5f, shimmer = 0.0f; };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const double k = sr / 48000.0;
        szMax = 3.0;
        for (int i = 0; i < N; ++i)
        {
            baseLen[i] = (float) (baseLens[i] * k);
            const int need = (int) (baseLen[i] * (float) szMax * 1.05f) + 64;
            int cap = 1; while (cap < need) cap <<= 1;
            line[i].assign ((size_t) cap, 0.0f);
            mask[i] = cap - 1;
            lfoInc[i] = 6.2831853f * (0.11f + 0.043f * (float) i) / (float) sr;
        }
        const int apLen[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i)
        {
            const int n = juce::jmax (8, (int) (apLen[i] * k));
            ap[i].buf.assign ((size_t) n, 0.0f);
            ap[i].idx = 0;
        }
        winLen = (int) (0.06 * sr);
        int cap = 1; while (cap < winLen * 2 + 8) cap <<= 1;
        for (auto& b : shBuf) b.assign ((size_t) cap, 0.0f);
        shMask = cap - 1;
        reset();
        setParams ({});
    }

    void reset()
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& a : ap) std::fill (a.buf.begin(), a.buf.end(), 0.0f);
        for (auto& b : shBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (int i = 0; i < N; ++i) { wp[i] = 0; lp[i] = 0.0f; lfo[i] = 0.7f * (float) i; }
        shW = 0; shPh = 0.0f; shLp1 = shLp2 = 0.0f; shOut = 0.0f;
    }

    void setParams (const Params& p)
    {
        P = p;
        const float sz = 0.6f + P.size * 2.4f;
        const float rt = 0.8f + P.size * P.size * 9.0f;
        for (int i = 0; i < N; ++i)
        {
            len[i] = juce::jmin (baseLen[i] * sz, (float) line[i].size() - 40.0f);
            gain[i] = std::pow (10.0f, -3.0f * len[i] / (rt * (float) sr));
        }
        dampK = 0.05f + P.damp * 0.8f;
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
        // difusion de entrada
        float dl = allpass (ap[0], allpass (ap[1], inL));
        float dr = allpass (ap[2], allpass (ap[3], inR));

        // shimmer: octava arriba de la propia cola, realimentada
        const float shIn = std::tanh (shOut * P.shimmer * 0.55f);

        float v[N];
        const float depth = 5.0f * (float) (sr / 48000.0);
        for (int i = 0; i < N; ++i)
        {
            lfo[i] += lfoInc[i];
            if (lfo[i] > 6.2831853f) lfo[i] -= 6.2831853f;
            const float d = juce::jlimit (4.0f, (float) line[i].size() - 4.0f, len[i] + depth * std::sin (lfo[i]));
            const float rp = (float) wp[i] - d;
            const int i0 = (int) std::floor (rp);
            const float fr = rp - (float) i0;
            const float a = line[i][(size_t) (i0 & mask[i])];
            const float b = line[i][(size_t) ((i0 + 1) & mask[i])];
            float y = a + (b - a) * fr;
            lp[i] = y + (lp[i] - y) * dampK;      // amortiguacion de agudos
            v[i] = lp[i] * gain[i];
        }

        float oL = 0.0f, oR = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            oL += v[i] * (((i >> 1) & 1) ? -1.0f : 1.0f) * 0.35f;
            oR += v[i] * (i < 4 ? 1.0f : -1.0f) * 0.35f;
        }

        // Hadamard 8x8
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float x = v[j], y = v[j + h];
                    v[j] = x + y; v[j + h] = x - y;
                }
        const float sc = 0.35355339f;
        for (int i = 0; i < N; ++i)
        {
            const float in = (i < 4 ? dl : dr) * 0.5f + shIn;
            const float w = juce::jlimit (-8.0f, 8.0f, v[i] * sc + in);
            line[i][(size_t) (wp[i] & mask[i])] = w;
            ++wp[i];
        }

        outL = oL; outR = oR;
        shOut = shift (0.5f * (oL + oR));
    }

private:
    static constexpr int N = 8;
    struct AP { std::vector<float> buf; int idx = 0; };

    float allpass (AP& a, float x)
    {
        const float d = a.buf[(size_t) a.idx];
        const float y = d - 0.6f * x;
        a.buf[(size_t) a.idx] = x + 0.6f * y;
        if (++a.idx >= (int) a.buf.size()) a.idx = 0;
        return y;
    }

    // pitch shifter de dos taps (+12 semitonos) con ventana Hann
    float shift (float x)
    {
        shBuf[0][(size_t) (shW & shMask)] = x;
        float out = 0.0f;
        for (int t = 0; t < 2; ++t)
        {
            float ph = shPh + 0.5f * (float) t;
            if (ph >= 1.0f) ph -= 1.0f;
            const float d = 2.0f + ph * (float) winLen;
            const float rp = (float) shW - d;
            const int i0 = (int) std::floor (rp);
            const float fr = rp - (float) i0;
            const float a = shBuf[0][(size_t) (i0 & shMask)], b = shBuf[0][(size_t) ((i0 + 1) & shMask)];
            const float s = std::sin (3.14159265f * ph);
            out += (a + (b - a) * fr) * s * s;
        }
        shPh -= 1.0f / (float) winLen;      // relacion 2:1 -> octava arriba
        if (shPh < 0.0f) shPh += 1.0f;
        ++shW;
        // suaviza los agudos del shimmer
        shLp1 += 0.35f * (out - shLp1);
        shLp2 += 0.35f * (shLp1 - shLp2);
        return shLp2;
    }

    static constexpr int baseLens[8] = { 1051, 1217, 1409, 1597, 1789, 1993, 2179, 2371 };

    Params P;
    double sr = 44100.0, szMax = 3.0;
    std::vector<float> line[N];
    int mask[N] {};
    int64_t wp[N] {};
    float baseLen[N] {}, len[N] {}, gain[N] {}, lp[N] {}, lfo[N] {}, lfoInc[N] {};
    float dampK = 0.5f;
    AP ap[4];
    std::vector<float> shBuf[1];
    int shMask = 0, winLen = 2048;
    int64_t shW = 0;
    float shPh = 0.0f, shLp1 = 0.0f, shLp2 = 0.0f, shOut = 0.0f;
};
