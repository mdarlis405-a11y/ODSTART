#include "PluginEditor.h"

static juce::Font boldFont (float h) { return juce::Font (juce::FontOptions (h, juce::Font::bold)); }

// Relleno neon reutilizable (pildora / celda): encendido = degradado + brillo
static void neonFill (juce::Graphics& g, juce::Rectangle<float> b, float rad, bool on)
{
    if (on)
    {
        g.setColour (Theme::accent2.withAlpha (0.18f));
        g.fillRoundedRectangle (b.expanded (3.0f), rad + 3.0f);
        g.setGradientFill (juce::ColourGradient (Theme::accent, b.getX(), 0.0f, Theme::accent2, b.getRight(), 0.0f, false));
        g.fillRoundedRectangle (b, rad);
    }
    else
    {
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (b, rad);
        g.setColour (Theme::dim.withAlpha (0.45f));
        g.drawRoundedRectangle (b, rad, 1.2f);
    }
}

// ------------------------------------------------------------------ Look & Feel
NeonLookAndFeel::NeonLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, Theme::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, Theme::text);
}

juce::Label* NeonLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (boldFont (s.getName() == "mix" ? 20.0f : 13.0f));
    l->setJustificationType (juce::Justification::centred);
    return l;
}

void NeonLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float arcR = r - 4.0f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float thick = juce::jmax (4.0f, r * 0.09f);

    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Theme::dim.withAlpha (0.25f));
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos > 0.001f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (Theme::accent.withAlpha (0.10f));
            g.strokePath (val, juce::PathStrokeType (thick + (float) i * 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setGradientFill (juce::ColourGradient (Theme::accent, c.x - arcR, c.y, Theme::accent2, c.x + arcR, c.y, false));
        g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float br = r * 0.66f;
    g.setGradientFill (juce::ColourGradient (Theme::panel.brighter (0.25f), c.x, c.y - br, Theme::bg, c.x, c.y + br, false));
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (Theme::accent.withAlpha (0.35f));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.2f);

    // anillo interior + punto indicador (como el original)
    const float ir = br * 0.55f;
    g.setColour (Theme::bg);
    g.fillEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f);
    g.setColour (Theme::accent.withAlpha (0.18f));
    g.drawEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f, 1.0f);

    const float dotR = juce::jmax (2.5f, br * 0.07f);
    const float dr = br * 0.82f;
    const float dx = c.x + std::sin (angle) * dr, dy = c.y - std::cos (angle) * dr;
    g.setColour (Theme::accent2.withAlpha (0.3f));
    g.fillEllipse (dx - dotR * 2.0f, dy - dotR * 2.0f, dotR * 4.0f, dotR * 4.0f);
    g.setColour (Theme::accent2);
    g.fillEllipse (dx - dotR, dy - dotR, dotR * 2.0f, dotR * 2.0f);
}

void NeonLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float alpha = s.isEnabled() ? 1.0f : 0.5f;
    const float cy = (float) y + (float) h * 0.5f;
    juce::Rectangle<float> track ((float) x + 4.0f, cy - 4.0f, (float) w - 8.0f, 8.0f);

    g.setColour (Theme::panel.brighter (0.15f));
    g.fillRoundedRectangle (track, 4.0f);

    auto fillR = track.withRight (juce::jlimit (track.getX(), track.getRight(), pos));
    g.setColour (Theme::accent2.withAlpha (0.18f * alpha));
    g.fillRoundedRectangle (fillR.expanded (0.0f, 4.0f), 8.0f);
    g.setGradientFill (juce::ColourGradient (Theme::accent.withAlpha (alpha), track.getX(), 0.0f,
                                             Theme::accent2.withAlpha (alpha), track.getRight(), 0.0f, false));
    g.fillRoundedRectangle (fillR, 4.0f);

    g.setColour (Theme::accent2.withAlpha (0.3f * alpha));
    g.fillEllipse (pos - 14.0f, cy - 14.0f, 28.0f, 28.0f);
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.fillEllipse (pos - 7.0f, cy - 7.0f, 14.0f, 14.0f);
}

void NeonLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& btn, bool, bool)
{
    auto b = btn.getLocalBounds().toFloat().reduced (3.0f);
    const bool on = btn.getToggleState();

    if (btn.getComponentID() == "listen")   // icono de auriculares
    {
        const auto c = b.getCentre();
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.34f;
        g.setColour (on ? Theme::accent2 : Theme::dim);
        if (on)
        {
            g.setColour (Theme::accent2.withAlpha (0.25f));
            g.fillEllipse (c.x - r * 2.0f, c.y - r * 2.0f, r * 4.0f, r * 4.0f);
            g.setColour (Theme::accent2);
        }
        juce::Path band;
        band.addCentredArc (c.x, c.y, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath (band, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillRoundedRectangle (c.x - r - 3.0f, c.y - 1.0f, 6.0f, r * 0.95f, 2.0f);
        g.fillRoundedRectangle (c.x + r - 3.0f, c.y - 1.0f, 6.0f, r * 0.95f, 2.0f);
        return;
    }

    neonFill (g, b, b.getHeight() * 0.5f, on);
    g.setColour (on ? juce::Colours::white : Theme::dim);
    g.setFont (boldFont (13.0f));
    g.drawText (btn.getButtonText(), b, juce::Justification::centred);
}

// ------------------------------------------------------------------ PillGroup
PillGroup::PillGroup (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::StringArray& l)
    : param (*apvts.getParameter (id)), labels (l),
      attach (param, [this] (float v) { selected = juce::roundToInt (v); repaint(); }, nullptr)
{
    attach.sendInitialUpdate();
}

void PillGroup::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const int n = labels.size();
    const float cw = b.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        auto cell = juce::Rectangle<float> (b.getX() + (float) i * cw, b.getY(), cw, b.getHeight()).reduced (3.0f, 2.0f);
        const bool on = (i == selected);
        neonFill (g, cell, cell.getHeight() * 0.5f, on);
        g.setColour (on ? juce::Colours::white : Theme::text.withAlpha (0.65f));
        g.setFont (boldFont (13.0f));
        g.drawText (labels[i], cell, juce::Justification::centred);
    }
}

void PillGroup::mouseDown (const juce::MouseEvent& e)
{
    const int idx = juce::jlimit (0, labels.size() - 1, e.x * labels.size() / juce::jmax (1, getWidth()));
    attach.setValueAsCompleteGesture ((float) idx);
}

// ------------------------------------------------------------------ ShapePanel
ShapePanel::ShapePanel (juce::AudioProcessorValueTreeState& apvts)
    : param (*apvts.getParameter ("shape")),
      attach (param, [this] (float v) { selected = juce::roundToInt (v); repaint(); }, nullptr)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&param))
        names = c->choices;
    attach.sendInitialUpdate();
}

void ShapePanel::setShape (int i) { attach.setValueAsCompleteGesture ((float) i); }

void ShapePanel::resized()
{
    auto r = getLocalBounds();
    auto nav = r.removeFromTop (30);
    const int bw = 58;
    navRects[0] = nav.removeFromLeft (bw).reduced (2, 0);
    navRects[1] = nav.removeFromLeft (bw).reduced (2, 0);
    navRects[3] = nav.removeFromRight (bw).reduced (2, 0);
    navRects[2] = nav.removeFromRight (bw).reduced (2, 0);
    nameRect = nav;

    r.removeFromTop (8);
    const int rowH = (r.getHeight() - 6) / 2;
    for (int row = 0; row < 2; ++row)
    {
        auto rowR = r.removeFromTop (rowH);
        if (row == 0) r.removeFromTop (6);
        const int cw = rowR.getWidth() / 8;
        for (int c = 0; c < 8; ++c)
            cellRects[row * 8 + c] = rowR.removeFromLeft (cw).reduced (3);
    }
}

