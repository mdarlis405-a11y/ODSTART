#include "PluginProcessor.h"
#include "PluginEditor.h"

OdStartProcessor::OdStartProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };

    pLength = P ("length"); pMode = P ("mode"); pShape = P ("shape"); pMix = P ("mix"); pDepth = P ("depth");
    pBand = P ("band"); pXover = P ("xover"); pListen = P ("listen");

    pTexture = P ("texture"); pSat = P ("sat"); pCrush = P ("crush"); pTexFollow = P ("texfollow");
    pTexAmt = P ("texamt"); pTexMix = P ("texmix"); pSatDrive = P ("satdrive");
    pCrushBits = P ("crushbits"); pCrushRate = P ("crushrate");

    pGran = P ("gran"); pGrFreeze = P ("grfreeze"); pGrDens = P ("grdens"); pGrSize = P ("grsize");
    pGrPitch = P ("grpitch"); pGrOffset = P ("groffset"); pGrSpread = P ("grspread"); pGrWidth = P ("grwidth");
    pGrDir = P ("grdir"); pGrShape = P ("grshape"); pGrQuant = P ("grquant");
    pSatType = P ("sattype"); pSatTone = P ("sattone");
    pRev = P ("rev"); pRevSize = P ("revsize"); pRevDamp = P ("revdamp"); pRevMix = P ("revmix"); pRevFreeze = P ("revfreeze");
    pDly = P ("dly"); pDlyTime = P ("dlytime"); pDlyFb = P ("dlyfb"); pDlyMix = P ("dlymix");
    pGlitch = P ("glitch"); pGlRate = P ("glrate"); pGlProb = P ("glprob"); pGlRep = P ("glrep"); pGlRev = P ("glrev");
    pFlt = P ("flt"); pFltType = P ("flttype"); pFltCut = P ("fltcut"); pFltRes = P ("fltres");
    pTexVol = P ("texvol");

    for (auto& t : curveTable) t.store (1.0f);
    for (int w = 0; w < numTexCurves; ++w)
    {
        for (auto& t : texTable[(size_t) w]) t.store (texCurveDefault (w));
        texNodes[(size_t) w] = texPresetNodes (0, texCurveDefault (w));
    }
    applyPreset (discoShape);
}

