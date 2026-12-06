#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // o = posicion de los 4 circulos (x,y en -1..1): GRAIN, SPACE, SHINE, GRIT. En el centro no hay efecto.
    // Ningun preset cambia la nota: solo color (tono/aire), saturacion, reverb, eco, filtros, gate y granos.
    struct TexPreset
    {
        const char* name;
        float o[8];
        float gran, gate;
        int gateRate;        // 0 1/4, 1 1/8, 2 1/16
        float spread, fb;
        float revMix, dlyFb;
        int satType, glitch, quant, reverse;
        float tone, air;     // -1 oscuro .. +1 brillante; aire = brillo extra
        int fxOnly;
        float sweep = 0.0f, pan = 0.0f, widen = 0.0f;
        int frz = 0;
    };

    const TexPreset texPresets[] = {
        // name            GRAIN(size,dens)  SPACE(room,bright) SHINE(time,air/frag) GRIT(LP/HP,drive/crush)  gran gate rate spr  fb   rev  dly sat gl q r   tone  air  fx
        { "Ay Muchacha",  { .50f, .20f, -.20f, .30f, .00f, .00f, -.65f, 0.10f }, .90f, .00f, 1, .30f, .25f, .70f, .40f, 0, 0, 0, 0, -.25f, .00f, 0, 0.40f, 0.00f, 0.60f },
        { "Volao",        { .00f, .00f, .95f, -.20f, .30f, .30f, .00f, 0.00f }, 1.00f, 0.55f, 1, .30f, .20f, 1.0f, .35f, 0, 0, 0, 0, 0.35f, 0.50f, 0, 0.00f, 0.60f, 0.80f },
        { "Frisao",       { -.60f, .60f, .20f, .50f, -.30f, -.90f, .40f, 0.20f }, .80f, .00f, 1, .50f, .30f, .60f, .45f, 0, 0, 0, 0,  .30f, .35f, 1, 0.00f, 0.60f, 0.60f, 1 },
        { "Concho",       { -.30f, .50f, .00f, .00f, .00f, .00f, .00f, 0.85f }, 1.0f, 1.0f, 2, .25f, .20f, .30f, .30f, 1, 0, 2, 0,  .10f, .00f, 0, 0.00f, 0.00f, 0.20f },
        { "Cielo",        { .20f, .60f, .70f, .95f, .50f, .98f, .90f, 0.00f }, .50f, .00f, 1, .35f, .30f, 1.0f, .35f, 0, 0, 0, 0,  .95f, 1.0f, 1, 0.00f, 0.00f, 0.95f },
        { "En la cola",   { .00f, .00f, .30f, .00f, .90f, -.40f, -.30f, 0.00f }, 0.10f, .00f, 1, .30f, .35f, 0.40f, 0.90f, 0, 0, 0, 0, -0.10f, .00f, 1, 0.50f, 0.40f, 0.50f },
        { "Mangu",        { .60f, -.40f, .00f, .30f, .00f, .00f, .20f, 0.45f }, 0.90f, 0.80f, 0, .35f, .30f, 0.20f, .40f, 1, 0, 0, 1, -0.10f, .00f, 0, 0.00f, 0.50f, 0.30f, 1 },
        { "Hielo",        { -.90f, .90f, .30f, .95f, .10f, .90f, .80f, 0.10f }, .90f, .00f, 1, .40f, .25f, .90f, .30f, 0, 0, 0, 0,  .90f, 1.0f, 0, 0.00f, 0.30f, 0.80f },
        { "Aire de qué",  { -.20f, .80f, .50f, .70f, -.10f, .90f, .20f, 0.15f }, 0.30f, 0.00f, 1, .30f, .20f, 1.00f, .40f, 0, 0, 0, 0, 0.70f, 0.90f, 1, 0.00f, 0.50f, 0.70f },
        { "Maniatic",     { -.80f, .90f, .10f, .10f, .40f, -.50f, .50f, 0.50f }, 1.0f, .50f, 2, .60f, .45f, .30f, .30f, 1, 1, 0, 0,  .10f, .00f, 0, 0.80f, 0.00f, 0.10f, 1 },
        { "Dembow Fuego", { .00f, .00f, .20f, .20f, .50f, -.30f, .60f, 0.30f }, .60f, .95f, 0, .25f, .20f, .30f, .45f, 0, 0, 0, 0,  .20f, .05f, 0, 0.00f, 0.70f, 0.20f },
        { "Perreo Lento", { .70f, -.70f, .60f, -.50f, .70f, -.20f, -.85f, 0.20f }, 0.50f, 0.60f, 0, .30f, .30f, 0.40f, .50f, 0, 0, 0, 0, -0.50f, .00f, 0, 0.70f, 0.00f, 0.50f },
        { "Tiguere",      { .00f, .00f, -.50f, .50f, .00f, .00f, .75f, 0.55f }, .00f, .00f, 1, .30f, .20f, .50f, .35f, 1, 0, 0, 0,  .40f, .20f, 0, 0.00f, 0.00f, 0.50f },
        { "Malecon",      { -.20f, .30f, .55f, .40f, -.20f, -.90f, .20f, 0.00f }, .60f, .00f, 1, .30f, .30f, .85f, .30f, 0, 0, 0, 0,  .20f, .30f, 1, 0.30f, 0.50f, 0.70f },
        { "Colmado",      { .00f, .30f, -.60f, .00f, .00f, .00f, -.40f, -0.30f }, 0.40f, 0.60f, 2, .30f, .20f, 0.20f, .35f, 1, 0, 0, 0, -0.55f, .00f, 0, 0.40f, 0.50f, 0.10f },
        { "Guagua",       { -.40f, .50f, .00f, .00f, -.80f, -.20f, .20f, 0.20f }, .70f, .90f, 2, .45f, .25f, .30f, .60f, 0, 0, 2, 0,  .30f, .10f, 0, 0.00f, 0.80f, 0.30f, 1 },
        { "Jevi",         { .00f, .00f, .00f, .00f, .00f, .00f, -.55f, 0.95f }, .00f, .00f, 1, .30f, .20f, .40f, .25f, 2, 0, 0, 0, -.30f, .00f, 0, 0.50f, 0.00f, 0.10f },
        { "Vaina Loca",   { -.90f, .90f, .50f, .00f, -.60f, -.80f, .60f, 0.10f }, 1.0f, .75f, 1, .70f, .45f, .55f, .50f, 0, 1, 0, 1,  .10f, .00f, 1, 0.60f, 0.50f, 0.70f, 1 },
        { "Bellaqueo",    { -.50f, .40f, .00f, .30f, -.30f, -.50f, .30f, 0.35f }, .70f, .70f, 1, .35f, .25f, .30f, .45f, 0, 0, 0, 0,  .30f, .20f, 0, 0.40f, 0.40f, 0.50f },
        { "Madruga",      { .80f, -.80f, .95f, -.90f, .00f, .00f, -1.0f, 0.00f }, 0.90f, .00f, 1, .30f, .35f, 1.00f, .55f, 0, 0, 0, 0, -0.95f, .00f, 1, 0.90f, 0.00f, 0.80f },
        { "Trap Casa",    { -.90f, .90f, .00f, .00f, .00f, .00f, .80f, 0.50f }, 1.0f, 1.0f, 2, .20f, .15f, .30f, .35f, 1, 0, 2, 0,  .50f, .10f, 0, 0.00f, 0.00f, 0.10f },
        { "Drill Calle",  { -.50f, .60f, .20f, -.30f, .00f, .00f, -.30f, 0.10f }, 1.00f, .55f, 1, 0.80f, .35f, 0.20f, .35f, 0, 1, 0, 1, 0.35f, 0.40f, 0, 0.40f, 0.00f, 0.10f, 1 },
        { "Neon Miami",   { .30f, .50f, .70f, .70f, .50f, .40f, .00f, 0.40f }, .60f, .85f, 1, .30f, .25f, .85f, .55f, 0, 0, 0, 0,  .60f, .60f, 1, 0.00f, 0.60f, 0.90f, 1 },
        { "Lluvia Slow",  { -.80f, -.60f, .80f, .00f, .60f, -.10f, -.20f, 0.00f }, 0.20f, .00f, 1, .35f, .30f, 0.70f, 0.85f, 0, 0, 0, 0, -0.60f, .30f, 1, 0.50f, 0.00f, 0.90f },
    };
}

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
    pScon = P ("scon"); pGranAmt = P ("granamt"); pDeep = P ("deepfx"); pReverse = P ("reverse"); pTuning = P ("tuning");
    pShimmer = P ("shimmer"); pGrFb = P ("grfb");
    pTone = P ("tone"); pAir = P ("air"); pLowCut = P ("lowcut");
    pGenMode = P ("genmode"); pGenLvl = P ("genlvl"); pGate = P ("gate"); pGateRate = P ("gaterate");
    for (int k = 0; k < 4; ++k) { pO[(size_t) k * 2] = P ((juce::String ("o") + juce::String (k + 1) + "x").toRawUTF8()); pO[(size_t) k * 2 + 1] = P ((juce::String ("o") + juce::String (k + 1) + "y").toRawUTF8()); }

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

    B ("scon", "Sidechain On", true);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 2 }, "Trigger",
            StringArray { "SYNC", "AUDIO", "MIDI" }, 0));
    C ("length", "Length", StringArray { "1/8", "1/4", "1/2", "1/1" }, 1);
    C ("shape", "Shape", StringArray { "Linear", "Ease In", "Ease Out", "S-Curve", "Punch", "Pump", "Smooth", "Gate",
                                       "Dip", "Bounce", "Step", "Swell", "Pluck", "Stairs", "Wobble", "PA LA DISCO",
                                       "Soft Rise", "Late S", "Hard S", "Rise Hold", "Bump", "Drop", "Dip U", "Slow Peak",
                                       "Ease", "Soft S2", "Steep S", "Plateau", "Pulse", "Fall", "Duck Back", "Wave Rise" },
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
    F ("texamt", "Intensity", 0.0f, 1.0f, 0.001f, 0.7f);
    F ("texmix", "Texture Mix", 0.0f, 1.0f, 0.001f, 1.0f);
    F ("texvol", "Texture Volume", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("granamt", "Granulator", 0.0f, 1.0f, 0.001f, 1.0f);
    F ("deepfx", "Deep FX", 0.0f, 1.0f, 0.001f, 0.55f);
    B ("reverse", "Reverse", false);
    B ("fxonly", "FX Only", false);
    C ("tuning", "Tuning", StringArray { "OCT", "5TH", "MAJ", "MIN" }, 1);
    F ("shimmer", "Shimmer", 0.0f, 1.0f, 0.001f, 0.35f);
    F ("grfb", "Grain Feedback", 0.0f, 1.0f, 0.001f, 0.25f);
    for (int k = 0; k < 4; ++k)
        for (int a = 0; a < 2; ++a)
        {
            const juce::String id = juce::String ("o") + juce::String (k + 1) + (a == 0 ? "x" : "y");
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, "Orb " + id,
                    NormalisableRange<float> (0.0f, 1.0f, 0.001f), (texPresets[0].o[k * 2 + a] + 1.0f) * 0.5f));
        }
    F ("tone", "Tone", -1.0f, 1.0f, 0.001f, 0.0f);
    F ("air", "Air", 0.0f, 1.0f, 0.001f, 0.0f);
    C ("lowcut", "Low Cut", StringArray { "OFF", "100", "180", "300" }, 2);
    B ("drift", "Drift", false);
    B ("frz", "Freeze", false);
    C ("frzrate", "Freeze Length", StringArray { "1/2 bar", "1 bar", "2 bars" }, 1);
    F ("sweep", "Filter Sweep", 0.0f, 1.0f, 0.001f, 0.0f);
    F ("autopan", "Auto Pan", 0.0f, 1.0f, 0.001f, 0.0f);
    F ("widen", "Widen", 0.0f, 1.0f, 0.001f, 0.0f);
    C ("genmode", "Generator", StringArray { "OFF", "PAD", "AIR", "BELLS" }, 1);
    F ("genlvl", "Generator Level", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("gate", "Gate", 0.0f, 1.0f, 0.001f, 0.0f);
    C ("gaterate", "Gate Rate", StringArray { "1/4", "1/8", "1/16" }, 1);
    {
        StringArray names;
        for (int i = 0; i < numTexPresets(); ++i) names.add (texPresetName (i));
        C ("texpreset", "Texture Preset", names, 0);
    }

    // ---- granular (CAPTURE / RELEASE)
    B ("gran", "Granular", true);
    B ("grfreeze", "Freeze", false);
    C ("grquant", "Quantize", StringArray { "OFF", "TRANS", "GRID" }, 0);
    F ("groffset", "Offset", 0.0f, 1.0f, 0.001f, 0.35f);
    F ("grdens", "Density", 0.0f, 1.0f, 0.001f, 0.55f);
    F ("grsize", "Size", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("grpitch", "Pitch", -24.0f, 24.0f, 1.0f, 0.0f);
    F ("grspread", "Random", 0.0f, 1.0f, 0.001f, 0.3f);
    F ("grwidth", "Width", 0.0f, 1.0f, 0.001f, 0.9f);
    C ("grdir", "Direction", StringArray { "FWD", "REV", "RND" }, 0);
    C ("grshape", "Grain Shape", StringArray { "HANN", "TRI", "PERC" }, 0);

    // ---- saturacion / crush
    B ("sat", "Saturation", true);
    C ("sattype", "Sat Type", StringArray { "SOFT", "HARD", "FOLD" }, 0);
    F ("satdrive", "Sat Drive", 0.0f, 1.0f, 0.001f, 0.25f);
    F ("sattone", "Sat Tone", 0.0f, 1.0f, 0.001f, 0.8f);
    B ("crush", "Crush", false);
    F ("crushbits", "Crush Bits", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("crushrate", "Crush Rate", 0.0f, 1.0f, 0.001f, 0.3f);

    // ---- espacio
    B ("rev", "Reverb", true);
    F ("revsize", "Reverb Size", 0.0f, 1.0f, 0.001f, 0.75f);
    F ("revdamp", "Reverb Damp", 0.0f, 1.0f, 0.001f, 0.45f);
    F ("revmix", "Reverb Mix", 0.0f, 1.0f, 0.001f, 0.7f);
    B ("revfreeze", "Reverb Freeze", false);
    B ("dly", "Delay", true);
    C ("dlytime", "Delay Time", StringArray { "1/16", "1/8", "1/8.", "1/4" }, 1);
    F ("dlyfb", "Feedback", 0.0f, 1.0f, 0.001f, 0.35f);
    F ("dlymix", "Delay Mix", 0.0f, 1.0f, 0.001f, 0.25f);

    // ---- glitch
    B ("glitch", "Glitch", false);
    C ("glrate", "Glitch Rate", StringArray { "1/16", "1/8", "1/4", "1/2" }, 1);
    F ("glprob", "Glitch Chance", 0.0f, 1.0f, 0.001f, 0.5f);
    F ("glrep", "Glitch Repeats", 0.0f, 1.0f, 0.001f, 0.4f);
    F ("glrev", "Glitch Reverse", 0.0f, 1.0f, 0.001f, 0.3f);

    // ---- filtro
    B ("flt", "Filter", true);
    C ("flttype", "Filter Type", StringArray { "LP", "BP", "HP" }, 0);
    F ("fltcut", "Filter Cutoff", 0.0f, 1.0f, 0.001f, 1.0f);
    F ("fltres", "Filter Resonance", 0.0f, 1.0f, 0.001f, 0.2f);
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
        // ---- banco 2: formas estilo Kickstart (y=1 sin bajada de volumen, y=0 volumen al minimo)
        case 16: return std::pow (x, 0.55f);
        case 17: return smooth (juce::jlimit (0.0f, 1.0f, (x - 0.10f) / 0.70f));
        case 18: return smooth (juce::jlimit (0.0f, 1.0f, (x - 0.22f) / 0.38f));
        case 19: return smooth (juce::jlimit (0.0f, 1.0f, x / 0.55f));
        case 20: return 0.12f + 0.88f * std::pow (std::max (0.0f, std::sin (juce::MathConstants<float>::pi * x)), 1.5f);
        case 21: return 1.0f - smooth (juce::jlimit (0.0f, 1.0f, x / 0.30f));
        case 22: return 1.0f - std::pow (std::max (0.0f, std::sin (juce::MathConstants<float>::pi * x)), 0.8f);
        case 23: return x * x * x * x;
        case 24: return std::pow (smooth (x), 0.8f);
        case 25: return std::pow (smooth (juce::jlimit (0.0f, 1.0f, (x - 0.05f) / 0.9f)), 1.3f);
        case 26: return smooth (juce::jlimit (0.0f, 1.0f, (x - 0.35f) / 0.15f));
        case 27: return smooth (juce::jlimit (0.0f, 1.0f, x / 0.25f));
        case 28: { const float d = (x - 0.5f) / 0.12f; return 0.10f + 0.90f * std::exp (-d * d); }
        case 29: return 1.0f - std::pow (x, 0.8f);
        case 30: { const float d = (x - 0.30f) / 0.15f; return 1.0f - 0.9f * std::exp (-d * d); }
        case 31: return juce::jlimit (0.0f, 1.0f, smooth (x) + 0.12f * std::sin (3.0f * juce::MathConstants<float>::pi * x) * (1.0f - x));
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

// ---------------------------------------------------------------- sonidos de textura
int OdStartProcessor::numTexPresets() { return (int) (sizeof (texPresets) / sizeof (texPresets[0])); }
juce::String OdStartProcessor::texPresetName (int i) { return juce::String::fromUTF8 (texPresets[juce::jlimit (0, numTexPresets() - 1, i)].name); }

void OdStartProcessor::randomizeTexture()
{
    juce::Random rng (juce::Time::currentTimeMillis());
    auto set = [this] (const juce::String& id, float v)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    auto rf = [&] (float a, float b) { return a + (b - a) * rng.nextFloat(); };
    for (int k = 0; k < 4; ++k)
    {
        const float ang = rf (0.0f, 6.2831853f);
        const float rad = rng.nextFloat() < 0.18f ? rf (0.0f, 0.15f) : rf (0.45f, 0.95f);
        set (juce::String ("o") + juce::String (k + 1) + "x", (std::cos (ang) * rad + 1.0f) * 0.5f);
        set (juce::String ("o") + juce::String (k + 1) + "y", (std::sin (ang) * rad + 1.0f) * 0.5f);
    }
    const float tone = rf (-0.9f, 0.9f);
    set ("tone", tone);
    set ("air", tone > 0.0f ? rf (0.2f, 0.95f) : rf (0.0f, 0.2f));
    const float gates[4] = { 0.0f, 0.0f, 0.6f, 1.0f };
    set ("gate", gates[rng.nextInt (4)]);
    set ("gaterate", (float) rng.nextInt (3));
    set ("glitch", rng.nextFloat() < 0.3f ? 1.0f : 0.0f);
    set ("reverse", rng.nextFloat() < 0.25f ? 1.0f : 0.0f);
    set ("sattype", (float) rng.nextInt (3));
    set ("revmix", rf (0.4f, 1.0f));
    set ("dlyfb", rf (0.2f, 0.7f));
    set ("grspread", rf (0.1f, 0.7f));
    set ("grfb", rf (0.1f, 0.5f));
    set ("grquant", rng.nextFloat() < 0.3f ? 2.0f : 0.0f);
    set ("granamt", rf (0.6f, 1.0f));
    set ("sweep", rng.nextFloat() < 0.35f ? rf (0.3f, 0.9f) : 0.0f);
    set ("autopan", rng.nextFloat() < 0.25f ? rf (0.3f, 0.8f) : 0.0f);
    set ("widen", rng.nextFloat() < 0.4f ? rf (0.3f, 0.8f) : 0.0f);
    set ("frz", rng.nextFloat() < 0.35f ? 1.0f : 0.0f);
    set ("frzrate", (float) rng.nextInt (3));
}

void OdStartProcessor::applyTexPreset (int idx)
{
    const auto& t = texPresets[juce::jlimit (0, numTexPresets() - 1, idx)];
    auto set = [this] (const char* id, float v)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    set ("texpreset", (float) idx);
    static const char* ids[8] = { "o1x", "o1y", "o2x", "o2y", "o3x", "o3y", "o4x", "o4y" };
    for (int i = 0; i < 8; ++i) set (ids[i], (t.o[i] + 1.0f) * 0.5f);
    set ("granamt", t.gran); set ("gate", t.gate); set ("gaterate", (float) t.gateRate);
    set ("grspread", t.spread); set ("grfb", t.fb); set ("revmix", t.revMix); set ("dlyfb", t.dlyFb);
    set ("sattype", (float) t.satType); set ("glitch", (float) t.glitch); set ("grquant", (float) t.quant);
    set ("reverse", (float) t.reverse); set ("fxonly", (float) t.fxOnly);
    set ("tone", t.tone); set ("air", t.air);
    set ("frz", (float) t.frz); set ("sweep", t.sweep); set ("autopan", t.pan); set ("widen", t.widen);
    set ("genmode", 0); set ("grpitch", 0); set ("groffset", 0.25f);
    set ("grdir", 0); set ("grshape", 0); set ("grfreeze", 0); set ("grwidth", 0.9f);
}

// ---------------------------------------------------------------- presets (SAVE / GUARDADOS)
juce::File OdStartProcessor::presetsDir (int kind)
{
    {
        const auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
        const auto oldDir = base.getChildFile ("ODSTART"), newDir = base.getChildFile ("FRISAO");
        if (oldDir.isDirectory() && ! newDir.exists())
            oldDir.copyDirectoryTo (newDir);      // conserva lo guardado con el nombre anterior
    }
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("FRISAO").getChildFile (kind == 0 ? "Presets" : "Textures");
    d.createDirectory();
    return d;
}

bool OdStartProcessor::isSideId (const juce::String& id)
{
    return id == "scon" || id == "mode" || id == "length" || id == "shape" || id == "mix" || id == "depth"
        || id == "band" || id == "xover" || id == "listen";
}

void OdStartProcessor::savePreset (const juce::String& name, int kind)
{
    const auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty()) return;

    const auto st = apvts.copyState();
    juce::ValueTree out (st.getType());
    for (auto c : st)
        if (c.hasType ("PARAM") && isSideId (c["id"].toString()) == (kind == 0))
            out.appendChild (c.createCopy(), nullptr);

    if (kind == 0)
    {
        out.setProperty ("curveNodes", st.getProperty ("curveNodes"), nullptr);
        out.setProperty ("curveCustom", st.getProperty ("curveCustom"), nullptr);
    }
    else
        for (int w = 0; w < numTexCurves; ++w)
            out.setProperty ("texNodes" + juce::String (w), st.getProperty ("texNodes" + juce::String (w)), nullptr);

    if (auto xml = out.createXml())
        xml->writeTo (presetsDir (kind).getChildFile (safe + (kind == 0 ? ".odpreset" : ".odtex")));
}

juce::Array<juce::File> OdStartProcessor::getPresetFiles (int kind) const
{
    auto files = presetsDir (kind).findChildFiles (juce::File::findFiles, false, kind == 0 ? "*.odpreset" : "*.odtex");
    std::sort (files.begin(), files.end(),
               [] (const juce::File& a, const juce::File& b) { return a.getFileName() < b.getFileName(); });
    return files;
}

bool OdStartProcessor::loadPresetFile (const juce::File& f, int kind)
{
    auto xml = juce::parseXML (f);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    const auto vt = juce::ValueTree::fromXml (*xml);
    for (auto c : vt)
    {
        if (! c.hasType ("PARAM")) continue;
        const auto id = c["id"].toString();
        if (isSideId (id) != (kind == 0)) continue;     // cada preset solo toca lo suyo
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) c["value"]));
    }

    if (kind == 0)
    {
        const auto n = nodesFromString (vt.getProperty ("curveNodes").toString());
        if (n.size() >= 2) setCurveNodes (n, (bool) vt.getProperty ("curveCustom", false));
        else applyPreset ((int) pShape->load());
    }
    else
    {
        for (int w = 0; w < numTexCurves; ++w)
        {
            auto t = nodesFromString (vt.getProperty ("texNodes" + juce::String (w)).toString());
            if (t.size() < 2) t = texPresetNodes (0, texCurveDefault (w));
            setTexNodes (w, t);
        }
    }
    return true;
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
    const int maxBlock = juce::jmax (samplesPerBlock, 16384);
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
    xover.prepare (spec);
    xover.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    xover.reset();

    engine.prepare (sampleRate);
    space.prepare (sampleRate);
    lookAhead = (int) std::ceil (0.002 * sampleRate);
    limiter.prepare (sampleRate, lookAhead);
    setLatencySamples (lookAhead);
    dryS = 1.0f; pTexS = pInS = 0.0f; levG = 1.0f; shLvlS = 0.0f;
    texBuf.setSize (2, maxBlock);
    texBuf.clear();

    runPos = 1.0e12;
    freePos = 0.0;
    envFast = envSlow = 0.0f;
    cooldown = 0;
    gStage1 = gStage2 = 1.0f;
    sconS = pScon->load() > 0.5f ? 1.0f : 0.0f;
    mixS = pMix->load();
    depthS = pDepth->load();
    bandS = pBand->load() > 0.5f ? 1.0f : 0.0f;
    listenS = 0.0f;
    texGain = 0.0f;
    texAmtS = pTexAmt->load();
    texMixS = pTexMix->load();
    texVolS = pTexVol->load() * 2.0f;
    revLvlS = sendS = 0.0f;
    wasTexOn = false;
    for (auto& w : waveMin) w.store (0.0f);
    for (auto& w : waveMax) w.store (0.0f);
}

void OdStartProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // notas MIDI que disparan la curva (modo MIDI)
    numMidiHits = 0;
    for (const auto meta : midi)
        if (meta.getMessage().isNoteOn() && numMidiHits < (int) midiHits.size())
            midiHits[(size_t) numMidiHits++] = meta.samplePosition;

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
    if (texOn && ! wasTexOn) { engine.reset(); space.reset(); }
    wasTexOn = texOn;
    const bool texActive = (texOn || texGain > 0.0005f) && numSamples <= texBuf.getNumSamples();
    const bool sconT = pScon->load() > 0.5f;
    float revLvlT = 0.0f, sendT = 0.0f, shLvlT = 0.0f;

    if (texActive)
    {
        static const float dlyBeats[4]   = { 0.25f, 0.5f, 0.75f, 1.0f };
        static const float sliceBeats[4] = { 0.25f, 0.5f, 1.0f, 2.0f };
        static const float gateBeats[3]  = { 1.0f, 0.5f, 0.25f };

        // cada circulo: el centro es "sin efecto"; cuanto mas lejos del centro, mas efecto
        auto orbVals = [this] (int k, float& x, float& y, float& a)
        {
            x = pO[(size_t) k * 2]->load() * 2.0f - 1.0f;
            y = pO[(size_t) k * 2 + 1]->load() * 2.0f - 1.0f;
            if (driftS > 0.001f)        // deriva lenta: los circulos se mueven solos alrededor de su posicion
            {
                static const float rx[4] = { 0.071f, 0.053f, 0.089f, 0.043f }, ry[4] = { 0.047f, 0.079f, 0.059f, 0.097f };
                x += driftS * 0.38f * (float) std::sin (driftPh * rx[k] * 6.2831853 + k * 1.7);
                y += driftS * 0.38f * (float) std::cos (driftPh * ry[k] * 6.2831853 + k * 0.9);
            }
            float r = std::sqrt (x * x + y * y);
            if (r > 1.0f) { x /= r; y /= r; r = 1.0f; }
            a = std::pow (r, 0.7f);
        };
        driftS = 0.0f;
        driftPh += (double) numSamples / sr;
        float x1, y1, a1, x2, y2, a2, x3, y3, a3, x4, y4, a4;
        orbVals (0, x1, y1, a1); orbVals (1, x2, y2, a2); orbVals (2, x3, y3, a3); orbVals (3, x4, y4, a4);

        const bool fxOnlyP = apvts.getRawParameterValue ("fxonly")->load() > 0.5f;
        TextureEngine::Params tp;
        tp.fxOnly = fxOnlyP;
        // GRAIN: x = tamano del grano, y = densidad, distancia = cantidad (siempre a la altura original)
        tp.granLevel = pGranAmt->load() * (a1 * 1.8f + (fxOnlyP ? 0.5f * a4 : 0.0f));
        tp.sizeSec   = 0.02f * std::pow (25.0f, (x1 + 1.0f) * 0.5f);
        tp.density   = 8.0f * std::pow (9.0f, (y1 + 1.0f) * 0.5f);
        tp.pitchSt   = 0.0f;
        tp.offsetSec = 0.02f * std::pow (75.0f, pGrOffset->load());
        tp.spread    = pGrSpread->load();
        tp.width     = pGrWidth->load();
        tp.grFb      = pGrFb->load() * 0.7f;
        tp.tuning    = 1;
        tp.dir       = pReverse->load() > 0.5f ? 1 : (int) pGrDir->load();
        tp.shape     = (int) pGrShape->load();
        tp.quant     = (int) pGrQuant->load();
        // freeze parcial: la melodia se captura media frase y se mantiene la otra media (granos, glitch y delay trabajan sobre el trozo congelado)
        bool frzOn = false;
        if (apvts.getRawParameterValue ("frz")->load() > 0.5f)
        {
            static const double frzBeats[3] = { 2.0, 4.0, 8.0 };
            const double per = frzBeats[juce::jlimit (0, 2, (int) apvts.getRawParameterValue ("frzrate")->load())];
            const double pb = (havePpq && playing) ? ppq : freeBeat;
            frzOn = std::fmod (std::max (0.0, pb), per) / per >= 0.5;
        }
        freeBeat += (double) numSamples / juce::jmax (1.0, samplesPerBeat);
        tp.freeze    = pGrFreeze->load() > 0.5f || frzOn;
        tp.gridSamples = samplesPerBeat * 0.25;

        tp.genMode  = 0;
        tp.genLevel = 0.0f;
        const double gb = (double) gateBeats[juce::jlimit (0, 2, (int) pGateRate->load())];
        tp.gateDepth   = pGate->load();
        tp.gateSamples = gb * samplesPerBeat;

        const double sliceB = (double) sliceBeats[juce::jlimit (0, 3, (int) pGlRate->load())];
        tp.glitch       = pGlitch->load() > 0.5f;
        tp.sliceSamples = sliceB * samplesPerBeat;
        tp.glProb       = pGlProb->load();
        tp.glRev        = pGlRev->load();
        tp.glReps       = juce::roundToInt (pGlRep->load() * 5.0f);

        // GRIT: x<0 filtro paso bajo, x>0 paso alto; y>0 saturacion limpia, y<0 chorus
        tp.satType = (int) pSatType->load();
        tp.drive   = a4 * std::max (0.0f, y4) * 1.4f;
        tp.chorus  = 0.0f;
        tp.crush   = a4 * std::max (0.0f, -y4);
        tp.lpHz    = 16000.0f * std::pow (380.0f / 16000.0f, a4 * std::max (0.0f, -x4));
        tp.hpHz    = 20.0f * std::pow (2400.0f / 20.0f, a4 * std::max (0.0f, x4));

        // color: tono (oscuro<->brillante) y aire, sin tocar la nota; corte de graves elegible
        static const float lowCuts[4] = { 0.0f, 100.0f, 180.0f, 300.0f };
        tp.tone     = pTone->load();
        tp.lowCutHz = lowCuts[juce::jlimit (0, 3, (int) pLowCut->load())];

        // SHINE: x = tiempo / tamano de los fragmentos; abajo = eco + fragmentos de la melodia, arriba = aire brillante
        const float up = std::max (0.0f, y3), dn = std::max (0.0f, -y3);
        static const float fragBeats[4] = { 0.125f, 0.25f, 0.375f, 0.5f };
        const int xi = juce::jlimit (0, 3, (int) ((x3 + 1.0f) * 2.0f));
        tp.air        = juce::jlimit (0.0f, 1.0f, pAir->load() + a3 * up * 1.3f);
        tp.dlyMix     = a3 * (0.4f + 0.7f * dn) * (1.0f - 0.7f * up) * 1.1f;
        static const float dlyBeats6[6] = { 0.125f, 0.1875f, 0.25f, 0.375f, 0.5f, 0.75f };
        tp.dlySamples = (float) juce::jmin (samplesPerBeat * (double) dlyBeats6[juce::jlimit (0, 5, (int) ((x3 + 1.0f) * 3.0f))], 250000.0);
        tp.sweep      = juce::jlimit (0.0f, 1.0f, apvts.getRawParameterValue ("sweep")->load() + a4 * std::max (0.0f, -x4) * 0.5f);
        tp.pan        = apvts.getRawParameterValue ("autopan")->load();
        tp.widen      = juce::jlimit (0.0f, 1.0f, apvts.getRawParameterValue ("widen")->load() + 0.5f * a3 * up + 0.3f * a2);
        tp.dlyFb      = pDlyFb->load() * 0.75f;
        tp.fragGrid   = samplesPerBeat * (double) fragBeats[xi] * 0.5;
        tp.fragSizeSec = (float) juce::jlimit (0.03, 0.2, (double) tp.fragGrid / sr * 1.3);
        tp.fragLevel  = a3 * (0.3f + 1.0f * dn) + (fxOnlyP ? 0.6f * a4 : 0.0f);
        tp.srcIn      = std::min (1.0f, std::max (a3, a4));
        sInT          = tp.srcIn;
        ddT           = std::min (1.0f, std::max (sInT, 0.45f * a1 + 0.2f * a2));

        engine.setParams (tp);

        // SPACE: x = tamano de sala, y = brillo, distancia = cantidad
        SpaceFx::Params sp;
        sp.size = (x2 + 1.0f) * 0.5f;
        sp.damp = 0.85f - 0.8f * (y2 + 1.0f) * 0.5f;
        sp.shimmer = 0.0f;
        space.setParams (sp);
        revLvlT = a2 * pRevMix->load() * 2.0f;
        sendT   = a2 * 0.95f;
        shLvlT  = 0.0f;

        if (havePpq && playing)
        {
            engine.syncGlitchPhase (std::fmod (ppq, sliceB) / sliceB);
            engine.syncGatePhase (std::fmod (ppq, gb) / gb);
        }

        texBuf.clear (0, 0, numSamples);
        texBuf.clear (1, 0, numSamples);
    }

    // ---------------- coeficientes de suavizado (audio limpio)
    const float fastRel  = std::exp (-1.0f / (0.003f * (float) sr));
    const float slowCoef = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
    const float aDown1   = 1.0f - std::exp (-1.0f / (0.0020f * (float) sr));
    const float aUp1     = 1.0f - std::exp (-1.0f / (0.0040f * (float) sr));
    const float aStage2  = 1.0f - std::exp (-1.0f / (0.0015f * (float) sr));
    const float aParam   = 1.0f - std::exp (-1.0f / (0.004f * (float) sr));
    const float aPow     = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
    const float aLevDown = 1.0f - std::exp (-1.0f / (0.004f * (float) sr));
    const float aLevUp   = 1.0f - std::exp (-1.0f / (0.25f * (float) sr));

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
        else if (mode == 2)   // MIDI: cada nota nueva reinicia la curva (sin cambiar el audio)
        {
            for (int h = 0; h < numMidiHits; ++h)
                if (midiHits[(size_t) h] == i) runPos = 0.0;
            phase = (float) juce::jmin (1.0, runPos / lenSamples);
            runPos = juce::jmin (runPos + 1.0, 1.0e12);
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
        sconS   += ((sconT ? 1.0f : 0.0f) - sconS) * aParam;
        mixS    += (mixT - mixS) * aParam;
        depthS  += (depthT - depthS) * aParam;
        bandS   += ((band ? 1.0f : 0.0f) - bandS) * aParam;
        listenS += ((listenT ? 1.0f : 0.0f) - listenS) * aParam;

        // ganancia: dos etapas en cascada (sin clics ni saltos)
        const float gTarget = 1.0f - depthS * sconS * (1.0f - cv);
        gStage1 += (gTarget - gStage1) * (gTarget < gStage1 ? aDown1 : aUp1);
        gStage2 += (gStage1 - gStage2) * aStage2;
        const float g = gStage2;

        const bool needXo = band || bandS > 0.0005f;
        float dryA[2] = { 0.0f, 0.0f }, loA[2] = { 0.0f, 0.0f }, hiA[2] = { 0.0f, 0.0f }, shaped[2] = { 0.0f, 0.0f };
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
            float o = dry + (body - dry) * mixS;
            main.setSample (c, i, o);
            shaped[c] = o;
        }

        if (numCh == 1) shaped[1] = shaped[0];
        if (texActive && listenS < 0.5f)
        {
            const float t0 = [&] { const auto& T = texTable[0]; return T[(size_t) i0].load (std::memory_order_relaxed) * (1.0f - fr) + T[(size_t) i0 + 1].load (std::memory_order_relaxed) * fr; }();
            const float t1 = [&] { const auto& T = texTable[1]; return T[(size_t) i0].load (std::memory_order_relaxed) * (1.0f - fr) + T[(size_t) i0 + 1].load (std::memory_order_relaxed) * fr; }();
            const float t2 = [&] { const auto& T = texTable[2]; return T[(size_t) i0].load (std::memory_order_relaxed) * (1.0f - fr) + T[(size_t) i0 + 1].load (std::memory_order_relaxed) * fr; }();

            const float wgt = (1.0f - 0.6f * g * sconS) * t0;
            const float srcL = needXo ? (bandS > 0.5f ? loA[0] : dryA[0]) : dryA[0];
            const float srcR = needXo ? (bandS > 0.5f ? loA[1] : dryA[1]) : dryA[1];
            float tl = 0.0f, tr = 0.0f;
            engine.process (srcL, srcR, wgt, (t2 - 0.5f) * 2.0f, (t1 - 0.5f) * 6.0f, tl, tr, shaped[0], shaped[1]);

            // espacio: reverb + shimmer, con ducking para que cada cosa tenga su sitio
            revLvlS += (revLvlT - revLvlS) * aParam;
            sendS   += (sendT - sendS) * aParam;
            shLvlS  += (shLvlT - shLvlS) * aParam;
            float wl = 0.0f, wr = 0.0f, sl = 0.0f, sr2 = 0.0f;
            const float rin = sendS;
            space.process ((shaped[0] * t0 * 0.9f + tl * 0.3f) * rin, (shaped[1] * t0 * 0.9f + tr * 0.3f) * rin, wl, wr, sl, sr2);
            const float duck = engine.duckGain();
            tl += (wl * revLvlS + sl * shLvlS) * duck;
            tr += (wr * revLvlS + sr2 * shLvlS) * duck;

            // nivelador: la textura nunca tapa a la melodia (evita saturar la mezcla)
            pTexS += ((tl * tl + tr * tr) * 0.5f - pTexS) * aPow;
            pInS  += ((srcL * srcL + srcR * srcR) * 0.5f - pInS) * aPow;
            const float levT = std::min (1.0f, std::sqrt (std::max (pInS * (0.14f + 0.45f * sInT * sInT), 0.0006f) / (pTexS + 1.0e-9f)));
            levG += (levT - levG) * (levT < levG ? aLevDown : aLevUp);
            tl *= levG; tr *= levG;

            uiTexS = juce::jmax (uiTexS * 0.9995f, std::abs (tl), std::abs (tr));
            texBuf.setSample (0, i, tl);
            texBuf.setSample (1, i, tr);
        }

        const float m = mono / (float) juce::jmax (1, numCh);
        uiInS = juce::jmax (uiInS * 0.9995f, std::abs (m));
        keyBuf[(size_t) ki] = m;
        ki = (ki + 1) & (keyBufSize - 1);

        const int wb = juce::jlimit (0, waveBinsCount - 1, (int) (phase * (float) (waveBinsCount - 1)));
        localMax[wb] = juce::jmax (localMax[wb], m);
        localMin[wb] = juce::jmin (localMin[wb], m);
    }

    // ---------------- mezcla de la textura
    if (texActive)
    {
        const bool fxOnly = apvts.getRawParameterValue ("fxonly")->load() > 0.5f;
        const float amtT = pTexAmt->load(), tmixT = pTexMix->load(), volT = pTexVol->load() * 2.0f;
        const float* tL = texBuf.getReadPointer (0);
        const float* tR = texBuf.getReadPointer (1);
        for (int i = 0; i < numSamples; ++i)
        {
            texGain  += ((texOn ? 1.0f : 0.0f) - texGain) * aParam;
            texAmtS  += (amtT - texAmtS) * aParam;
            texMixS  += (tmixT - texMixS) * aParam;
            texVolS  += (volT - texVolS) * aParam;
            const float amt = texGain * texAmtS * (fxOnly ? 2.1f : 1.7f) * texMixS * texVolS;
            const float fIns = std::min (1.0f, amt * 0.6f);
            dryS += ((fxOnly ? 1.0f - texGain : 1.0f - ddT * fIns) - dryS) * aParam;   // la melodia cede su sitio a los efectos
            for (int c2 = 0; c2 < numCh; ++c2)
                main.setSample (c2, i, main.getSample (c2, i) * dryS + (c2 == 0 ? tL[i] : tR[i]) * amt);
        }
    }

    // ---------------- limitador transparente con anticipacion (solo actua con texturas activas)
    {
        const float thr = (texActive || texGain > 0.0005f) ? 0.89f : 1.0e9f;
        for (int i = 0; i < numSamples; ++i)
        {
            float l = main.getSample (0, i), r = numCh > 1 ? main.getSample (1, i) : l;
            limiter.process (l, r, thr);
            main.setSample (0, i, l);
            if (numCh > 1) main.setSample (1, i, r);
        }
    }

    keyPos.store (ki);
    {
        float pk = 0.0f;
        for (int c2 = 0; c2 < numCh; ++c2) pk = std::max (pk, main.getMagnitude (c2, 0, numSamples));
        uiOutS = std::max (uiOutS * 0.9f, pk);
        uiOutLevel.store (uiOutS);
    }
    uiTexLevel.store (uiTexS);
    uiInLevel.store (uiInS);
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
