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
    // una sola paleta para todo el plugin: negro mate con verde menta claro tirando a azul cielo
    inline const juce::Colour bg      { 0xff050708 };
    inline const juce::Colour bgTop   { 0xff0b1013 };
    inline const juce::Colour panel   { 0xff0a0e11 };
    inline const juce::Colour accent  { 0xffa98bff };   // violeta (predomina)
    inline const juce::Colour accent2 { 0xff8ccfff };   // azul claro (contraste)
    inline const juce::Colour text    { 0xffe9f5f3 };
    inline const juce::Colour dim     { 0xff6d878d };
    inline const juce::Colour sky     { 0xff86e8cf };   // menta (contraste)
    inline const juce::Colour skyLight{ 0xffd9ccff };
    inline const juce::Colour skyDim  { 0xff6f8f99 };

    inline const Palette sidechain { bg, bgTop, panel, juce::Colour (0xff0e1519), juce::Colour (0xff26363c),
                                     accent, accent2, text, dim, juce::Colour (0xff1b272c),
                                     juce::Colour (0xff10181c), juce::Colour (0xfff2fffb) };
    inline const Palette texture = sidechain;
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

// Boton de encendido (icono de power) ligado a un parametro bool
class PowerButton : public juce::ToggleButton
{
public:
    PowerButton() : juce::ToggleButton ("") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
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
    // 16 formas visibles: mezcla de las propias y las estilo Kickstart
    static constexpr int gridShapes[16] = { 16, 18, 26, 3, 4, 20, 28, 30, 15, 8, 22, 21, 5, 9, 13, 14 };
    void step (int d)
    {
        int pos = 0;
        for (int i = 0; i < 16; ++i) if (gridShapes[i] == selected) pos = i;
        setShape (gridShapes[((pos + d) % 16 + 16) % 16]);
    }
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

// Boton del dado: FX aleatorios (siempre dentro del tono)
class DiceButton : public juce::Button
{
public:
    DiceButton() : juce::Button ("dice") {}
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

// Medidores de entrada / salida (como el panel de Portal)
class MeterBars : public juce::Component, private juce::Timer
{
public:
    explicit MeterBars (OdStartProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    OdStartProcessor& proc;
    float inL = 0.0f, outL = 0.0f;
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
    PillButton texBtn { "TEXTURE", Theme::sky, 1, true, Theme::sidechain };
    PowerButton powerBtn;
    std::unique_ptr<BA> aPower;
    juce::ParameterAttachment texLed;

    std::unique_ptr<SA> aMix, aDepth, aXover;
    std::unique_ptr<BA> aBand, aListen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

// Circulo XY tipo Portal: arrastra el punto para controlar dos parametros a la vez
class PortalOrb : public juce::Component, private juce::Timer
{
public:
    PortalOrb (OdStartProcessor&, const juce::String& idX, const juce::String& idY,
               const juce::String& title, const juce::String& hint, juce::Colour tint);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { setFrom (e, true); }
    void mouseDrag (const juce::MouseEvent& e) override { setFrom (e, false); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    struct Particle { float ang, rad, speed, len, bright; };
    void timerCallback() override;
    void setFrom (const juce::MouseEvent&, bool begin);
    void respawn (Particle&, bool anywhere);
    juce::Rectangle<float> disc() const;
    juce::Point<float> puck() const;

    OdStartProcessor& proc;
    juce::RangedAudioParameter *pX, *pY;
    juce::String title, hint;
    juce::Colour tint;
    std::array<Particle, 70> parts;
    juce::Random rng { 99 };
    float amount = 0.0f;
    float lvl = 0.0f, inLvl = 0.0f, spin = 0.0f;
    bool dragging = false;
};

// Cabecera de sonidos: SAVE, GUARDADOS, nombre y flechas
class TexPresetBar : public juce::Component
{
public:
    explicit TexPresetBar (OdStartProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void choose (int i);
    void askSaveName();
    void showMenu();
    OdStartProcessor& proc;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attach;
    int selected = 0;
    juce::String userName;
    juce::Rectangle<int> saveRect, usbRect, prevRect, nextRect, nameRect;
};

// ----------------------- pantalla 2: TEXTURAS (FRISAO TEXTURE, estilo Portal) -----------------------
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

    void selectCurve (int i);
    void updateDim();

    NeonLookAndFeel laf { Theme::sidechain };
    OdStartProcessor& proc;
    PillButton backBtn { "SIDECHAIN", Theme::accent, -1, false, Theme::sidechain };
    PowerButton onBtn;

    PortalOrb orbGran, orbSpace, orbShine, orbDirt;
    TexPresetBar presetBar;
    juce::ToggleButton reverseBtn { "REVERSE" };
    juce::ToggleButton fxOnlyBtn { "FX ONLY" };
    DiceButton diceBtn;
    juce::ToggleButton freezeBtn { "FREEZE" };
    std::unique_ptr<BA> aFreeze;
    juce::Slider outKnob;
    MeterBars meters;
    std::unique_ptr<SA> aOut;
    PillGroup tuningPills;
    juce::Slider dryWet;
    WaveStrip wave;
    juce::Slider granKnob;
    juce::Label granLabel;
    std::unique_ptr<SA> aGranKnob;

    TabStrip curveTabs;
    CurveView curveView;
    int curveSel = 0;
    std::vector<juce::Component*> allControls;

    std::unique_ptr<SA> aDryWet;
    std::unique_ptr<BA> aOn, aReverse, aFxOnly;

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
