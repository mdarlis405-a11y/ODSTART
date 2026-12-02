#include "PluginProcessor.h"
#include "PluginEditor.h"

OdStartProcessor::OdStartProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pLength    = apvts.getRawParameterValue ("length");
    pMode      = apvts.getRawParameterValue ("mode");
    pShape     = apvts.getRawParameterValue ("shape");
    pMix       = apvts.getRawParameterValue ("mix");
    pDepth     = apvts.getRawParameterValue ("depth");
    pBand      = apvts.getRawParameterValue ("band");
    pXover     = apvts.getRawParameterValue ("xover");
    pListen    = apvts.getRawParameterValue ("listen");
    pTexture   = apvts.getRawParameterValue ("texture");
    pSat       = apvts.getRawParameterValue ("sat");
    pCrush     = apvts.getRawParameterValue ("crush");
    pTexFollow = apvts.getRawParameterValue ("texfollow");
    pTexAmt    = apvts.getRawParameterValue ("texamt");
    pTexMix    = apvts.getRawParameterValue ("texmix");
    pSatDrive  = apvts.getRawParameterValue ("satdrive");
    pCrushBits = apvts.getRawParameterValue ("crushbits");
    pCrushRate = apvts.getRawParameterValue ("crushrate");

    for (auto& t : curveTable) t.store (1.0f);
    applyPreset (3);
}

juce::AudioProcessorValueTreeState::ParameterLayout OdStartProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 2 }, "Trigger",
            StringArray { "SYNC", "AUDIO" }, 0));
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

    // texturas
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "texture", 1 }, "Texturas", false));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "sat", 1 }, "Saturation", true));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "crush", 1 }, "Crush", false));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "texfollow", 1 }, "Follow Curve", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "texamt", 1 }, "Intensity",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "texmix", 1 }, "Texture Mix",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "satdrive", 1 }, "Sat Drive",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "crushbits", 1 }, "Crush Bits",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "crushrate", 1 }, "Crush Rate",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.3f));
    return l;
}

// ---------------------------------------------------------------- curvas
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

float OdStartProcessor::evalNodes (const Nodes& n, float x)
{
    const int N = (int) n.size();
    if (N == 0) return 1.0f;
    if (N == 1) return n[0].y;
    x = juce::jlimit (0.0f, 1.0f, x);

    int k = 0;
    while (k < N - 2 && x > n[(size_t) k + 1].x) ++k;

    auto slope = [&] (int i) -> float
    {
        const float dx = n[(size_t) i + 1].x - n[(size_t) i].x;
        return dx > 1.0e-6f ? (n[(size_t) i + 1].y - n[(size_t) i].y) / dx : 0.0f;
    };
    auto tangent = [&] (int i) -> float
    {
        if (i == 0) return slope (0);
        if (i == N - 1) return slope (N - 2);
        const float d0 = slope (i - 1), d1 = slope (i);
        return (d0 * d1 <= 0.0f) ? 0.0f : 0.5f * (d0 + d1);
    };

    const float x0 = n[(size_t) k].x, x1 = n[(size_t) k + 1].x, h = x1 - x0;
    if (h <= 1.0e-6f) return n[(size_t) k].y;

    const float d = slope (k);
    float m0 = tangent (k), m1 = tangent (k + 1);
    if (std::abs (d) < 1.0e-9f)
    {
        m0 = 0.0f; m1 = 0.0f;
    }
    else
    {
        const float a = m0 / d, b = m1 / d;
        const float s = a * a + b * b;
        if (s > 9.0f)
        {
            const float t = 3.0f / std::sqrt (s);
            m0 = t * a * d;
            m1 = t * b * d;
        }
    }

    const float t = (x - x0) / h, t2 = t * t, t3 = t2 * t;
    const float y = (2.0f * t3 - 3.0f * t2 + 1.0f) * n[(size_t) k].y
                  + (t3 - 2.0f * t2 + t) * h * m0
                  + (-2.0f * t3 + 3.0f * t2) * n[(size_t) k + 1].y
                  + (t3 - t2) * h * m1;
    return juce::jlimit (0.0f, 1.0f, y);
}

void OdStartProcessor::applyPreset (int shape)
{
    Nodes n;
    for (int k = 0; k <= 10; ++k)
    {
        const float x = (float) k / 10.0f;
        n.push_back ({ x, curveShape (shape, x) });
    }
    setCurveNodes (n, false);
}

