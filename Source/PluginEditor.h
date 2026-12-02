#pragma once
#include "PluginProcessor.h"
#include <functional>
#include <memory>
#include <vector>

// ======================= PALETAS DE COLOR =======================
struct Palette
{
    juce::Colour bg, bgTop, panel, panel2, border, primary, secondary, text, dim, track, body, onText;
};

namespace Theme
{
    // colores sueltos de la pantalla de sidechain (violeta neon + toques de azul cielo)
    inline const juce::Colour bg      { 0xff07050f };
    inline const juce::Colour bgTop   { 0xff150a2b };
    inline const juce::Colour panel   { 0xff0f0b1f };
    inline const juce::Colour accent  { 0xffa855f7 };
    inline const juce::Colour accent2 { 0xffff2bd6 };
    inline const juce::Colour text    { 0xffeee6ff };
    inline const juce::Colour dim     { 0xff7a6aa6 };
    inline const juce::Colour sky     { 0xff38bdf8 };
    inline const juce::Colour skyLight{ 0xffbfe8ff };
    inline const juce::Colour skyDim  { 0xff7a8fb8 };

    // pantalla de sidechain: predomina el violeta
    inline const Palette sidechain { bg, bgTop, panel, juce::Colour (0xff120c22), juce::Colour (0xff3b2f5e),
                                     accent, accent2, text, dim, juce::Colour (0xff2a2142),
                                     juce::Colour (0xff151026), juce::Colour (0xffffffff) };
    // pantalla de texturas: predomina el azul cielo, el violeta sigue presente
    inline const Palette texture   { juce::Colour (0xff06122a), juce::Colour (0xff0a1d3f), juce::Colour (0xff0a1a36),
                                     juce::Colour (0xff0b1f40), juce::Colour (0xff2a4a7a),
                                     sky, accent, juce::Colour (0xffe6f4ff), juce::Colour (0xff7fa3cf),
                                     juce::Colour (0xff1b3560), juce::Colour (0xff0c2147), juce::Colour (0xff06122a) };
}

class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit NeonLookAndFeel (const Palette& p);
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
private:
    Palette pal;
};

// Boton en forma de pildora (volver / abrir TEXTURA)
class PillButton : public juce::Button
{
public:
    PillButton (const juce::String& text, juce::Colour accent, int arrow, bool hasLed, const Palette& p);
    void setLed (bool on) { ledOn = on; repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::String label;
    juce::Colour accent;
    int arrow;
    bool hasLed;
    bool ledOn = false;
    Palette pal;
};

// Grupo de pildoras ligado a un parametro de tipo lista
class PillGroup : public juce::Component
{
public:
    PillGroup (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::StringArray& labels,
               const Palette& p = Theme::sidechain, float fontSize = 13.0f);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    Palette pal;
    float fontSize;
    int selected = 0;
    juce::ParameterAttachment attach;
};

// Pestanas (no ligadas a parametros). momentary = actua como botones sueltos.
class TabStrip : public juce::Component
{
public:
    TabStrip (const juce::StringArray& labels, const Palette& p, float fontSize = 11.0f, bool momentary = false);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void setSelected (int i);
    int getSelected() const { return selected; }
    std::function<void (int)> onChange;
    std::function<bool (int)> isLit;
private:
    juce::StringArray labels;
    Palette pal;
    float fontSize;
    bool momentary;
    int selected = 0;
};

// Fila SAVE / GUARDADOS / flechas / nombre + rejilla 2x8 de formas
class ShapePanel : public juce::Component, private juce::Timer
{
public:
    explicit ShapePanel (OdStartProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void timerCallback() override { repaint(); }
    void setShape (int i);
    void step (int d) { setShape (((selected + d) % 16 + 16) % 16); }
    void askSaveName();
    void showPresetMenu (juce::Rectangle<int> target);

    OdStartProcessor& proc;
    juce::RangedAudioParameter& param;
    juce::StringArray names;
    int selected = OdStartProcessor::discoShape;
    juce::ParameterAttachment attach;
    juce::String presetName;
    juce::Rectangle<int> saveRect, usbRect, prevRect, nextRect, nameRect, cellRects[16];
};

// Curva editable + onda real del audio.
// which: 0 = curva de volumen (sidechain), 1..3 = curvas de textura (intensidad, filtro, pitch)
class CurveView : public juce::Component, private juce::Timer
{
public:
    CurveView (OdStartProcessor& p, int whichCurve, bool texStyleColours);
    void setWhich (int w);
    void setCaption (const juce::String& c) { caption = c; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragIndex = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (20.0f); }
    juce::Point<float> toScreen (juce::Point<float> p) const;
    juce::Point<float> toNorm (juce::Point<float> s) const;
    int hitNode (juce::Point<float> s) const;
    OdStartProcessor::Nodes fetch() const;
    void store (const OdStartProcessor::Nodes&);

