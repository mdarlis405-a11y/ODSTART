#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include "TextureEngine.h"
#include "SpaceFx.h"

class OdStartProcessor : public juce::AudioProcessor
{
public:
    using Nodes = std::vector<juce::Point<float>>;
    static constexpr int waveBinsCount = 512;
    static constexpr int keyBufSize = 32768;
    static constexpr int numTexCurves = 3;   // 0 intensidad, 1 filtro, 2 pitch
    static constexpr int numShapes = 32;     // 0-15 curvas propias, 16-31 estilo Kickstart
    static constexpr int discoShape = 15;    // "PA LA DISCO" (curva por defecto)

    OdStartProcessor();
    ~OdStartProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "FRISAO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- curva de volumen ----
    static float curveShape (int shape, float x);
    static float evalNodes (const Nodes& nodes, float x);
    static const Nodes& discoNodes();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void applyPreset (int shape);
    void setCurveNodes (const Nodes&, bool custom);
    Nodes getCurveNodes() const;
    void loadCurveFromState();

    // ---- curvas de textura ----
    static float texCurveDefault (int which) { return which == 0 ? 1.0f : 0.5f; }
    static Nodes texPresetNodes (int kind, float flat);
    void setTexNodes (int which, const Nodes&);
    Nodes getTexNodes (int which) const;

    // ---- sonidos de textura (estilo Portal)
    static int numTexPresets();
    static juce::String texPresetName (int i);
    void applyTexPreset (int i);
    void randomizeTexture();
    std::atomic<float> uiTexLevel { 0.0f }, uiInLevel { 0.0f }, uiOutLevel { 0.0f };

    // ---- presets del usuario (SAVE / GUARDADOS) ----
    // kind 0 = sidechain (curva + parametros del sidechain), 1 = texturas (parametros y curvas de textura)
    static juce::File presetsDir (int kind);
    static bool isSideId (const juce::String& id);
    void savePreset (const juce::String& name, int kind);
    juce::Array<juce::File> getPresetFiles (int kind) const;
    bool loadPresetFile (const juce::File&, int kind);

    juce::AudioProcessorValueTreeState apvts;

    // ---- datos para la interfaz ----
    std::atomic<float> uiPhase { 0.0f };
    std::array<std::atomic<float>, waveBinsCount> waveMin {}, waveMax {};
    std::array<std::atomic<float>, 512> curveTable {};
    std::array<std::array<std::atomic<float>, 512>, numTexCurves> texTable {};
    std::atomic<bool> customCurve { false };

    std::array<float, keyBufSize> keyBuf {};
    std::atomic<int> keyPos { 0 };
    double getSR() const { return sr; }

private:
    using Ptr = std::atomic<float>*;
    Ptr pLength, pMode, pShape, pMix, pDepth, pBand, pXover, pListen,
        pTexture, pSat, pCrush, pTexFollow, pTexAmt, pTexMix, pSatDrive, pCrushBits, pCrushRate,
        pGran, pGrFreeze, pGrDens, pGrSize, pGrPitch, pGrOffset, pGrSpread, pGrWidth, pGrDir, pGrShape, pGrQuant,
        pSatType, pSatTone, pRev, pRevSize, pRevDamp, pRevMix, pRevFreeze,
        pDly, pDlyTime, pDlyFb, pDlyMix, pGlitch, pGlRate, pGlProb, pGlRep, pGlRev,
        pFlt, pFltType, pFltCut, pFltRes, pTexVol,
        pScon, pGranAmt, pDeep, pReverse, pTuning, pShimmer, pGrFb, pGenMode, pGenLvl, pGate, pGateRate;
    std::array<Ptr, 8> pO {};
    std::array<int, 128> midiHits {}; int numMidiHits = 0;
    Ptr pTone, pAir, pLowCut;

    static Nodes sanitise (const Nodes&);

    mutable juce::CriticalSection nodeLock;
    Nodes nodes;
    std::array<Nodes, numTexCurves> texNodes;

    juce::dsp::LinkwitzRileyFilter<float> xover;
    TextureEngine engine;
    SpaceFx space;

    // limitador con anticipacion: nada pasa de ~-0.3 dBFS y suena transparente (sin saturar)
    struct Limiter
    {
        std::vector<float> bl, br, pk;
        int size = 1, pos = 0;
        float g = 1.0f, aAtt = 0.1f, aRel = 0.001f;
        void prepare (double sr, int look)
        {
            size = look + 1;
            bl.assign ((size_t) size, 0.0f); br = bl; pk = bl;
            pos = 0; g = 1.0f;
            aAtt = 1.0f - std::exp (-1.0f / (0.00035f * (float) sr));
            aRel = 1.0f - std::exp (-1.0f / (0.12f * (float) sr));
        }
        void process (float& l, float& r, float thr)
        {
            const float a = std::max (std::abs (l), std::abs (r));
            bl[(size_t) pos] = l; br[(size_t) pos] = r; pk[(size_t) pos] = a;
            float target = 1.0f;
            if (thr < 1.0e8f)
            {
                float m = 0.0f;
                for (int i = 0; i < size; ++i) m = std::max (m, pk[(size_t) i]);
                if (m > thr) target = thr / m;
            }
            g += (target - g) * (target < g ? aAtt : aRel);
            const int o = (pos + 1) % size;
            l = std::max (-1.0f, std::min (1.0f, bl[(size_t) o] * g));
            r = std::max (-1.0f, std::min (1.0f, br[(size_t) o] * g));
            pos = o;
        }
    };
    Limiter limiter;
    int lookAhead = 96;
    double freeBeat = 0.0;
    float uiOutS = 0.0f, driftS = 0.0f, sInT = 0.0f, ddT = 0.0f;
    double driftPh = 0.0;
    float dryS = 1.0f, pTexS = 0.0f, pInS = 0.0f, levG = 1.0f, shLvlS = 0.0f;
    juce::AudioBuffer<float> texBuf;

    double sr = 44100.0;
    double runPos = 1.0e12;
    double freePos = 0.0;
    float envFast = 0.0f, envSlow = 0.0f;
    int cooldown = 0;

    // suavizados (audio limpio, sin clics)
    float gStage1 = 1.0f, gStage2 = 1.0f;
    float mixS = 1.0f, depthS = 1.0f, bandS = 0.0f, listenS = 0.0f;
    float texGain = 0.0f, texAmtS = 0.0f, texMixS = 0.0f, texVolS = 1.0f;
    float sconS = 1.0f, revLvlS = 0.0f, sendS = 0.0f, uiTexS = 0.0f, uiInS = 0.0f;
    bool wasTexOn = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OdStartProcessor)
};