juce::AudioProcessorValueTreeState::ParameterLayout OdStartProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    auto F = [&l] (const char* id, const char* name, float lo, float hi, float step, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def));
    };
    auto B = [&l] (const char* id, const char* name, bool def)
    {
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto C = [&l] (const char* id, const char* name, const StringArray& choices, int def)
    {
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def));
    };

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 2 }, "Trigger",
            StringArray { "SYNC", "AUDIO" }, 0));
    C ("length", "Length", StringArray { "1/8", "1/4", "1/2", "1/1" }, 1);
    C ("shape", "Shape", StringArray { "Linear", "Ease In", "Ease Out", "S-Curve", "Punch", "Pump", "Smooth", "Gate",
                                       "Dip", "Bounce", "Step", "Swell", "Pluck", "Stairs", "Wobble", "PA LA DISCO" },
       discoShape);
    F ("mix", "Mix", 0.0f, 1.0f, 0.001f, 1.0f);
    F ("depth", "Depth", 0.0f, 1.0f, 0.001f, 1.0f);
    B ("band", "Band", false);
    B ("listen", "Listen", false);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "xover", 1 }, "Crossover",
            NormalisableRange<float> (40.0f, 400.0f, 1.0f, 0.5f), 150.0f));

    // ---- texturas: general
    B ("texture", "Texturas", false);
    B ("texfollow", "Follow Curve", true);
    F ("texamt", "Intensity", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("texmix", "Texture Mix", 0.0f, 1.0f, 0.001f, 1.0f);
    F ("texvol", "Texture Volume", 0.0f, 1.0f, 0.001f, 0.5f);

    // ---- granular (CAPTURE / RELEASE)
    B ("gran", "Granular", true);
    B ("grfreeze", "Freeze", false);
    C ("grquant", "Quantize", StringArray { "OFF", "TRANS", "GRID" }, 0);
    F ("groffset", "Offset", 0.0f, 1.0f, 0.001f, 0.3f);
    F ("grdens", "Density", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("grsize", "Size", 0.0f, 1.0f, 0.001f, 0.45f);
    F ("grpitch", "Pitch", -24.0f, 24.0f, 1.0f, 0.0f);
    F ("grspread", "Random", 0.0f, 1.0f, 0.001f, 0.3f);
    F ("grwidth", "Width", 0.0f, 1.0f, 0.001f, 0.7f);
    C ("grdir", "Direction", StringArray { "FWD", "REV", "RND" }, 0);
    C ("grshape", "Grain Shape", StringArray { "HANN", "TRI", "PERC" }, 0);

    // ---- saturacion / crush
    B ("sat", "Saturation", true);
    C ("sattype", "Sat Type", StringArray { "SOFT", "HARD", "FOLD" }, 0);
    F ("satdrive", "Sat Drive", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("sattone", "Sat Tone", 0.0f, 1.0f, 0.001f, 1.0f);
    B ("crush", "Crush", false);
    F ("crushbits", "Crush Bits", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("crushrate", "Crush Rate", 0.0f, 1.0f, 0.001f, 0.3f);

    // ---- espacio
    B ("rev", "Reverb", false);
    F ("revsize", "Reverb Size", 0.0f, 1.0f, 0.001f, 0.7f);
    F ("revdamp", "Reverb Damp", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("revmix", "Reverb Mix", 0.0f, 1.0f, 0.001f, 0.4f);
    B ("revfreeze", "Reverb Freeze", false);
    B ("dly", "Delay", false);
    C ("dlytime", "Delay Time", StringArray { "1/16", "1/8", "1/8.", "1/4" }, 1);
    F ("dlyfb", "Feedback", 0.0f, 1.0f, 0.001f, 0.4f);
    F ("dlymix", "Delay Mix", 0.0f, 1.0f, 0.001f, 0.4f);

    // ---- glitch
    B ("glitch", "Glitch", false);
    C ("glrate", "Glitch Rate", StringArray { "1/16", "1/8", "1/4", "1/2" }, 1);
    F ("glprob", "Glitch Chance", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("glrep", "Glitch Repeats", 0.0f, 1.0f, 0.001f, 0.4f);
    F ("glrev", "Glitch Reverse", 0.0f, 1.0f, 0.001f, 0.3f);

    // ---- filtro
    B ("flt", "Filter", false);
    C ("flttype", "Filter Type", StringArray { "LP", "BP", "HP" }, 0);
    F ("fltcut", "Filter Cutoff", 0.0f, 1.0f, 0.001f, 0.6f);
    F ("fltres", "Filter Resonance", 0.0f, 1.0f, 0.001f, 0.3f);
    return l;
}

// ---------------------------------------------------------------- curvas
const OdStartProcessor::Nodes& OdStartProcessor::discoNodes()
{
    // "PA LA DISCO": cae al instante, se queda abajo y sube rapido hacia el 40% del ciclo
    static const Nodes n = { { 0.0f, 1.0f }, { 0.012f, 0.0f }, { 0.14f, 0.0f }, { 0.284f, 0.034f },
                             { 0.39f, 0.485f }, { 0.415f, 1.0f }, { 0.6f, 1.0f }, { 0.757f, 1.0f },
                             { 0.811f, 1.0f }, { 0.897f, 1.0f }, { 1.0f, 1.0f } };
    return n;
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
        case 15: return evalNodes (discoNodes(), x);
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

OdStartProcessor::Nodes OdStartProcessor::sanitise (const Nodes& in)
{
    Nodes n = in;
    if (n.size() < 2) return n;
    std::sort (n.begin(), n.end(), [] (juce::Point<float> a, juce::Point<float> b) { return a.x < b.x; });
    n.front().x = 0.0f;
    n.back().x = 1.0f;
    for (auto& p : n) p.y = juce::jlimit (0.0f, 1.0f, p.y);
    for (size_t i = 1; i + 1 < n.size(); ++i)
        n[i].x = juce::jlimit (n[i - 1].x + 0.005f, 0.995f, n[i].x);
    return n;
}

void OdStartProcessor::applyPreset (int shape)
{
    if (shape == discoShape)
    {
        setCurveNodes (discoNodes(), false);
        return;
    }
    Nodes n;
    for (int k = 0; k <= 16; ++k)
    {
        const float x = (float) k / 16.0f;
        n.push_back ({ x, curveShape (shape, x) });
    }
    setCurveNodes (n, false);
}

static juce::String nodesToString (const OdStartProcessor::Nodes& n)
{
    juce::String s;
    for (auto& p : n)
        s << juce::String (p.x, 4) << ":" << juce::String (p.y, 4) << ";";
    return s;
}

static OdStartProcessor::Nodes nodesFromString (const juce::String& s)
{
    OdStartProcessor::Nodes n;
    if (s.isNotEmpty())
        for (auto& token : juce::StringArray::fromTokens (s, ";", ""))
        {
            auto xy = juce::StringArray::fromTokens (token, ":", "");
            if (xy.size() == 2)
                n.push_back ({ xy[0].getFloatValue(), xy[1].getFloatValue() });
        }
    return n;
}

void OdStartProcessor::setCurveNodes (const Nodes& in, bool custom)
{
    if (in.size() < 2) return;
    const Nodes n = sanitise (in);

    {
        const juce::ScopedLock sl (nodeLock);
        nodes = n;
    }
    for (int i = 0; i < 512; ++i)
        curveTable[(size_t) i].store (evalNodes (n, (float) i / 511.0f));
    customCurve.store (custom);

    apvts.state.setProperty ("curveNodes", nodesToString (n), nullptr);
    apvts.state.setProperty ("curveCustom", custom, nullptr);
}

OdStartProcessor::Nodes OdStartProcessor::getCurveNodes() const
{
    const juce::ScopedLock sl (nodeLock);
    return nodes;
}

OdStartProcessor::Nodes OdStartProcessor::texPresetNodes (int kind, float flat)
{
    switch (kind)
    {
        case 1:  return { { 0.0f, 0.0f }, { 1.0f, 1.0f } };
        case 2:  return { { 0.0f, 1.0f }, { 1.0f, 0.0f } };
        case 3:  return { { 0.0f, 1.0f }, { 0.2f, 1.0f }, { 0.22f, 0.0f }, { 0.5f, 0.0f },
                          { 0.52f, 1.0f }, { 0.7f, 1.0f }, { 0.72f, 0.0f }, { 1.0f, 0.0f } };
        case 4:
        {
            Nodes n;
            for (int k = 0; k <= 8; ++k)
            {
                const float x = (float) k / 8.0f;
                n.push_back ({ x, 0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * x) });
            }
            return n;
        }
        default: return { { 0.0f, flat }, { 1.0f, flat } };
    }
}

void OdStartProcessor::setTexNodes (int which, const Nodes& in)
{
    if (which < 0 || which >= numTexCurves || in.size() < 2) return;
    const Nodes n = sanitise (in);
    {
        const juce::ScopedLock sl (nodeLock);
        texNodes[(size_t) which] = n;
    }
    for (int i = 0; i < 512; ++i)
        texTable[(size_t) which][(size_t) i].store (evalNodes (n, (float) i / 511.0f));
    apvts.state.setProperty ("texNodes" + juce::String (which), nodesToString (n), nullptr);
}

OdStartProcessor::Nodes OdStartProcessor::getTexNodes (int which) const
{
    const juce::ScopedLock sl (nodeLock);
    return texNodes[(size_t) juce::jlimit (0, numTexCurves - 1, which)];
}

void OdStartProcessor::loadCurveFromState()
{
    const auto n = nodesFromString (apvts.state.getProperty ("curveNodes").toString());
    if (n.size() >= 2)
        setCurveNodes (n, (bool) apvts.state.getProperty ("curveCustom", false));
    else
        applyPreset ((int) pShape->load());

    for (int w = 0; w < numTexCurves; ++w)
    {
        auto t = nodesFromString (apvts.state.getProperty ("texNodes" + juce::String (w)).toString());
        if (t.size() < 2) t = texPresetNodes (0, texCurveDefault (w));
        setTexNodes (w, t);
    }
}

// ---------------------------------------------------------------- presets (SAVE / GUARDADOS)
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
// limitador suave de seguridad (solo con las texturas activas): nada pasa de ~0 dBFS
static float safeOut (float x)
{
    const float a = std::abs (x);
    if (a < 0.95f) return x;
    const float y = 0.95f + 0.05f * std::tanh ((a - 0.95f) / 0.05f);
    return x < 0.0f ? -y : y;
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
    const int maxBlock = juce::jmax (samplesPerBlock, 16384);
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
    xover.prepare (spec);
    xover.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    xover.reset();

    engine.prepare (sampleRate);
    reverb.prepare (spec);
    reverb.reset();
    texBuf.setSize (2, maxBlock);
    texBuf.clear();

    runPos = 1.0e12;
    freePos = 0.0;
    envFast = envSlow = 0.0f;
    cooldown = 0;
    gStage1 = gStage2 = 1.0f;
    mixS = pMix->load();
    depthS = pDepth->load();
    bandS = pBand->load() > 0.5f ? 1.0f : 0.0f;
    listenS = 0.0f;
    texGain = 0.0f;
    texAmtS = pTexAmt->load();
    texMixS = pTexMix->load();
    texVolS = pTexVol->load() * 2.0f;
    wasTexOn = false;
    for (auto& w : waveMin) w.store (0.0f);
    for (auto& w : waveMax) w.store (0.0f);
}

void OdStartProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    auto main = getBusBuffer (buffer, true, 0);
    const int numCh = juce::jmin (main.getNumChannels(), 2);
    if (numCh < 1 || numSamples < 1) return;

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

    const float mixT = pMix->load(), depthT = pDepth->load();
    const bool band = pBand->load() > 0.5f;
    const bool listenT = band && pListen->load() > 0.5f;
    if (band) xover.setCutoffFrequency (pXover->load());

    // ---------------- texturas: parametros del bloque
    const bool texOn = pTexture->load() > 0.5f;
    if (texOn && ! wasTexOn) { engine.reset(); reverb.reset(); }
    wasTexOn = texOn;
    const bool texActive = (texOn || texGain > 0.0005f) && numSamples <= texBuf.getNumSamples();
    const bool texFollow = pTexFollow->load() > 0.5f;
    const bool revOn = pRev->load() > 0.5f;

    if (texActive)
    {
        static const float dlyBeats[4]   = { 0.25f, 0.5f, 0.75f, 1.0f };
        static const float sliceBeats[4] = { 0.25f, 0.5f, 1.0f, 2.0f };

        TextureEngine::Params tp;
        tp.gran      = pGran->load() > 0.5f;
        tp.freeze    = pGrFreeze->load() > 0.5f;
        tp.density   = 2.0f * std::pow (30.0f, pGrDens->load());
        tp.sizeSec   = 0.015f * std::pow (33.3f, pGrSize->load());
        tp.pitchSt   = pGrPitch->load();
        tp.offsetSec = 0.02f * std::pow (75.0f, pGrOffset->load());
        tp.spread    = pGrSpread->load();
        tp.width     = pGrWidth->load();
        tp.dir       = (int) pGrDir->load();
        tp.shape     = (int) pGrShape->load();
        tp.quant     = (int) pGrQuant->load();
        tp.gridSamples = samplesPerBeat * 0.25;

        tp.sat     = pSat->load() > 0.5f;
        tp.satType = (int) pSatType->load();
        tp.drive   = 1.0f + pSatDrive->load() * 9.0f;
        tp.tone    = pSatTone->load();

        tp.crush       = pCrush->load() > 0.5f;
        tp.crushLevels = std::pow (2.0f, 12.0f - pCrushBits->load() * 9.0f - 1.0f);
        tp.crushHold   = 1 + (int) (pCrushRate->load() * 15.0f);

        tp.flt     = pFlt->load() > 0.5f;
        tp.fltType = (int) pFltType->load();
        tp.fltCut  = 80.0f * std::pow (200.0f, pFltCut->load());
        tp.fltRes  = pFltRes->load();

        tp.dly        = pDly->load() > 0.5f;
        tp.dlySamples = (float) juce::jmin (samplesPerBeat * (double) dlyBeats[juce::jlimit (0, 3, (int) pDlyTime->load())], 250000.0);
        tp.dlyFb      = pDlyFb->load() * 0.9f;
        tp.dlyMix     = pDlyMix->load();

        const double sliceB = (double) sliceBeats[juce::jlimit (0, 3, (int) pGlRate->load())];
        tp.glitch       = pGlitch->load() > 0.5f;
        tp.sliceSamples = sliceB * samplesPerBeat;
        tp.glProb       = pGlProb->load();
        tp.glRev        = pGlRev->load();
        tp.glReps       = juce::roundToInt (pGlRep->load() * 5.0f);
        engine.setParams (tp);

        if (havePpq && playing)
            engine.syncGlitchPhase (std::fmod (ppq, sliceB) / sliceB);

        texBuf.clear (0, 0, numSamples);
        texBuf.clear (1, 0, numSamples);
    }

    // ---------------- coeficientes de suavizado (audio limpio)
    const float fastRel  = std::exp (-1.0f / (0.003f * (float) sr));
    const float slowCoef = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
    const float aDown1   = 1.0f - std::exp (-1.0f / (0.0020f * (float) sr));
    const float aUp1     = 1.0f - std::exp (-1.0f / (0.0040f * (float) sr));
    const float aStage2  = 1.0f - std::exp (-1.0f / (0.0015f * (float) sr));
    const float aParam   = 1.0f - std::exp (-1.0f / (0.010f * (float) sr));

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

        // parametros suavizados: nada salta de golpe
        mixS    += (mixT - mixS) * aParam;
        depthS  += (depthT - depthS) * aParam;
        bandS   += ((band ? 1.0f : 0.0f) - bandS) * aParam;
        listenS += ((listenT ? 1.0f : 0.0f) - listenS) * aParam;

        // ganancia: dos etapas en cascada (sin clics ni saltos)
        const float gTarget = 1.0f - depthS * (1.0f - cv);
        gStage1 += (gTarget - gStage1) * (gTarget < gStage1 ? aDown1 : aUp1);
        gStage2 += (gStage1 - gStage2) * aStage2;
        const float g = gStage2;

        const bool needXo = band || bandS > 0.0005f;
        float dryA[2] = { 0.0f, 0.0f }, loA[2] = { 0.0f, 0.0f }, hiA[2] = { 0.0f, 0.0f };
        float mono = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            const float dry = main.getSample (c, i);
            dryA[c] = dry;
            mono += dry;
            if (needXo) xover.processSample (c, dry, loA[c], hiA[c]);
        }
        if (numCh == 1) { dryA[1] = dryA[0]; loA[1] = loA[0]; hiA[1] = hiA[0]; }

        for (int c = 0; c < numCh; ++c)
        {
            const float dry = dryA[c];
            const float full = dry * g;
            float body = full;
            if (needXo)
            {
                const float bnd = loA[c] * g + hiA[c];
                body = full + (bnd - full) * bandS;
                body = body * (1.0f - listenS) + (loA[c] * g) * listenS;
            }
            main.setSample (c, i, dry + (body - dry) * mixS);
        }

        if (texActive && listenS < 0.5f)
        {
            const float t0 = [&] { const auto& T = texTable[0]; return T[(size_t) i0].load (std::memory_order_relaxed) * (1.0f - fr) + T[(size_t) i0 + 1].load (std::memory_order_relaxed) * fr; }();
            const float t1 = [&] { const auto& T = texTable[1]; return T[(size_t) i0].load (std::memory_order_relaxed) * (1.0f - fr) + T[(size_t) i0 + 1].load (std::memory_order_relaxed) * fr; }();
            const float t2 = [&] { const auto& T = texTable[2]; return T[(size_t) i0].load (std::memory_order_relaxed) * (1.0f - fr) + T[(size_t) i0 + 1].load (std::memory_order_relaxed) * fr; }();

            const float wgt = (texFollow ? (1.0f - g) : 1.0f) * t0;
            const float srcL = needXo ? (bandS > 0.5f ? loA[0] : dryA[0]) : dryA[0];
            const float srcR = needXo ? (bandS > 0.5f ? loA[1] : dryA[1]) : dryA[1];
            float tl = 0.0f, tr = 0.0f;
            engine.process (srcL, srcR, wgt, (t2 - 0.5f) * 24.0f, (t1 - 0.5f) * 6.0f, tl, tr);
            texBuf.setSample (0, i, tl);
            texBuf.setSample (1, i, tr);
        }

        const float m = mono / (float) juce::jmax (1, numCh);
        keyBuf[(size_t) ki] = m;
        ki = (ki + 1) & (keyBufSize - 1);

        const int wb = juce::jlimit (0, waveBinsCount - 1, (int) (phase * (float) (waveBinsCount - 1)));
        localMax[wb] = juce::jmax (localMax[wb], m);
        localMin[wb] = juce::jmin (localMin[wb], m);
    }

    // ---------------- reverb + mezcla de la textura
    if (texActive)
    {
        if (revOn)
        {
            juce::dsp::Reverb::Parameters rp;
            rp.roomSize   = pRevSize->load();
            rp.damping    = pRevDamp->load();
            rp.wetLevel   = pRevMix->load();
            rp.dryLevel   = 1.0f - pRevMix->load();
            rp.width      = 1.0f;
            rp.freezeMode = pRevFreeze->load() > 0.5f ? 1.0f : 0.0f;
            reverb.setParameters (rp);

            juce::dsp::AudioBlock<float> blk (texBuf);
            auto sub = blk.getSubBlock (0, (size_t) numSamples);
            juce::dsp::ProcessContextReplacing<float> ctx (sub);
            reverb.process (ctx);
        }

        const float amtT = pTexAmt->load(), tmixT = pTexMix->load(), volT = pTexVol->load() * 2.0f;
        const float* tL = texBuf.getReadPointer (0);
        const float* tR = texBuf.getReadPointer (1);
        for (int i = 0; i < numSamples; ++i)
        {
            texGain  += ((texOn ? 1.0f : 0.0f) - texGain) * aParam;
            texAmtS  += (amtT - texAmtS) * aParam;
            texMixS  += (tmixT - texMixS) * aParam;
            texVolS  += (volT - texVolS) * aParam;
            const float amt = texGain * texAmtS * 1.6f * texMixS * texVolS * mixS;
            for (int c = 0; c < numCh; ++c)
                main.setSample (c, i, safeOut (main.getSample (c, i) + (c == 0 ? tL[i] : tR[i]) * amt));
        }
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
