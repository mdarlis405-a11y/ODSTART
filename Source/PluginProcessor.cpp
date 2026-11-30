#include "PluginProcessor.h"
#include "PluginEditor.h"

OdStartProcessor::OdStartProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pLength = apvts.getRawParameterValue ("length");
    pMode   = apvts.getRawParameterValue ("mode");
    pShape  = apvts.getRawParameterValue ("shape");
    pMix    = apvts.getRawParameterValue ("mix");
    pDepth  = apvts.getRawParameterValue ("depth");
    pBand   = apvts.getRawParameterValue ("band");
    pXover  = apvts.getRawParameterValue ("xover");
    pThresh = apvts.getRawParameterValue ("thresh");
    pListen = apvts.getRawParameterValue ("listen");
}

juce::AudioProcessorValueTreeState::ParameterLayout OdStartProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Trigger",
            StringArray { "SYNC", "MIDI", "AUDIO" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Length",
            StringArray { "1/8", "1/4", "1/2", "1/1" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "shape", 1 }, "Shape",
            StringArray { "Linear", "Ease In", "Ease Out", "S-Curve", "Punch", "Pump", "Smooth", "Gate",
                          "Dip", "Bounce", "Step", "Swell", "Pluck", "Stairs", "Wobble", "Long" }, 3));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, "Depth",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "band", 1 }, "Band", false));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "listen", 1 }, "Listen", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "xover", 1 }, "Crossover",
            NormalisableRange<float> (40.0f, 400.0f, 1.0f, 0.5f), 150.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "thresh", 1 }, "Threshold",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.3f));
    return l;
}

float OdStartProcessor::curveShape (int shape, float x)
{
    x = juce::jlimit (0.0f, 1.0f, x);
    auto smooth = [] (float t) { return t * t * (3.0f - 2.0f * t); };
    switch (shape)
    {
        case 0: return x;
        case 1: return x * x;
        case 2: return 1.0f - (1.0f - x) * (1.0f - x);
        case 3: return smooth (x);
        case 4: return std::pow (x, 0.4f);
        case 5: return x * x * x;
        case 6: return smooth (smooth (x));
        case 7: return x < 0.15f ? 0.0f : smooth ((x - 0.15f) / 0.85f);
        case 8:  return x < 0.1f ? 1.0f - x / 0.1f : smooth ((x - 0.1f) / 0.9f);
        case 9:  return juce::jlimit (0.0f, 1.0f, smooth (x) * (1.0f - 0.35f * std::sin (4.0f * juce::MathConstants<float>::pi * x) * (1.0f - x)));
        case 10: return smooth (juce::jlimit (0.0f, 1.0f, (x - 0.4f) / 0.2f));
        case 11: return std::sin (juce::MathConstants<float>::halfPi * x);
        case 12: return (1.0f - std::exp (-6.0f * x)) / (1.0f - std::exp (-6.0f));
        case 13: { const float s = x * 4.0f; const float fl = std::floor (s); return (fl + smooth (s - fl)) / 4.0f; }
        case 14: return juce::jlimit (0.0f, 1.0f, x + 0.18f * std::sin (4.0f * juce::MathConstants<float>::pi * x) * (1.0f - x));
        case 15: return x < 0.35f ? 0.0f : smooth ((x - 0.35f) / 0.65f);
        default: return x;
    }
}

bool OdStartProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;
    auto sc = layouts.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::stereo() || sc == juce::AudioChannelSet::mono();
}

void OdStartProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    xover.prepare (spec);
    xover.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    xover.reset();
    runPos = 1.0e12;
    freePos = 0.0;
    env = 0.0f;
    gate = false;
    cooldown = 0;
    for (auto& w : waveBins) w.store (0.0f);
}

void OdStartProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    auto main = getBusBuffer (buffer, true, 0);
    const int numCh = juce::jmin (main.getNumChannels(), 2);

    // Sidechain externo (si esta activo)
    const float* scPtr[2] = { nullptr, nullptr };
    int scCh = 0;
    if (getBusCount (true) > 1)
        if (auto* b = getBus (true, 1))
            if (b->isEnabled())
            {
                auto scBuf = getBusBuffer (buffer, true, 1);
                scCh = juce::jmin (scBuf.getNumChannels(), 2);
                for (int c = 0; c < scCh; ++c)
                    scPtr[c] = scBuf.getReadPointer (c);
            }

    // Notas MIDI como disparadores
    int midiPos[64];
    int nMidi = 0;
    for (const auto m : midi)
        if (m.getMessage().isNoteOn() && nMidi < 64)
            midiPos[nMidi++] = m.samplePosition;
    int mi = 0;

    // Info del host
    double bpm = 120.0, ppq = 0.0;
    bool playing = false, havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { ppq = *p; havePpq = true; }
        }
    if (bpm <= 0.0) bpm = 120.0;

    static const float beatsTable[4] = { 0.5f, 1.0f, 2.0f, 4.0f };
    const int mode  = (int) pMode->load();
    const int shape = (int) pShape->load();
    const double lenBeats = beatsTable[juce::jlimit (0, 3, (int) pLength->load())];
    const double samplesPerBeat = sr * 60.0 / bpm;
    const double lenSamples = juce::jmax (1.0, lenBeats * samplesPerBeat);

    const float mix = pMix->load(), depth = pDepth->load(), thr = pThresh->load();
    const bool band = pBand->load() > 0.5f;
    const bool listen = band && pListen->load() > 0.5f;
    if (band) xover.setCutoffFrequency (pXover->load());
    const float relCoef = std::exp (-1.0f / (0.01f * (float) sr));

    float phase = 1.0f;
    float localBins[256];
    for (auto& v : localBins) v = -1.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        // Nivel para el detector de audio
        float level = 0.0f;
        if (scCh > 0)
            for (int c = 0; c < scCh; ++c) level = juce::jmax (level, std::abs (scPtr[c][i]));
        else
            for (int c = 0; c < numCh; ++c) level = juce::jmax (level, std::abs (main.getSample (c, i)));

        if (mode == 0) // SYNC
        {
            if (havePpq && playing)
            {
                double b = std::fmod (ppq + (double) i / samplesPerBeat, lenBeats);
                if (b < 0.0) b += lenBeats;
                phase = (float) (b / lenBeats);
            }
            else
            {
                phase = (float) (freePos / lenSamples);
                freePos += 1.0;
                if (freePos >= lenSamples) freePos -= lenSamples;
            }
        }
        else
        {
            if (mode == 1) // MIDI
            {
                while (mi < nMidi && midiPos[mi] <= i) { runPos = 0.0; ++mi; }
            }
            else           // AUDIO
            {
                env = level > env ? level : env * relCoef;
                if (cooldown > 0) --cooldown;
                if (env > thr && ! gate && cooldown <= 0)
                {
                    runPos = 0.0;
                    gate = true;
                    cooldown = (int) (0.05 * sr);
                }
                if (env < thr * 0.5f) gate = false;
            }
            phase = (float) juce::jmin (1.0, runPos / lenSamples);
            runPos = juce::jmin (runPos + 1.0, 1.0e12);
        }

        const float g = 1.0f - depth * (1.0f - curveShape (shape, phase));
        {
            const int bi = juce::jlimit (0, 255, (int) (phase * 255.0f));
            localBins[bi] = juce::jmax (localBins[bi], level);
        }

        for (int c = 0; c < numCh; ++c)
        {
            float* d = main.getWritePointer (c);
            const float dry = d[i];
            float wet;
            if (band)
            {
                float lo, hi;
                xover.processSample (c, dry, lo, hi);
                if (listen) { d[i] = lo * g; continue; }
                wet = lo * g + hi;
            }
            else
                wet = dry * g;
            d[i] = dry + (wet - dry) * mix;
        }
    }
    for (int k = 0; k < 256; ++k)
        if (localBins[k] >= 0.0f)
            waveBins[(size_t) k].store (waveBins[(size_t) k].load() * 0.7f + juce::jmin (1.0f, localBins[k]) * 0.3f);
    uiPhase.store (phase);
}

juce::AudioProcessorEditor* OdStartProcessor::createEditor() { return new OdStartEditor (*this); }

void OdStartProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void OdStartProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OdStartProcessor(); }
