#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Motor de texturas v2 (FRISAO TEXTURE).
//   entrada -> [granos afinados] + [generador que sigue la melodia] -> gate de tempo -> limpieza de graves
//   -> chorus -> saturacion ADAA -> filtro LP/HP -> eco limpio (ping-pong, con ducking)
// La reverb/shimmer se aplica aparte (SpaceFx) en el procesador.
class TextureEngine
{
public:
    struct Params
    {
        // granos
        bool freeze = false;
        float granLevel = 0.0f, density = 10.0f, sizeSec = 0.1f, pitchSt = 0.0f, offsetSec = 0.2f, spread = 0.3f,
              width = 0.8f, grFb = 0.0f;
        int dir = 0, shape = 0, quant = 0, tuning = 1;
        double gridSamples = 11025.0;
        // generador (textura nueva que sigue el ritmo / dinamica / tono de la melodia)
        int genMode = 0;          // 0 off, 1 pad, 2 aire, 3 campanas
        float genLevel = 0.0f;
        // gate de tempo
        float gateDepth = 0.0f;
        double gateSamples = 12000.0;
        // glitch
        bool glitch = false;
        double sliceSamples = 22050.0;
        float glProb = 0.5f, glRev = 0.3f;
        int glReps = 2;
        // grit
        int satType = 0;
        float drive = 0.0f, lpHz = 20000.0f, hpHz = 20.0f, chorus = 0.0f;
        // tono (sin cambiar la nota): -1 oscuro .. +1 brillante, aire (brillo extra), corte de graves
        float tone = 0.0f, air = 0.0f, lowCutHz = 170.0f;
        // la melodia pasa por la cadena de efectos (insert) / fragmentos / ruido
        float srcIn = 0.0f, fragLevel = 0.0f, fragSizeSec = 0.06f, crush = 0.0f;
        double fragGrid = 5512.0;
        bool fxOnly = false;
        float sweep = 0.0f, pan = 0.0f, widen = 0.0f;
        // eco
        float dlyMix = 0.0f, dlySamples = 10000.0f, dlyFb = 0.4f;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& r : ring) r.assign ((size_t) ringSize, 0.0f);
        for (auto& d : dline) d.assign ((size_t) dlySize, 0.0f);
        for (auto& c : chBuf) c.assign (4096, 0.0f);
        sinTab.resize (4097);
        for (int i = 0; i <= 4096; ++i) sinTab[(size_t) i] = std::sin (6.2831853f * (float) i / 4096.0f);
        fastRel  = std::exp (-1.0f / (0.003f * (float) sr));
        slowCoef = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
        smK      = 1.0f - std::exp (-1.0f / (0.006f * (float) sr));
        genAtk   = 1.0f - std::exp (-1.0f / (0.012f * (float) sr));
        genRel   = 1.0f - std::exp (-1.0f / (0.30f * (float) sr));
        hpA      = 1.0f - std::exp (-6.2831853f * 170.0f / (float) sr);
        haasA = juce::jlimit (16, 4000, (int) std::round (0.011 * sr)); haasB = juce::jlimit (16, 4000, (int) std::round (0.017 * sr));
        toneA    = 1.0f - std::exp (-6.2831853f * 900.0f / (float) sr);
        airA     = 1.0f - std::exp (-6.2831853f * 5500.0f / (float) sr);
        fbLpA    = 1.0f - std::exp (-6.2831853f * 4800.0f / (float) sr);
        fbHpA    = 1.0f - std::exp (-6.2831853f * 220.0f / (float) sr);
        dcA      = 1.0f - std::exp (-6.2831853f * 12.0f / (float) sr);
        pitch.prepare (sr);
        reset();
    }

    void reset()
    {
        for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f);
        for (auto& d : dline) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& c : chBuf) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& g : grains) g.on = false;
        for (auto& g : frag) g.on = false;
        fragCount = 0.0; sSweep = sPan = sWiden = 0.0f; sweepPh = panPh = 0.0; haasL.fill (0.0f); haasR.fill (0.0f); hw = 0; crushCnt = 0; crL = crR = 0.0f; nLp[0] = nLp[1] = 0.0f; sSrc = sFrag = sCrush = 0.0f;
        absWp = 0; grainCountdown = 0.0; gridCount = 0.0;
        envFast = envSlow = 0.0f; onsetCool = 0; lastGL = lastGR = 0.0f;
        glPhase = 0.0; glActive = false; glIdx = 0; gatePhase = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            hpLp[c] = 0.0f; s1[c] = s2[c] = h1[c] = h2[c] = 0.0f; fbLp[c] = fbHpS[c] = 0.0f;
            adaaX[c] = 0.0f; dcS[c] = 0.0f;
        }
        dwp = 0; chW = 0; dlyCur = (double) P.dlySamples;
        sGran = sGen = sDrive = sChorus = sDlyMix = sGate = 0.0f; sAir = sTone = 0.0f; toneLp[0] = toneLp[1] = airLp[0] = airLp[1] = 0.0f;
        sLp = 20000.0f; sHp = 20.0f; coefCount = 0;
        for (auto& v : padF) v = 220.0f;
        for (auto& p : padPh) p = 0.0f;
        for (auto& b : bells) b.on = false;
        for (auto& f : airL) f = {};
        for (auto& f : airR) f = {};
        genEnv = 0.0f; duckEnv = 0.0f;
        pitch.reset();
    }

    void setParams (const Params& p)
    {
        if (p.density > P.density * 1.5f) grainCountdown = std::min (grainCountdown, 1.0);
        P = p;
        hpA = P.lowCutHz < 20.0f ? 0.0f : 1.0f - std::exp (-6.2831853f * P.lowCutHz / (float) sr);
        norm = 0.9f / std::sqrt (std::max (1.0f, P.density * P.sizeSec));
    }
    void syncGlitchPhase (double phase) { glPhase = phase; }
    void syncGatePhase (double phase) { gatePhase = phase; }
    float duckGain() const { return 1.0f - 0.55f * juce::jmin (1.0f, duckEnv * 4.0f); }

    void process (float inL, float inR, float wgt, float pitchMod, float fltOct, float& outL, float& outR, float shL, float shR)
    {
        // ---- grabar (con realimentacion de los granos)
        if (! P.freeze)
        {
            const size_t w = (size_t) (absWp & ringMask);
            const float fb = P.grFb;
            ring[0][w] = fb > 0.0f ? softClip (inL + fb * lastGL) : inL;
            ring[1][w] = fb > 0.0f ? softClip (inR + fb * lastGR) : inR;
            ++absWp;
        }

        // ---- envolventes y transitorios
        const float lvl = std::max (std::abs (inL), std::abs (inR));
        envFast = lvl > envFast ? lvl : envFast * fastRel;
        envSlow += (lvl - envSlow) * slowCoef;
        duckEnv += (lvl - duckEnv) * (lvl > duckEnv ? 0.02f : 0.0006f);
        genEnv  += (lvl - genEnv) * (lvl > genEnv ? genAtk : genRel);
        if (onsetCool > 0) --onsetCool;
        bool onset = false;
        if (envFast > 0.02f && envFast > envSlow * 2.0f && onsetCool <= 0)
        {
            onset = true;
            onsetCool = (int) (0.08 * sr);
        }

        // ---- suavizado de parametros
        sGran   += (P.granLevel - sGran) * smK;
        sGen    += (P.genLevel - sGen) * smK;
        sDrive  += (P.drive - sDrive) * smK;
        sChorus += (P.chorus - sChorus) * smK;
        sDlyMix += (P.dlyMix - sDlyMix) * smK;
        sGate   += (P.gateDepth - sGate) * smK;
        sAir    += (P.air - sAir) * smK;
        sSrc    += (P.srcIn - sSrc) * smK;
        sFrag   += (P.fragLevel - sFrag) * smK;
        sCrush  += (P.crush - sCrush) * smK;
        sSweep  += (P.sweep - sSweep) * smK;
        sPan    += (P.pan - sPan) * smK;
        sWiden  += (P.widen - sWiden) * smK;
        sTone   += (juce::jlimit (-1.0f, 1.0f, P.tone + pitchMod * 0.8f) - sTone) * smK;
        const float lpT = juce::jlimit (60.0f, 0.45f * (float) sr, P.lpHz * std::exp2 (fltOct));
        const float hpT = juce::jlimit (20.0f, 0.45f * (float) sr, P.hpHz * std::exp2 (fltOct));
        sLp += (lpT - sLp) * smK;
        sHp += (hpT - sHp) * smK;

        float xl = 0.0f, xr = 0.0f;

        // ---- granos
        if (sGran > 0.0005f || P.granLevel > 0.0005f)
        {
            int toSpawn = 0;
            if (P.quant == 1) { if (onset) toSpawn = 3; }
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
                    grainCountdown += (sr / (double) juce::jmax (1.0f, P.density)) * (1.0 + (double) P.spread * 0.4 * (2.0 * rng.nextDouble() - 1.0));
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
                gl += cubic (ring[0][im], ring[0][a], ring[0][b], ring[0][c2], fr) * w * g.gl;
                gr += cubic (ring[1][im], ring[1][a], ring[1][b], ring[1][c2], fr) * w * g.gr;
                g.pos += g.inc;
                if (++g.age >= g.len) g.on = false;
            }
            lastGL = gl * norm;
            lastGR = gr * norm;
            xl += lastGL * sGran;
            xr += lastGR * sGran;
        }
        else { lastGL = lastGR = 0.0f; }

        // ---- glitch / stutter (capa aparte)
        if (P.glitch)
        {
            const double slice = juce::jmax (256.0, P.sliceSamples);
            glPhase += 1.0 / slice;
            if (glPhase >= 1.0) { glPhase -= 1.0; newSlice(); }
            if (glActive)
            {
                const int64_t pos = glRev ? glStart + (glSub - 1 - glIdx) : glStart + glIdx;
                const size_t a = (size_t) (pos & ringMask);
                const float fade = juce::jmin (1.0f, (float) glIdx / 64.0f, (float) (glSub - glIdx) / 64.0f);
                const float edge = (float) juce::jmin (1.0, juce::jmin (glPhase * slice / 96.0, (1.0 - glPhase) * slice / 96.0));
                xl += ring[0][a] * fade * edge * 0.6f;
                xr += ring[1][a] * fade * edge * 0.6f;
                if (++glIdx >= glSub) glIdx = 0;
            }
        }

        // ---- la textura aparece segun la curva + gate de tempo
        float gate = 1.0f;
        if (sGate > 0.001f)
        {
            gatePhase += 1.0 / juce::jmax (256.0, P.gateSamples);
            if (gatePhase >= 1.0) gatePhase -= 1.0;
            const float s = 0.5f + 0.5f * std::cos (6.2831853f * (float) gatePhase);
            gate = 1.0f - sGate * (1.0f - s * s);
        }
        xl *= wgt * gate;
        xr *= wgt * gate;

        // ---- fragmentos: micro-trozos de la melodia repetidos en la rejilla del tempo (misma nota)
        if (sFrag > 0.003f || P.fragLevel > 0.003f)
        {
            fragCount -= 1.0;
            if (fragCount <= 0.0) { fragCount += juce::jmax (256.0, P.fragGrid); spawnFrag(); }
            float fl = 0.0f, fr2 = 0.0f;
            for (auto& g : frag)
            {
                if (! g.on) continue;
                const float t = (float) g.age / (float) g.len;
                const float w = 0.5f - 0.5f * std::cos (6.2831853f * t);
                const int64_t i0 = (int64_t) std::floor (g.pos);
                const float fr = (float) (g.pos - (double) i0);
                const size_t im = (size_t) ((i0 - 1) & ringMask), a = (size_t) (i0 & ringMask),
                             b = (size_t) ((i0 + 1) & ringMask), c2 = (size_t) ((i0 + 2) & ringMask);
                fl  += cubic (ring[0][im], ring[0][a], ring[0][b], ring[0][c2], fr) * w * g.gl;
                fr2 += cubic (ring[1][im], ring[1][a], ring[1][b], ring[1][c2], fr) * w * g.gr;
                g.pos += g.inc;
                if (++g.age >= g.len) g.on = false;
            }
            xl += fl * sFrag * 0.9f * wgt;
            xr += fr2 * sFrag * 0.9f * wgt;
        }

        // ---- limpieza de graves (solo en los efectos: la melodia directa conserva sus graves)
        hpLp[0] += hpA * (xl - hpLp[0]); xl -= hpLp[0];
        hpLp[1] += hpA * (xr - hpLp[1]); xr -= hpLp[1];

        // ---- la melodia entra en la cadena (insert): GRIT y SHINE actuan sobre ella desde el primer movimiento
        if (! P.fxOnly && sSrc > 0.001f)     // la melodia (ya con tu curva de sidechain) pasa por los efectos
        {
            xl += shL * sSrc * 0.6f;
            xr += shR * sSrc * 0.6f;
        }

        // ---- crush + ruido que sigue a la melodia (sucio pero limpio de nivel)
        if (sCrush > 0.003f)
        {
            const int hold = 1 + (int) (sCrush * 2.0f);
            const float levels = std::exp2 (14.0f - 6.0f * sCrush);
            if ((crushCnt++ % hold) == 0) { crL = xl; crR = xr; }
            const float blend = juce::jmin (1.0f, sCrush * 5.0f);
            xl += (std::round (crL * levels) / levels - xl) * blend;
            xr += (std::round (crR * levels) / levels - xr) * blend;
            const float n0 = noise(), n1 = noise();
            nLp[0] += 0.3f * (n0 - nLp[0]); nLp[1] += 0.3f * (n1 - nLp[1]);
            const float amp = sCrush * 0.35f * juce::jmin (0.4f, envSlow);
            xl += (n0 - nLp[0]) * amp;
            xr += (n1 - nLp[1]) * amp;
        }

        // ---- chorus / ensemble
        if (sChorus > 0.002f)
        {
            const size_t w = (size_t) (chW & 4095);
            chBuf[0][w] = xl; chBuf[1][w] = xr;
            chLfo += 0.45f * 6.2831853f / (float) sr; if (chLfo > 6.2831853f) chLfo -= 6.2831853f;
            const float d0 = (0.012f + 0.0012f * std::sin (chLfo)) * (float) sr;
            const float d1 = (0.014f + 0.0012f * std::sin (chLfo + 2.1f)) * (float) sr;
            const float wl = readCh (0, d0), wr = readCh (1, d1);
            xl = xl * (1.0f - 0.35f * sChorus) + wl * 0.75f * sChorus;
            xr = xr * (1.0f - 0.35f * sChorus) + wr * 0.75f * sChorus;
            ++chW;
        }

        // ---- saturacion limpia (ADAA): solo cuando hay drive
        if (sDrive > 0.003f)
        {
            const float gain = 1.0f + sDrive * 4.5f;
            const float blend = juce::jmin (1.0f, sDrive * 4.0f);
            xl = xl + (satCh (0, xl, gain) - xl) * blend;
            xr = xr + (satCh (1, xr, gain) - xr) * blend;
        }

        // ---- filtro LP + HP (suave, sin resonancia agresiva)
        float lpEff = sLp;
        if (sSweep > 0.01f)       // barrido de filtro al ritmo del tempo (misma nota, color que se mueve)
        {
            sweepPh += 1.0 / juce::jmax (4096.0, P.gateSamples * 16.0);
            if (sweepPh >= 1.0) sweepPh -= 1.0;
            const float lfo = 0.5f - 0.5f * std::cos (6.2831853f * (float) sweepPh);
            lpEff = std::min (sLp, 9000.0f) * std::pow (0.06f, sSweep * lfo);
        }
        if (lpEff < 0.44f * (float) sr || sHp > 24.0f)
        {
            if ((coefCount++ & 7) == 0)
            {
                const float gl_ = std::tan (3.14159265f * juce::jmin (lpEff, 0.45f * (float) sr) / (float) sr);
                const float k = 1.25f;
                a1 = 1.0f / (1.0f + gl_ * (gl_ + k)); a2 = gl_ * a1; a3 = gl_ * a2;
                const float gh = std::tan (3.14159265f * sHp / (float) sr);
                b1 = 1.0f / (1.0f + gh * (gh + k)); b2 = gh * b1; b3 = gh * b2;
                kk = k;
            }
            if (lpEff < 0.44f * (float) sr) { xl = svfLp (0, xl); xr = svfLp (1, xr); }
            if (sHp > 24.0f) { xl = svfHp (0, xl); xr = svfHp (1, xr); }
        }

        // ---- tono: inclinacion oscuro <-> brillante (misma nota, distinto color) + aire
        if (std::abs (sTone) > 0.01f || sAir > 0.004f)
        {
            const float gLo = std::pow (10.0f, -sTone * 15.0f / 20.0f), gHi = std::pow (10.0f, sTone * 15.0f / 20.0f);
            toneLp[0] += toneA * (xl - toneLp[0]); toneLp[1] += toneA * (xr - toneLp[1]);
            xl = toneLp[0] * gLo + (xl - toneLp[0]) * gHi;
            xr = toneLp[1] * gLo + (xr - toneLp[1]) * gHi;
            airLp[0] += airA * (xl - airLp[0]); airLp[1] += airA * (xr - airLp[1]);
            const float hl = xl - airLp[0], hr = xr - airLp[1];
            xl += sAir * 1.6f * (hl + 0.35f * hl * std::abs (hl) * 4.0f);
            xr += sAir * 1.6f * (hr + 0.35f * hr * std::abs (hr) * 4.0f);
        }

        // ---- auto-pan al tempo y ensanchador (Haas) para que suene grande y caro
        if (sPan > 0.01f)
        {
            panPh += 1.0 / juce::jmax (2048.0, P.gateSamples * 2.0);
            if (panPh >= 1.0) panPh -= 1.0;
            const float p = std::sin (6.2831853f * (float) panPh);
            xl *= (1.0f - 0.8f * sPan * (0.5f + 0.5f * p)) * (1.0f + 0.25f * sPan);
            xr *= (1.0f - 0.8f * sPan * (0.5f - 0.5f * p)) * (1.0f + 0.25f * sPan);
        }
        {
            haasL[(size_t) hw] = xl; haasR[(size_t) hw] = xr;
            if (sWiden > 0.01f)
            {
                const float dl = haasL[(size_t) ((hw - haasA) & 4095)], dr = haasR[(size_t) ((hw - haasB) & 4095)];
                const float k = 1.0f / (1.0f + 0.35f * sWiden);
                const float nl = (xl + sWiden * 0.6f * dr) * k, nr = (xr + sWiden * 0.6f * dl) * k;
                xl = nl; xr = nr;
            }
            hw = (hw + 1) & 4095;
        }

        // ---- eco ping-pong limpio, con ducking para que no tape la melodia
        if (sDlyMix > 0.002f || P.dlyMix > 0.002f)
        {
            dlyCur += ((double) P.dlySamples - dlyCur) * 0.0015;
            const double cur = juce::jlimit (16.0, (double) (dlySize - 8), dlyCur);
            const double rp = (double) dwp - cur;
            const int64_t i0 = (int64_t) std::floor (rp);
            const float fr = (float) (rp - (double) i0);
            const size_t a = (size_t) (i0 & dMask), b = (size_t) ((i0 + 1) & dMask);
            const size_t am = (size_t) ((i0 - 1) & dMask), bp = (size_t) ((i0 + 2) & dMask);
            const float rdL = cubic (dline[0][am], dline[0][a], dline[0][b], dline[0][bp], fr);
            const float rdR = cubic (dline[1][am], dline[1][a], dline[1][b], dline[1][bp], fr);
            // la realimentacion pasa por un filtro paso banda: el eco nunca se vuelve barro ni chirrido
            fbLp[0] += fbLpA * (rdL - fbLp[0]); fbHpS[0] += fbHpA * (fbLp[0] - fbHpS[0]);
            fbLp[1] += fbLpA * (rdR - fbLp[1]); fbHpS[1] += fbHpA * (fbLp[1] - fbHpS[1]);
            const float fL = fbLp[0] - fbHpS[0], fR = fbLp[1] - fbHpS[1];
            const float exl = xl + (P.fxOnly ? shL * sSrc * 0.6f : 0.0f), exr = xr + (P.fxOnly ? shR * sSrc * 0.6f : 0.0f);
            dline[0][(size_t) (dwp & dMask)] = softClip (exl + P.dlyFb * fR);
            dline[1][(size_t) (dwp & dMask)] = softClip (exr + P.dlyFb * fL);
            ++dwp;
            const float d = sDlyMix * duckGain();
            xl += d * rdL;
            xr += d * rdR;
        }

        outL = std::isfinite (xl) ? xl : 0.0f;
        outR = std::isfinite (xr) ? xr : 0.0f;
    }

    Params P;