    OdStartProcessor& proc;
    int which;
    bool texStyle;
    juce::String caption;
    OdStartProcessor::Nodes nodes;
    int dragIndex = -1;
};

// Barra de onda para la pantalla de texturas
class WaveStrip : public juce::Component, private juce::Timer
{
public:
    explicit WaveStrip (OdStartProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    OdStartProcessor& proc;
};

// Detector de tonalidad estable (tono de la cancion, no de cada acorde)
class KeyBadge : public juce::Component, private juce::Timer
{
public:
    explicit KeyBadge (OdStartProcessor&);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { analyse(); }
    void analyse();

    OdStartProcessor& proc;
    juce::dsp::FFT fft { 15 };
    juce::dsp::WindowingFunction<float> window { (size_t) OdStartProcessor::keyBufSize,
                                                 juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> fftData = std::vector<float> ((size_t) (2 * OdStartProcessor::keyBufSize), 0.0f);
    std::array<float, 12> longChroma {};
    int observations = 0;
    juce::String text = "--";
    int bestKey = -1;
    int candidate = -1, candCount = 0;
};

// ----------------------- pantalla 1: SIDECHAIN (FRISAO SIDE) -----------------------
class MainPanel : public juce::Component
{
public:
    explicit MainPanel (OdStartProcessor&);
    ~MainPanel() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onOpenTexture;
private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void setupKnob (juce::Slider&, juce::Label*, const juce::String& name);

    NeonLookAndFeel laf { Theme::sidechain };
    OdStartProcessor& proc;
    CurveView curve;
    PillGroup lengthPills, modePills;
    KeyBadge keyBadge;
    ShapePanel shapePanel;
    juce::Slider mix, depth, xover;
    juce::Label lDepth;
    juce::ToggleButton band { "BAND" }, listen;
    PillButton texBtn { "TEXTURA", Theme::sky, 1, true, Theme::sidechain };
    juce::ParameterAttachment texLed;

    std::unique_ptr<SA> aMix, aDepth, aXover;
    std::unique_ptr<BA> aBand, aListen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

// ----------------------- pantalla 2: TEXTURAS (FRISAO TEXTURE) -----------------------
class TexturePage : public juce::Component
{
public:
    explicit TexturePage (OdStartProcessor&);
    ~TexturePage() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onBack;
private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider s;
        juce::Label l;
        std::unique_ptr<SA> att;
    };

    void initKnob (Knob&, const juce::String& id, const juce::String& label, bool isSmall,
                   std::function<juce::String (double)> fmt, bool pct);
    void initToggle (juce::ToggleButton&, std::unique_ptr<BA>&, const juce::String& id);
    void selectFxTab (int t);
    void selectCurve (int i);
    void updateDim();
    static void placeKnob (Knob&, int x, int y, int w, int h);

    NeonLookAndFeel laf { Theme::texture };
    OdStartProcessor& proc;
    PillButton backBtn { "SIDECHAIN", Theme::accent, -1, false, Theme::texture };
    WaveStrip wave;
    juce::ToggleButton onBtn { "ON" };

    // barra superior
    Knob kInt, kFeedback, kVolume, kMix;

    // CAPTURE
    juce::ToggleButton granOn { "ON" };
    Knob kOffset;
    PillGroup quantPills;

    // RELEASE
    juce::ToggleButton freezeBtn { "FREEZE" };
    Knob kDens, kSize, kPitch, kWidth, kRandom;
    PillGroup dirPills, shapePills;

    // FX (pestanas SAT / CRUSH / SPACE / GLITCH / FILTER)
    TabStrip fxTabs;
    int fxTab = 0;
    juce::ToggleButton satOn { "ON" }, crushOn { "ON" }, revOn { "REV" }, revFreeze { "FRZ" }, dlyOn { "DLY" },
                       glitchOn { "ON" }, fltOn { "ON" };
    Knob kDrive, kTone, kBits, kRate, kRevSize, kRevDamp, kRevMix, kDlyMix, kGlProb, kGlReps, kGlRev, kCut, kRes;
    PillGroup satType, dlyTime, glRate, fltType;
    std::vector<juce::Component*> tabComps[5];
    std::vector<juce::Component*> allControls;

    // funciones (curvas de textura)
    TabStrip curveTabs, chips;
    juce::ToggleButton followBtn { "SEGUIR" };
    CurveView curveView;
    int curveSel = 0;

    std::unique_ptr<BA> aOn, aGran, aFreeze, aSat, aCrush, aRev, aRevFreeze, aDly, aGlitch, aFlt, aFollow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TexturePage)
};

class OdStartEditor : public juce::AudioProcessorEditor
{
public:
    explicit OdStartEditor (OdStartProcessor&);
private:
    void showTexture (bool show);

    MainPanel sidePage;
    TexturePage texPage;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OdStartEditor)
};