void OdStartProcessor::setCurveNodes (const Nodes& in, bool custom)
{
    Nodes n = in;
    if (n.size() < 2) return;
    std::sort (n.begin(), n.end(), [] (juce::Point<float> a, juce::Point<float> b) { return a.x < b.x; });
    n.front().x = 0.0f;
    n.back().x = 1.0f;
    for (auto& p : n) p.y = juce::jlimit (0.0f, 1.0f, p.y);
    for (size_t i = 1; i + 1 < n.size(); ++i)
        n[i].x = juce::jlimit (n[i - 1].x + 0.005f, 0.995f, n[i].x);

    {
        const juce::ScopedLock sl (nodeLock);
        nodes = n;
    }
    for (int i = 0; i < 512; ++i)
        curveTable[(size_t) i].store (evalNodes (n, (float) i / 511.0f));
    customCurve.store (custom);

    juce::String s;
    for (auto& p : n)
        s << juce::String (p.x, 4) << ":" << juce::String (p.y, 4) << ";";
    apvts.state.setProperty ("curveNodes", s, nullptr);
    apvts.state.setProperty ("curveCustom", custom, nullptr);
}

OdStartProcessor::Nodes OdStartProcessor::getCurveNodes() const
{
    const juce::ScopedLock sl (nodeLock);
    return nodes;
}

void OdStartProcessor::loadCurveFromState()
{
    const juce::String s = apvts.state.getProperty ("curveNodes").toString();
    Nodes n;
    if (s.isNotEmpty())
    {
        for (auto& token : juce::StringArray::fromTokens (s, ";", ""))
        {
            auto xy = juce::StringArray::fromTokens (token, ":", "");
            if (xy.size() == 2)
                n.push_back ({ xy[0].getFloatValue(), xy[1].getFloatValue() });
        }
    }
    if (n.size() >= 2)
        setCurveNodes (n, (bool) apvts.state.getProperty ("curveCustom", false));
    else
        applyPreset ((int) pShape->load());
}

// ---------------------------------------------------------------- presets (SAVE)
juce::File OdStartProcessor::presetsDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("ODSTART").getChildFile ("Presets");
    d.createDirectory();
    return d;
}

void OdStartProcessor::savePreset (const juce::String& name)
{
    const auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty()) return;
    if (auto xml = apvts.copyState().createXml())
        xml->writeTo (presetsDir().getChildFile (safe + ".odpreset"));
}

juce::Array<juce::File> OdStartProcessor::getPresetFiles() const
{
    auto files = presetsDir().findChildFiles (juce::File::findFiles, false, "*.odpreset");
    std::sort (files.begin(), files.end(),
               [] (const juce::File& a, const juce::File& b) { return a.getFileName() < b.getFileName(); });
    return files;
}

bool OdStartProcessor::loadPresetFile (const juce::File& f)
{
    if (auto xml = juce::parseXML (f))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            loadCurveFromState();
            return true;
        }
    return false;
}

// ---------------------------------------------------------------- audio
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
    envFast = envSlow = 0.0f;
    cooldown = 0;
    smoothGain = 1.0f;
    for (int c = 0; c < 2; ++c) { crushHold[c] = 0.0f; crushCount[c] = 0; }
    for (auto& w : waveMin) w.store (0.0f);
    for (auto& w : waveMax) w.store (0.0f);
}

void OdStartProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    auto main = getBusBuffer (buffer, true, 0);
    const int numCh = juce::jmin (main.getNumChannels(), 2);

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
    const int mode = (int) pMode->load();
    const double lenBeats = beatsTable[juce::jlimit (0, 3, (int) pLength->load())];
    const double samplesPerBeat = sr * 60.0 / bpm;
    const double lenSamples = juce::jmax (1.0, lenBeats * samplesPerBeat);

    const float mix = pMix->load(), depth = pDepth->load();
    const bool band = pBand->load() > 0.5f;
    const bool listen = band && pListen->load() > 0.5f;
    if (band) xover.setCutoffFrequency (pXover->load());

    // texturas
    const bool texOn = pTexture->load() > 0.5f;
    const bool satOn = pSat->load() > 0.5f;
    const bool crushOn = pCrush->load() > 0.5f;
    const bool texFollow = pTexFollow->load() > 0.5f;
    const float texAmt = pTexAmt->load(), texMix = pTexMix->load();
    const float drive = 1.0f + pSatDrive->load() * 9.0f;
    const float bits = 12.0f - pCrushBits->load() * 9.0f;
    const float crushLevels = std::pow (2.0f, bits - 1.0f);
    const int crushHoldN = 1 + (int) (pCrushRate->load() * 15.0f);

    const float fastRel  = std::exp (-1.0f / (0.003f * (float) sr));
    const float slowCoef = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
    const float aDown = 1.0f - std::exp (-1.0f / (0.0015f * (float) sr));
    const float aUp   = 1.0f - std::exp (-1.0f / (0.003f  * (float) sr));

    auto crushFx = [&] (int c, float x) -> float
    {
        if (crushCount[c]-- <= 0)
        {
            crushCount[c] = crushHoldN - 1;
            crushHold[c] = std::round (x * crushLevels) / crushLevels;
        }
        return crushHold[c];
    };

    float phase = 1.0f;
    float localMin[waveBinsCount], localMax[waveBinsCount];
    for (int k = 0; k < waveBinsCount; ++k) { localMin[k] = 2.0f; localMax[k] = -2.0f; }
    int ki = keyPos.load();

    for (int i = 0; i < numSamples; ++i)
    {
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
        else           // AUDIO
        {
            envFast = level > envFast ? level : envFast * fastRel;
            envSlow += (level - envSlow) * slowCoef;
            if (cooldown > 0) --cooldown;
            if (envFast > 0.015f && envFast > envSlow * 2.0f && cooldown <= 0)
            {
                runPos = 0.0;
                cooldown = (int) (0.06 * sr);
            }
            phase = (float) juce::jmin (1.0, runPos / lenSamples);
            runPos = juce::jmin (runPos + 1.0, 1.0e12);
        }

        const float cpos = phase * 511.0f;
        const int i0 = juce::jlimit (0, 510, (int) cpos);
        const float fr = cpos - (float) i0;
        const float c0 = curveTable[(size_t) i0].load (std::memory_order_relaxed);
        const float c1 = curveTable[(size_t) i0 + 1].load (std::memory_order_relaxed);
        const float cv = c0 + (c1 - c0) * fr;

        const float gTarget = 1.0f - depth * (1.0f - cv);
        smoothGain += (gTarget - smoothGain) * (gTarget < smoothGain ? aDown : aUp);
        const float g = smoothGain;

        float mono = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            float* d = main.getWritePointer (c);
            const float dry = d[i];
            mono += dry;

            float lo = 0.0f, hi = 0.0f;
            if (band) xover.processSample (c, dry, lo, hi);
            if (listen) { d[i] = lo * g; continue; }

            float body = band ? (lo * g + hi) : (dry * g);
            if (texOn && (satOn || crushOn))
            {
                const float src = band ? lo : dry;
                float fx = 0.0f;
                if (satOn) fx += std::tanh (drive * src) * 0.8f;
                if (crushOn) fx += crushFx (c, src);
                const float wgt = texFollow ? (1.0f - g) : 1.0f;
                body += fx * wgt * texAmt * texMix * 0.5f;
            }
            d[i] = dry + (body - dry) * mix;
        }

        const float m = mono / (float) juce::jmax (1, numCh);
        keyBuf[(size_t) ki] = m;
        ki = (ki + 1) & (keyBufSize - 1);

        const int wb = juce::jlimit (0, waveBinsCount - 1, (int) (phase * (float) (waveBinsCount - 1)));
        localMax[wb] = juce::jmax (localMax[wb], m);
        localMin[wb] = juce::jmin (localMin[wb], m);
    }

    keyPos.store (ki);
    for (int k = 0; k < waveBinsCount; ++k)
        if (localMax[k] > -1.5f)
        {
            const size_t ks = (size_t) k;
            waveMax[ks].store (waveMax[ks].load() * 0.6f + juce::jlimit (-1.0f, 1.0f, localMax[k]) * 0.4f);
            waveMin[ks].store (waveMin[ks].load() * 0.6f + juce::jlimit (-1.0f, 1.0f, localMin[k]) * 0.4f);
        }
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
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            loadCurveFromState();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OdStartProcessor(); }
