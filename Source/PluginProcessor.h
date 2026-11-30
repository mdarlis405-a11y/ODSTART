#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>

class OdStartProcessor : public juce::AudioProcessor
{
public:
    OdStartProcessor();
    ~OdStartProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ODSTART"; }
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

    // Curva: x en 0..1 -> ganancia 0..1 (0 = silencio al disparar, 1 = volumen normal)
    static float curveShape (int shape, float x);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> uiPhase { 0.0f };   // para dibujar el cursor en la interfaz
    std::array<std::atomic<float>, 256> waveBins {};   // forma de onda por fase (para la interfaz)

private:
    std::atomic<float> *pLength, *pMode, *pShape, *pMix, *pDepth, *pBand, *pXover, *pThresh, *pListen;

    juce::dsp::LinkwitzRileyFilter<float> xover;
    double sr = 44100.0;
    double runPos = 1.0e12;   // muestras desde el ultimo disparo (MIDI/AUDIO)
    double freePos = 0.0;     // contador libre si el host no esta reproduciendo
    float env = 0.0f;
    bool gate = false;
    int cooldown = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OdStartProcessor)
};