private:
    struct Grain { bool on = false; double pos = 0.0, inc = 1.0; int age = 0, len = 1; float gl = 1.0f, gr = 1.0f; };
    struct Bell { bool on = false; float ph = 0, phm = 0, f = 440, env = 0, amp = 0, pl = 0.5f, pr = 0.5f; };
    struct Bp { float s1 = 0, s2 = 0, a1 = 0, a2 = 0, a3 = 0; };

    // ---- seguidor de tono (YIN simplificado) sobre una señal decimada
    struct Pitch
    {
        static constexpr int N = 2048;
        std::array<float, N> buf {};
        std::array<float, 260> d {};
        int wp = 0, dec = 4, decCnt = 0, sinceRun = 0, stable = 0, lastCand = -1;
        float acc = 0.0f, fsd = 12000.0f, note = 57.0f;
        bool have = false;

        void prepare (double sr) { dec = std::max (1, (int) std::round (sr / 12000.0)); fsd = (float) (sr / dec); reset(); }
        void reset() { buf.fill (0.0f); wp = decCnt = sinceRun = stable = 0; lastCand = -1; acc = 0.0f; note = 57.0f; have = false; }

        void push (float x)
        {
            acc += x;
            if (++decCnt >= dec)
            {
                buf[(size_t) wp] = acc / (float) dec;
                wp = (wp + 1) & (N - 1);
                acc = 0.0f; decCnt = 0;
                if (++sinceRun >= 256) { sinceRun = 0; analyse(); }
            }
        }

        void analyse()
        {
            const int W = 512;
            const int tauMin = std::max (2, (int) (fsd / 800.0f)), tauMax = std::min (255, (int) (fsd / 70.0f));
            const int total = W + tauMax + 1;
            auto at = [&] (int i) { return buf[(size_t) ((wp - total + i) & (N - 1))]; };
            float e = 0.0f;
            for (int j = 0; j < W; ++j) { const float v = at (tauMax + 1 + j); e += v * v; }
            if (e / (float) W < 2.0e-5f) return;

            d[0] = 1.0f;
            float running = 0.0f;
            std::array<float, 260> cm {};
            cm[0] = 1.0f;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                float s = 0.0f;
                for (int j = 0; j < W; ++j)
                {
                    const float df = at (tauMax + 1 + j) - at (tauMax + 1 + j - tau);
                    s += df * df;
                }
                d[(size_t) tau] = s;
                running += s;
                cm[(size_t) tau] = running > 1.0e-12f ? s * (float) tau / running : 1.0f;
            }
            int best = -1;
            for (int tau = tauMin; tau <= tauMax - 1; ++tau)
                if (cm[(size_t) tau] < 0.18f)
                {
                    int t = tau;
                    while (t + 1 <= tauMax - 1 && cm[(size_t) t + 1] < cm[(size_t) t]) ++t;
                    best = t; break;
                }
            if (best < 0) return;
            float tauF = (float) best;
            const float y0 = cm[(size_t) best - 1], y1 = cm[(size_t) best], y2 = cm[(size_t) best + 1];
            const float den = y0 - 2.0f * y1 + y2;
            if (std::abs (den) > 1.0e-9f) tauF += 0.5f * (y0 - y2) / den;
            const float f = fsd / tauF;
            if (f < 60.0f || f > 900.0f) return;
            const int cand = (int) std::round (69.0f + 12.0f * std::log2 (f / 440.0f));
            if (cand == lastCand) ++stable; else { stable = 0; lastCand = cand; }
            if (stable >= 1)
            {
                float n = (float) cand;
                while (n < 45.0f) n += 12.0f;
                while (n > 69.0f) n -= 12.0f;
                note = n; have = true;
            }
        }
    };

    // ---------------------------------------------------------------- generador
    float fsin (float ph) const
    {
        ph -= std::floor (ph);
        const float idx = ph * 4096.0f;
        const int i = (int) idx;
        const float fr = idx - (float) i;
        return sinTab[(size_t) i] + (sinTab[(size_t) i + 1] - sinTab[(size_t) i]) * fr;
    }

    void generate (bool onset, float& gl, float& gr)
    {
        static const int chord[4][4] = { { -12, 0, 12, 24 }, { 0, 7, 12, 19 }, { 0, 4, 7, 16 }, { 0, 3, 7, 15 } };
        const int tun = juce::jlimit (0, 3, P.tuning);
        const float note = pitch.have ? pitch.note : 57.0f;
        const float amp = juce::jmin (0.7f, genEnv * 1.7f);
        const float isr = 1.0f / (float) sr;

        if (P.genMode == 1)           // PAD: acorde de senos suaves que respira con la melodia
        {
            static const float pan[4] = { -0.6f, -0.2f, 0.2f, 0.6f };
            for (int v = 0; v < 4; ++v)
            {
                const float target = 440.0f * std::exp2 ((note + (float) chord[tun][v] - 69.0f) / 12.0f);
                padF[v] += (target - padF[v]) * 0.0008f;      // portamento suave
                for (int dd = 0; dd < 2; ++dd)
                {
                    const float det = dd == 0 ? 0.9965f : 1.0035f;
                    float& ph = padPh[v * 2 + dd];
                    ph += padF[v] * det * isr; if (ph >= 1.0f) ph -= 1.0f;
                    const float s = fsin (ph) + 0.30f * fsin (ph * 2.0f) + 0.10f * fsin (ph * 3.0f);
                    const float pp = juce::jlimit (-1.0f, 1.0f, pan[v] + (dd == 0 ? -0.25f : 0.25f));
                    gl += s * (0.5f - 0.5f * pp);
                    gr += s * (0.5f + 0.5f * pp);
                }
            }
            padLp[0] += 0.12f * (gl - padLp[0]); padLp[1] += 0.12f * (gr - padLp[1]);
            gl = padLp[0] * amp * 0.28f;
            gr = padLp[1] * amp * 0.28f;
        }
        else if (P.genMode == 2)      // AIRE: ruido filtrado afinado a la nota, como viento musical
        {
            const float f1 = juce::jlimit (150.0f, 5000.0f, 440.0f * std::exp2 ((note + 12.0f - 69.0f) / 12.0f));
            const float f2 = juce::jlimit (150.0f, 8000.0f, f1 * (tun >= 2 ? 1.5f : 2.0f));
            if ((airCount++ & 63) == 0)
            {
                for (auto* bp : { &airL[0], &airR[0] }) setBp (*bp, f1, 14.0f);
                for (auto* bp : { &airL[1], &airR[1] }) setBp (*bp, f2, 14.0f);
            }
            const float nl = noise(), nr = noise();
            gl = (airBp (airL[0], nl) + 0.7f * airBp (airL[1], nl)) * amp * 3.2f;
            gr = (airBp (airR[0], nr) + 0.7f * airBp (airR[1], nr)) * amp * 3.2f;
        }
        else if (P.genMode == 3)      // CAMPANAS: FM que se dispara con cada golpe de la melodia
        {
            if (onset)
            {
                static const int pal[4][5] = { { 12, 24, 12, 19, 24 }, { 12, 19, 24, 12, 31 }, { 12, 16, 19, 24, 28 }, { 12, 15, 19, 24, 27 } };
                for (auto& b : bells)
                    if (! b.on)
                    {
                        const int iv = pal[tun][rng.nextInt (5)];
                        b.on = true; b.f = 440.0f * std::exp2 ((note + (float) iv - 69.0f) / 12.0f);
                        b.ph = b.phm = 0.0f; b.env = 1.0f; b.amp = 0.45f * juce::jmin (1.0f, 0.3f + envFast * 3.0f);
                        const float pn = 2.0f * rng.nextFloat() - 1.0f;
                        b.pl = 0.5f - 0.5f * pn * 0.8f; b.pr = 0.5f + 0.5f * pn * 0.8f;
                        break;
                    }
            }
            const float dec = std::exp (-1.0f / (1.6f * (float) sr));
            for (auto& b : bells)
            {
                if (! b.on) continue;
                b.ph += b.f * isr; b.phm += b.f * 3.5f * isr;
                if (b.ph >= 1.0f) b.ph -= 1.0f;
                if (b.phm >= 1.0f) b.phm -= 1.0f;
                const float s = fsin (b.ph + 0.18f * b.env * b.env * fsin (b.phm)) * b.env * b.amp;
                gl += s * b.pl; gr += s * b.pr;
                b.env *= dec;
                if (b.env < 0.002f) b.on = false;
            }
        }
    }

    void setBp (Bp& b, float f, float q) const
    {
        const float g = std::tan (3.14159265f * juce::jmin (f, 0.45f * (float) sr) / (float) sr);
        const float k = 1.0f / q;
        b.a1 = 1.0f / (1.0f + g * (g + k)); b.a2 = g * b.a1; b.a3 = g * b.a2;
    }
    static float airBp (Bp& b, float x)
    {
        const float v3 = x - b.s2;
        const float v1 = b.a1 * b.s1 + b.a2 * v3;
        const float v2 = b.s2 + b.a2 * b.s1 + b.a3 * v3;
        b.s1 = 2.0f * v1 - b.s1; b.s2 = 2.0f * v2 - b.s2;
        return v1 * 0.1f;
    }
    float noise() { return (float) (2.0 * rng.nextDouble() - 1.0); }

    // ---------------------------------------------------------------- utilidades
    static float cubic (float y0, float y1, float y2, float y3, float t)
    {
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    static float softClip (float x)
    {
        if (! (std::abs (x) < 16.0f)) return 0.0f;
        return x / (1.0f + 0.25f * std::abs (x));
    }
    static float logCosh (float v) { const float a = std::abs (v); return a + std::log1p (std::exp (-2.0f * a)) - 0.6931472f; }

    float satCh (int c, float x, float gain)
    {
        float v = x * gain;
        float bias = 0.0f;
        if (P.satType == 1) bias = 0.25f;          // asimetrica: armonicos pares, calida
        if (P.satType == 2) v *= 1.5f;             // mas agresiva
        const float xn = v + bias;
        const float dx = xn - adaaX[c];
        float y = std::abs (dx) > 1.0e-5f ? (logCosh (xn) - logCosh (adaaX[c])) / dx : std::tanh (0.5f * (xn + adaaX[c]));
        adaaX[c] = xn;
        y -= (bias != 0.0f ? std::tanh (bias) : 0.0f);
        y /= (1.0f + 0.32f * (gain - 1.0f));        // compensa el volumen: saturar no sube el nivel
        dcS[c] += dcA * (y - dcS[c]);
        return y - dcS[c];
    }

    float svfLp (int c, float x)
    {
        const float v3 = x - s2[c];
        const float v1 = a1 * s1[c] + a2 * v3;
        const float v2 = s2[c] + a2 * s1[c] + a3 * v3;
        s1[c] = 2.0f * v1 - s1[c]; s2[c] = 2.0f * v2 - s2[c];
        return v2;
    }
    float svfHp (int c, float x)
    {
        const float v3 = x - h2[c];
        const float v1 = b1 * h1[c] + b2 * v3;
        const float v2 = h2[c] + b2 * h1[c] + b3 * v3;
        h1[c] = 2.0f * v1 - h1[c]; h2[c] = 2.0f * v2 - h2[c];
        return x - kk * v1 - v2;
    }

    float readCh (int c, float d) const
    {
        const float rp = (float) chW - d;
        const int i0 = (int) std::floor (rp);
        const float fr = rp - (float) i0;
        const float a = chBuf[(size_t) c][(size_t) (i0 & 4095)], b = chBuf[(size_t) c][(size_t) ((i0 + 1) & 4095)];
        return a + (b - a) * fr;
    }

    void spawnGrain (float)
    {
        Grain* g = nullptr;
        for (auto& x : grains)
            if (! x.on) { g = &x; break; }
        if (g == nullptr) return;
        auto rnd = [this] { return (float) (2.0 * rng.nextDouble() - 1.0); };

        double len = juce::jmax (32.0, (double) P.sizeSec * sr * (1.0 + (double) P.spread * 0.4 * (double) rnd()));
        // la nota nunca cambia: los granos se leen a la velocidad original
        const double inc = 1.0;
        const bool rev = (P.dir == 1) || (P.dir == 2 && rng.nextBool());

        const double maxBack = (double) (ringSize - 16);
        if (len * inc > maxBack * 0.5) len = maxBack * 0.5 / inc;
        double off = (double) P.offsetSec * sr * (1.0 + (double) P.spread * 0.6 * (double) rnd());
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

    void spawnFrag()
    {
        Grain* g = nullptr;
        for (auto& x : frag) if (! x.on) { g = &x; break; }
        if (g == nullptr) return;
        const double grid = juce::jmax (256.0, P.fragGrid);
        double len = juce::jmax (96.0, (double) P.fragSizeSec * sr * (0.75 + 0.5 * (double) rng.nextFloat()));
        double off = (double) (1 + rng.nextInt (4)) * grid;
        off = juce::jmax (off, len + 64.0);
        off = juce::jmin (off, (double) (ringSize - 64) - len);
        const double start = (double) absWp - off - len;
        const bool rev = rng.nextFloat() < 0.28f;
        g->pos = rev ? start + len : start;
        g->inc = rev ? -1.0 : 1.0;
        g->len = (int) len; g->age = 0;
        const float pan = juce::jlimit (-1.0f, 1.0f, 0.9f * (2.0f * rng.nextFloat() - 1.0f));
        const float ang = (pan + 1.0f) * 0.7853982f;
        g->gl = std::cos (ang) * 1.4142135f; g->gr = std::sin (ang) * 1.4142135f;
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

    static constexpr int ringSize = 1 << 19;
    static constexpr int64_t ringMask = ringSize - 1;
    static constexpr int dlySize = 1 << 18;
    static constexpr int64_t dMask = dlySize - 1;

    double sr = 44100.0;
    std::array<std::vector<float>, 2> ring, dline, chBuf;
    std::vector<float> sinTab;
    int64_t absWp = 0, dwp = 0, chW = 0;

    std::array<Grain, 64> grains;
    std::array<Grain, 24> frag;
    double fragCount = 0.0;
    int crushCnt = 0;
    float crL = 0.0f, crR = 0.0f, nLp[2] = { 0, 0 }, sSrc = 0.0f, sFrag = 0.0f, sCrush = 0.0f;
    double grainCountdown = 0.0, gridCount = 0.0;
    float norm = 0.5f, lastGL = 0.0f, lastGR = 0.0f;

    float envFast = 0.0f, envSlow = 0.0f, fastRel = 0.99f, slowCoef = 0.001f, smK = 0.001f;
    float genEnv = 0.0f, duckEnv = 0.0f, genAtk = 0.01f, genRel = 0.0001f;
    int onsetCool = 0;

    double glPhase = 0.0, gatePhase = 0.0;
    bool glActive = false, glRev = false;
    int glSub = 1024, glIdx = 0;
    int64_t glStart = 0;

    float sAir = 0, sTone = 0, toneA = 0.1f, airA = 0.5f, toneLp[2] = { 0, 0 }, airLp[2] = { 0, 0 };
    float sSweep = 0, sPan = 0, sWiden = 0; double sweepPh = 0, panPh = 0;
    std::array<float, 4096> haasL {}, haasR {}; int hw = 0, haasA = 528, haasB = 816;
    float sGran = 0, sGen = 0, sDrive = 0, sChorus = 0, sDlyMix = 0, sGate = 0, sLp = 20000.0f, sHp = 20.0f;
    float hpLp[2] = { 0, 0 }, hpA = 0.02f, fbLpA = 0.4f, fbHpA = 0.03f, dcA = 0.002f;
    float adaaX[2] = { 0, 0 }, dcS[2] = { 0, 0 };
    float s1[2] = { 0, 0 }, s2[2] = { 0, 0 }, h1[2] = { 0, 0 }, h2[2] = { 0, 0 };
    float a1 = 0, a2 = 0, a3 = 0, b1 = 0, b2 = 0, b3 = 0, kk = 1.25f;
    int coefCount = 0;
    float fbLp[2] = { 0, 0 }, fbHpS[2] = { 0, 0 };
    float chLfo = 0.0f;
    double dlyCur = 10000.0;

    // generador
    Pitch pitch;
    float padF[4] = { 220, 220, 220, 220 }, padPh[8] = {}, padLp[2] = { 0, 0 };
    std::array<Bell, 8> bells;
    Bp airL[2], airR[2];
    int airCount = 0;

    juce::Random rng { 1234567 };
};