void ShapePanel::paint (juce::Graphics& g)
{
    // flechas
    for (int k = 0; k < 4; ++k)
    {
        auto b = navRects[k].toFloat();
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (Theme::dim.withAlpha (0.45f));
        g.drawRoundedRectangle (b, 8.0f, 1.2f);

        const auto c = b.getCentre();
        const bool left = (k < 2);
        const float dir = left ? -1.0f : 1.0f;
        g.setColour (Theme::accent);
        if (k == 0 || k == 3)
        {
            juce::Path t;
            t.addTriangle (c.x - dir * 6.0f, c.y - 7.0f, c.x - dir * 6.0f, c.y + 7.0f, c.x + dir * 6.0f, c.y);
            g.fillPath (t);
        }
        else
        {
            juce::Path ch;
            ch.startNewSubPath (c.x - dir * 3.0f, c.y - 7.0f);
            ch.lineTo (c.x + dir * 3.0f, c.y);
            ch.lineTo (c.x - dir * 3.0f, c.y + 7.0f);
            g.strokePath (ch, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // nombre de la forma actual
    g.setFont (boldFont (14.0f));
    g.setColour (Theme::accent2.withAlpha (0.25f));
    g.drawText (names[selected].toUpperCase(), nameRect.expanded (1, 1), juce::Justification::centred);
    g.setColour (Theme::text);
    g.drawText (names[selected].toUpperCase(), nameRect, juce::Justification::centred);

    // rejilla de formas con miniatura de cada curva
    for (int i = 0; i < 16; ++i)
    {
        auto cell = cellRects[i].toFloat();
        const bool on = (i == selected);
        neonFill (g, cell, 9.0f, on);

        auto ic = cell.reduced (14.0f, 11.0f);
        juce::Path p;
        for (int s = 0; s <= 32; ++s)
        {
            const float x = (float) s / 32.0f;
            const float px = ic.getX() + x * ic.getWidth();
            const float py = ic.getBottom() - OdStartProcessor::curveShape (i, x) * ic.getHeight();
            if (s == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        g.setColour (on ? juce::Colours::white : Theme::dim.brighter (0.3f));
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void ShapePanel::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    const int deltas[4] = { -8, -1, 1, 8 };
    for (int k = 0; k < 4; ++k)
        if (navRects[k].contains (pt)) { step (deltas[k]); return; }
    for (int i = 0; i < 16; ++i)
        if (cellRects[i].contains (pt)) { setShape (i); return; }
}

// ------------------------------------------------------------------ Curva
void CurveView::paint (juce::Graphics& g)
{
    auto full = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Theme::panel.brighter (0.08f), 0.0f, 0.0f, Theme::bg, 0.0f, full.getBottom(), false));
    g.fillRoundedRectangle (full, 14.0f);
    g.setColour (Theme::accent.withAlpha (0.28f));
    g.drawRoundedRectangle (full.reduced (0.5f), 14.0f, 1.2f);

    auto b = full.reduced (20.0f);

    // rejilla
    g.setColour (Theme::dim.withAlpha (0.14f));
    for (int i = 1; i < 4; ++i)
    {
        const float yy = b.getY() + b.getHeight() * (float) i / 4.0f;
        const float xx = b.getX() + b.getWidth() * (float) i / 4.0f;
        g.drawLine (b.getX(), yy, b.getRight(), yy, 1.0f);
        g.drawLine (xx, b.getY(), xx, b.getBottom(), 1.0f);
    }

    // forma de onda de la entrada, alineada con la curva (como en el original)
    {
        const float midY = b.getCentreY();
        const float half = b.getHeight() * 0.46f;
        g.setColour (Theme::text.withAlpha (0.35f));
        for (int i = 0; i < 256; ++i)
        {
            const float amp = proc.waveBins[(size_t) i].load();
            const float xx = b.getX() + ((float) i + 0.5f) / 256.0f * b.getWidth();
            g.drawLine (xx, midY - amp * half, xx, midY + amp * half, 1.6f);
        }
        g.setColour (Theme::accent.withAlpha (0.35f));
        g.drawLine (b.getX(), midY, b.getRight(), midY, 1.0f);
    }

    const int shape   = (int) proc.apvts.getRawParameterValue ("shape")->load();
    const float depth = proc.apvts.getRawParameterValue ("depth")->load();
    auto gainAt = [&] (float x) { return 1.0f - depth * (1.0f - OdStartProcessor::curveShape (shape, x)); };

    juce::Path p;
    const int n = juce::jmax (2, (int) b.getWidth());
    for (int i = 0; i <= n; ++i)
    {
        const float x = (float) i / (float) n;
        const float px = b.getX() + x * b.getWidth();
        const float py = b.getBottom() - gainAt (x) * b.getHeight();
        if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
    }

    juce::Path fill (p);
    fill.lineTo (b.getRight(), b.getBottom());
    fill.lineTo (b.getX(), b.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (Theme::accent2.withAlpha (0.26f), 0.0f, b.getY(),
                                             Theme::accent.withAlpha (0.0f), 0.0f, b.getBottom(), false));
    g.fillPath (fill);

    for (int i = 4; i >= 1; --i)
    {
        g.setColour (Theme::accent.withAlpha (0.07f));
        g.strokePath (p, juce::PathStrokeType (2.5f + (float) i * 3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setGradientFill (juce::ColourGradient (Theme::accent, b.getX(), 0.0f, Theme::accent2, b.getRight(), 0.0f, false));
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float ph = juce::jlimit (0.0f, 1.0f, proc.uiPhase.load());
    const float cx = b.getX() + ph * b.getWidth();
    const float cy = b.getBottom() - gainAt (ph) * b.getHeight();
    g.setColour (Theme::text.withAlpha (0.35f));
    g.drawLine (cx, b.getY(), cx, b.getBottom(), 1.2f);
    g.setColour (Theme::accent2.withAlpha (0.25f));
    g.fillEllipse (cx - 11.0f, cy - 11.0f, 22.0f, 22.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (cx - 4.5f, cy - 4.5f, 9.0f, 9.0f);
}

// ------------------------------------------------------------------ Editor
OdStartEditor::OdStartEditor (OdStartProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), curve (p),
      lengthPills (p.apvts, "length", juce::StringArray { "1/8", "1/4", "1/2", "1/1" }),
      modePills   (p.apvts, "mode",   juce::StringArray { "SYNC", "MIDI", "AUDIO" }),
      shapePanel  (p.apvts)
{
    setLookAndFeel (&laf);

    addAndMakeVisible (curve);
    addAndMakeVisible (lengthPills);
    addAndMakeVisible (modePills);
    addAndMakeVisible (shapePanel);

    mix.setName ("mix");
    setupKnob (mix,    nullptr,  "");
    setupKnob (depth,  &lDepth,  "DEPTH");
    setupKnob (thresh, &lThresh, "THRESHOLD");

    xover.setSliderStyle (juce::Slider::LinearHorizontal);
    xover.setTextBoxStyle (juce::Slider::TextBoxRight, false, 74, 22);
    addAndMakeVisible (xover);

    addAndMakeVisible (band);
    listen.setComponentID ("listen");
    addAndMakeVisible (listen);

    auto& a = proc.apvts;
    aMix    = std::make_unique<SA> (a, "mix", mix);
    aDepth  = std::make_unique<SA> (a, "depth", depth);
    aThresh = std::make_unique<SA> (a, "thresh", thresh);
    aXover  = std::make_unique<SA> (a, "xover", xover);
    aBand   = std::make_unique<BA> (a, "band", band);
    aListen = std::make_unique<BA> (a, "listen", listen);

    // textos de los valores (despues de crear los attachments, que fijan los suyos)
    auto pct = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    auto fromPct = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue() / 100.0; };
    mix.textFromValueFunction    = [pct] (double v) { return "MIX " + pct (v); };
    mix.valueFromTextFunction    = fromPct;
    depth.textFromValueFunction  = pct;   depth.valueFromTextFunction  = fromPct;
    thresh.textFromValueFunction = pct;   thresh.valueFromTextFunction = fromPct;
    xover.textFromValueFunction  = [] (double v) { return juce::String (juce::roundToInt (v)) + " Hz"; };
    xover.valueFromTextFunction  = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue(); };
    mix.updateText(); depth.updateText(); thresh.updateText(); xover.updateText();

    // el crossover solo tiene sentido con BAND activo
    band.onStateChange = [this]
    {
        const float al = band.getToggleState() ? 1.0f : 0.4f;
        xover.setAlpha (al);
        listen.setAlpha (al);
    };
    band.onStateChange();

    setSize (900, 580);
}

void OdStartEditor::setupKnob (juce::Slider& s, juce::Label* l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 140, 26);
    addAndMakeVisible (s);
    if (l != nullptr)
    {
        l->setText (name, juce::dontSendNotification);
        l->setJustificationType (juce::Justification::centred);
        l->setFont (boldFont (12.0f));
        l->setColour (juce::Label::textColourId, Theme::dim);
        addAndMakeVisible (l);
    }
}

void OdStartEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (Theme::bgTop, 0.0f, 0.0f, Theme::bg, 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setFont (boldFont (36.0f));
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (Theme::accent2.withAlpha (0.10f));
        g.drawText ("ODSTART", titleArea.expanded (i * 2, i * 2), juce::Justification::centredLeft);
    }
    g.setColour (Theme::text);
    g.drawText ("ODSTART", titleArea, juce::Justification::centredLeft);

    g.setFont (boldFont (11.0f));
    g.setColour (Theme::accent);
    g.drawText ("VOLUME SHAPER", titleArea.translated (3, 30), juce::Justification::centredLeft);
}

void OdStartEditor::resized()
{
    auto r = getLocalBounds().reduced (22);
    auto left = r.removeFromLeft (270);
    r.removeFromLeft (22);

    // columna derecha: pildoras arriba, curva, rejilla de formas abajo
    auto topRow = r.removeFromTop (38);
    lengthPills.setBounds (topRow.removeFromLeft (250));
    modePills.setBounds (topRow.removeFromRight (260));
    r.removeFromTop (10);
    shapePanel.setBounds (r.removeFromBottom (142));
    r.removeFromBottom (10);
    curve.setBounds (r);

    // columna izquierda: titulo, mix grande, BAND + auriculares + crossover, knobs pequenos
    titleArea = left.removeFromTop (78);
    mix.setBounds (left.removeFromTop (244));
    left.removeFromTop (6);
    auto bandRow = left.removeFromTop (38);
    band.setBounds (bandRow.removeFromLeft (90));
    bandRow.removeFromLeft (8);
    listen.setBounds (bandRow.removeFromLeft (44));
    xover.setBounds (left.removeFromTop (32));
    left.removeFromTop (8);

    auto sk = left;
    auto colA = sk.removeFromLeft (sk.getWidth() / 2);
    lDepth.setBounds (colA.removeFromTop (16));
    depth.setBounds (colA);
    lThresh.setBounds (sk.removeFromTop (16));
    thresh.setBounds (sk);
}
