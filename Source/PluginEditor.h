#pragma once
#include "PluginProcessor.h"

// ============ TU TEMA: cambia estos colores y todo el plugin los hereda ============
namespace Theme
{
    inline const juce::Colour bg      { 0xff07050f };
    inline const juce::Colour bgTop   { 0xff150a2b };
    inline const juce::Colour panel   { 0xff0f0b1f };
    inline const juce::Colour accent  { 0xffa855f7 };   // violeta neon
    inline const juce::Colour accent2 { 0xffff2bd6 };   // magenta neon
    inline const juce::Colour text    { 0xffeee6ff };
    inline const juce::Colour dim     { 0xff7a6aa6 };
}

class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeonLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// Grupo de "pildoras" (1/8 1/4 1/2 1/1 ; SYNC MIDI AUDIO) ligado a un parametro de tipo lista
class PillGroup : public juce::Component
{
public:
    PillGroup (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::StringArray& labels);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    int selected = 0;
    juce::ParameterAttachment attach;
};

// Flechas de navegacion + rejilla 2x8 de formas de curva
class ShapePanel : public juce::Component
{
public:
    explicit ShapePanel (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void setShape (int i);
    void step (int d) { setShape (((selected + d) % 16 + 16) % 16); }

    juce::RangedAudioParameter& param;
    juce::StringArray names;
    int selected = 3;
    juce::ParameterAttachment attach;
    juce::Rectangle<int> navRects[4], nameRect, cellRects[16];
};

class CurveView : public juce::Component, private juce::Timer
{
public:
    explicit CurveView (OdStartProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics& g) override;
private:
    void timerCallback() override { repaint(); }
    OdStartProcessor& proc;
};

class OdStartEditor : public juce::AudioProcessorEditor
{
public:
    explicit OdStartEditor (OdStartProcessor&);
    ~OdStartEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void setupKnob (juce::Slider&, juce::Label*, const juce::String& name);

    NeonLookAndFeel laf;   // primero: se destruye el ultimo
    OdStartProcessor& proc;
    CurveView curve;
    PillGroup lengthPills, modePills;
    ShapePanel shapePanel;
    juce::Slider mix, depth, thresh, xover;
    juce::Label lDepth, lThresh;
    juce::ToggleButton band { "BAND" }, listen;
    juce::Rectangle<int> titleArea;

    std::unique_ptr<SA> aMix, aDepth, aThresh, aXover;
    std::unique_ptr<BA> aBand, aListen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OdStartEditor)
};
