#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

class OdStartProcessor : public juce::AudioProcessor
{
public:
    using Nodes = std::vector<juce::Point<float>>;
    static constexpr int waveBinsCount = 512;
    static constexpr int keyBufSize = 32768;

    OdStartProcessor();
    ~OdStartProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ODSTART"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- curva ----
    static float curveShape (int shape, float x);
    static float evalNodes (const Nodes& nodes, float x);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void applyPreset (int shape);
    void setCurveNodes (const Nodes&, bool custom);
    Nodes getCurveNodes() const;
    void loadCurveFromState();

    // ---- presets del usuario (boton SAVE) ----
    static juce::File presetsDir();
    void savePreset (const juce::String& name);
    juce::Array<juce::File> getPresetFiles() const;
    bool loadPresetFile (const juce::File&);

    juce::AudioProcessorValueTreeState apvts;

    // ---- datos para la interfaz ----
    std::atomic<float> uiPhase { 0.0f };
    std::array<std::atomic<float>, waveBinsCount> waveMin {}, waveMax {};
    std::array<std::atomic<float>, 512> curveTable {};
    std::atomic<bool> customCurve { false };

    std::array<float, keyBufSize> keyBuf {};
    std::atomic<int> keyPos { 0 };
    double getSR() const { return sr; }

private:
    std::atomic<float> *pLength, *pMode, *pShape, *pMix, *pDepth, *pBand, *pXover, *pListen,
                       *pTexture, *pSat, *pCrush, *pTexFollow, *pTexAmt, *pTexMix,
                       *pSatDrive, *pCrushBits, *pCrushRate;

    mutable juce::CriticalSection nodeLock;
    Nodes nodes;

    juce::dsp::LinkwitzRileyFilter<float> xover;
    double sr = 44100.0;
    double runPos = 1.0e12;
    double freePos = 0.0;
    float envFast = 0.0f, envSlow = 0.0f;
    int cooldown = 0;
    float smoothGain = 1.0f;
    float crushHold[2] = { 0.0f, 0.0f };
    int crushCount[2] = { 0, 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OdStartProcessor)
};
