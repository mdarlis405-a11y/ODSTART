#include "PluginEditor.h"

static_assert (OdStartProcessor::keyBufSize == 32768, "El detector de tonalidad usa una FFT de orden 15");

static juce::Font boldFont (float h) { return juce::Font (juce::FontOptions (h, juce::Font::bold)); }
static juce::Font italicFont (float h) { return juce::Font (juce::FontOptions (h, juce::Font::bold | juce::Font::italic)); }

static void neonFill (juce::Graphics& g, juce::Rectangle<float> b, float rad, bool on, const Palette& p)
{
    if (on)
    {
        g.setColour (p.secondary.withAlpha (0.18f));
        g.fillRoundedRectangle (b.expanded (3.0f), rad + 3.0f);
        g.setGradientFill (juce::ColourGradient (p.primary, b.getX(), 0.0f, p.secondary, b.getRight(), 0.0f, false));
        g.fillRoundedRectangle (b, rad);
    }
    else
    {
        g.setColour (p.panel);
        g.fillRoundedRectangle (b, rad);
        g.setColour (p.dim.withAlpha (0.45f));
        g.drawRoundedRectangle (b, rad, 1.2f);
    }
}

// Onda real del audio que entra, alineada con el ciclo de la curva
static void drawLiveWave (juce::Graphics& g, OdStartProcessor& proc, juce::Rectangle<float> b, juce::Colour col)
{
    const int n = OdStartProcessor::waveBinsCount;
    const float mid = b.getCentreY();
    const float half = b.getHeight() * 0.5f;

    juce::Path p;
    for (int i = 0; i < n; ++i)
    {
        const float x = b.getX() + ((float) i + 0.5f) / (float) n * b.getWidth();
        const float v = juce::jlimit (0.0f, 1.0f, proc.waveMax[(size_t) i].load() * 1.4f);
        const float y = mid - juce::jmax (0.6f, v * half);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    for (int i = n - 1; i >= 0; --i)
    {
        const float x = b.getX() + ((float) i + 0.5f) / (float) n * b.getWidth();
        const float v = juce::jlimit (0.0f, 1.0f, -proc.waveMin[(size_t) i].load() * 1.4f);
        p.lineTo (x, mid + juce::jmax (0.6f, v * half));
    }
    p.closeSubPath();
    g.setColour (col);
    g.fillPath (p);
}

// Titulo estilo grafiti
static void drawGraffitiTitle (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::GlyphArrangement ga;
    juce::Font f (juce::FontOptions (54.0f, juce::Font::bold | juce::Font::italic));
    ga.addLineOfText (f, "ODSTART", 0.0f, 0.0f);
    juce::Path p;
    ga.createPath (p);
    const auto pb = p.getBounds();
    if (pb.getWidth() <= 1.0f) return;

    const float sc = juce::jmin (1.0f, (r.getWidth() - 16.0f) / pb.getWidth());
    const auto tf = juce::AffineTransform::translation (-pb.getX(), -pb.getY())
                        .scaled (sc, sc)
                        .rotated (-0.06f)
                        .translated (r.getX() + 8.0f, r.getY() + 26.0f);
    juce::Path title;
    title.addPath (p, tf);

    g.setColour (Theme::accent2);
    g.fillPath (title, juce::AffineTransform::translation (3.5f, 3.5f));
    g.setColour (Theme::accent);
    g.strokePath (title, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white);
    g.fillPath (title);

    const auto tb = title.getBounds();
    const float xs[3] = { 0.14f, 0.47f, 0.80f };
    const float lens[3] = { 13.0f, 20.0f, 10.0f };
    for (int i = 0; i < 3; ++i)
    {
        const float x = tb.getX() + tb.getWidth() * xs[i];
        const float y = tb.getBottom() - (x - tb.getX()) * 0.06f - 3.0f;
        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (x - 1.5f, y, 3.0f, lens[i], 1.5f);
        g.fillEllipse (x - 3.0f, y + lens[i] - 3.0f, 6.0f, 7.0f);
    }
}

// ------------------------------------------------------------------ Look & Feel
NeonLookAndFeel::NeonLookAndFeel (const Palette& p) : pal (p)
{
    setColour (juce::Slider::textBoxTextColourId, pal.text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, pal.text);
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
    g.setColour (pal.track);
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos > 0.001f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (pal.primary.withAlpha (0.10f));
            g.strokePath (val, juce::PathStrokeType (thick + (float) i * 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setGradientFill (juce::ColourGradient (pal.primary, c.x - arcR, c.y, pal.secondary, c.x + arcR, c.y, false));
        g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float br = r * 0.66f;
    g.setGradientFill (juce::ColourGradient (pal.body.brighter (0.2f), c.x, c.y - br, pal.bg, c.x, c.y + br, false));
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (pal.primary.withAlpha (0.35f));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.2f);

    const float ir = br * 0.55f;
    g.setColour (pal.bg);
    g.fillEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f);
    g.setColour (pal.primary.withAlpha (0.2f));
    g.drawEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f, 1.0f);

    const float dotR = juce::jmax (2.5f, br * 0.07f);
    const float dr = br * 0.82f;
    const float dx = c.x + std::sin (angle) * dr, dy = c.y - std::cos (angle) * dr;
    g.setColour (pal.secondary.withAlpha (0.3f));
    g.fillEllipse (dx - dotR * 2.0f, dy - dotR * 2.0f, dotR * 4.0f, dotR * 4.0f);
    g.setColour (pal.secondary);
    g.fillEllipse (dx - dotR, dy - dotR, dotR * 2.0f, dotR * 2.0f);
}

void NeonLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const bool sky = s.getProperties()["tint"].toString() == "sky";
    const auto c1 = sky ? Theme::sky : pal.primary;
    const auto c2 = sky ? Theme::sky : pal.secondary;
    const float cy = (float) y + (float) h * 0.5f;
    juce::Rectangle<float> track ((float) x + 4.0f, cy - 4.0f, (float) w - 8.0f, 8.0f);

    g.setColour (pal.track);
    g.fillRoundedRectangle (track, 4.0f);

    auto fillR = track.withRight (juce::jlimit (track.getX(), track.getRight(), pos));
    g.setColour (c2.withAlpha (0.18f));
    g.fillRoundedRectangle (fillR.expanded (0.0f, 4.0f), 8.0f);
    g.setGradientFill (juce::ColourGradient (c1, track.getX(), 0.0f, c2, track.getRight(), 0.0f, false));
    g.fillRoundedRectangle (fillR, 4.0f);

    g.setColour (c2.withAlpha (0.3f));
    g.fillEllipse (pos - 14.0f, cy - 14.0f, 28.0f, 28.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (pos - 7.0f, cy - 7.0f, 14.0f, 14.0f);
}

void NeonLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& btn, bool, bool)
{
    auto b = btn.getLocalBounds().toFloat().reduced (3.0f);
    const bool on = btn.getToggleState();

    if (btn.getComponentID() == "listen")   // auriculares
    {
        const auto c = b.getCentre();
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.34f;
        if (on)
        {
            g.setColour (Theme::sky.withAlpha (0.25f));
            g.fillEllipse (c.x - r * 2.0f, c.y - r * 2.0f, r * 4.0f, r * 4.0f);
        }
        g.setColour (on ? Theme::sky : pal.dim);
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath (arc, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillRoundedRectangle (c.x - r - 3.0f, c.y - 1.0f, 6.0f, r * 0.95f, 2.0f);
        g.fillRoundedRectangle (c.x + r - 3.0f, c.y - 1.0f, 6.0f, r * 0.95f, 2.0f);
        return;
    }

    neonFill (g, b, b.getHeight() * 0.5f, on, pal);
    g.setColour (on ? pal.onText : pal.dim);
    g.setFont (boldFont (13.0f));
    g.drawText (btn.getButtonText(), b, juce::Justification::centred);
}

// ------------------------------------------------------------------ PillButton
PillButton::PillButton (const juce::String& text, juce::Colour acc, int arr, bool led, const Palette& p)
    : juce::Button (text), label (text), accent (acc), arrow (arr), hasLed (led), pal (p)
{
}

void PillButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto full = getLocalBounds().toFloat();
    const float pillH = hasLed ? 42.0f : full.getHeight();
    auto b = juce::Rectangle<float> (full.getX(), full.getY(), full.getWidth(), pillH).reduced (2.0f);
    const float rad = b.getHeight() * 0.5f;

    g.setColour (pal.panel);
    g.fillRoundedRectangle (b, rad);
    g.setColour (accent.withAlpha (down ? 0.35f : (over ? 0.22f : 0.14f)));
    g.fillRoundedRectangle (b, rad);
    g.setColour (accent);
    g.drawRoundedRectangle (b, rad, 1.5f);

    if (hasLed)
    {
        g.setColour (ledOn ? accent : pal.dim.withAlpha (0.6f));
        g.fillEllipse (b.getX() + 17.5f, b.getCentreY() - 4.5f, 9.0f, 9.0f);
    }

    juce::Path ch;
    if (arrow < 0)
    {
        const float cx = b.getX() + 22.0f, cy = b.getCentreY();
        ch.startNewSubPath (cx + 4.0f, cy - 7.0f); ch.lineTo (cx - 3.0f, cy); ch.lineTo (cx + 4.0f, cy + 7.0f);
    }
    else if (arrow > 0)
    {
        const float cx = b.getRight() - 22.0f, cy = b.getCentreY();
        ch.startNewSubPath (cx - 4.0f, cy - 7.0f); ch.lineTo (cx + 3.0f, cy); ch.lineTo (cx - 4.0f, cy + 7.0f);
    }
    if (! ch.isEmpty())
    {
        g.setColour (accent);
        g.strokePath (ch, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    auto textArea = b.withTrimmedLeft (arrow < 0 ? 36.0f : (hasLed ? 32.0f : 0.0f))
                     .withTrimmedRight (arrow > 0 ? 32.0f : 0.0f);
    g.setColour (pal.text);
    g.setFont (boldFont (14.0f));
    g.drawText (label, textArea, juce::Justification::centred);

    if (hasLed)
    {
        g.setFont (boldFont (11.0f));
        g.setColour (ledOn ? accent : pal.dim);
        g.drawText (ledOn ? "ACTIVA" : "APAGADA", juce::Rectangle<float> (full.getX(), pillH + 2.0f, full.getWidth(), 14.0f),
                    juce::Justification::centred);
    }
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
        neonFill (g, cell, cell.getHeight() * 0.5f, on, Theme::sidechain);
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
ShapePanel::ShapePanel (OdStartProcessor& p)
    : proc (p), param (*p.apvts.getParameter ("shape")),
      attach (param, [this] (float v) { selected = juce::roundToInt (v); repaint(); }, nullptr)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&param))
        names = c->choices;
    attach.sendInitialUpdate();
    startTimerHz (10);
}

void ShapePanel::setShape (int i)
{
    presetName = {};
    proc.applyPreset (i);
    attach.setValueAsCompleteGesture ((float) i);
}

void ShapePanel::askSaveName()
{
    auto* w = new juce::AlertWindow ("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", presetName.isNotEmpty() ? presetName : juce::String ("Mi preset"));
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<ShapePanel> safe (this);
    w->enterModalState (true,
                        juce::ModalCallbackFunction::create ([safe, w] (int result)
                        {
                            if (result == 1 && safe != nullptr)
                            {
                                const auto name = w->getTextEditorContents ("name").trim();
                                if (name.isNotEmpty())
                                {
                                    safe->proc.savePreset (name);
                                    safe->presetName = name;
                                    safe->repaint();
                                }
                            }
                        }),
                        true);
}

void ShapePanel::showPresetMenu()
{
    const auto files = proc.getPresetFiles();
    juce::PopupMenu m;
    if (files.isEmpty())
        m.addItem (1, "(no hay presets guardados)", false);
    else
        for (int i = 0; i < files.size(); ++i)
            m.addItem (100 + i, files[i].getFileNameWithoutExtension());

    juce::Component::SafePointer<ShapePanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                     [safe, files] (int r)
                     {
                         if (r >= 100 && safe != nullptr && (r - 100) < files.size())
                             if (safe->proc.loadPresetFile (files[r - 100]))
                             {
                                 safe->presetName = files[r - 100].getFileNameWithoutExtension();
                                 safe->repaint();
                             }
                     });
}

void ShapePanel::resized()
{
    auto r = getLocalBounds();
    auto nav = r.removeFromTop (30);
    saveRect = nav.removeFromLeft (66).reduced (2, 0);
    prevRect = nav.removeFromLeft (54).reduced (2, 0);
    nextRect = nav.removeFromRight (54).reduced (2, 0);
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
    const bool custom = proc.customCurve.load();

    // SAVE (pequeno, a la izquierda)
    {
        auto b = saveRect.toFloat();
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (Theme::sky);
        g.drawRoundedRectangle (b, 8.0f, 1.5f);
        const float ix = b.getX() + 11.0f, iy = b.getCentreY() - 7.5f;
        g.drawRoundedRectangle (ix, iy, 15.0f, 15.0f, 2.5f, 1.8f);
        g.fillRect (ix + 3.0f, iy, 8.0f, 5.0f);
        g.drawRoundedRectangle (ix + 4.0f, iy + 9.0f, 7.0f, 6.0f, 1.0f, 1.4f);
        g.setFont (boldFont (12.0f));
        g.setColour (Theme::skyLight);
        g.drawText ("SAVE", juce::Rectangle<float> (b.getX() + 30.0f, b.getY(), b.getWidth() - 32.0f, b.getHeight()),
                    juce::Justification::centredLeft);
    }

    // flechas pequenas
    for (int k = 0; k < 2; ++k)
    {
        auto b = (k == 0 ? prevRect : nextRect).toFloat();
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (Theme::dim.withAlpha (0.45f));
        g.drawRoundedRectangle (b, 8.0f, 1.2f);
        const auto c = b.getCentre();
        const float dir = (k == 0) ? -1.0f : 1.0f;
        juce::Path ch;
        ch.startNewSubPath (c.x - dir * 3.0f, c.y - 7.0f);
        ch.lineTo (c.x + dir * 3.0f, c.y);
        ch.lineTo (c.x - dir * 3.0f, c.y + 7.0f);
        g.setColour (Theme::accent);
        g.strokePath (ch, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const juce::String label = presetName.isNotEmpty() ? presetName.toUpperCase()
                                                       : (custom ? juce::String ("CUSTOM") : names[selected].toUpperCase());
    g.setFont (boldFont (14.0f));
    g.setColour (Theme::accent2.withAlpha (0.25f));
    g.drawText (label, nameRect.expanded (1, 1), juce::Justification::centred);
    g.setColour (Theme::text);
    g.drawText (label, nameRect, juce::Justification::centred);

    for (int i = 0; i < 16; ++i)
    {
        auto cell = cellRects[i].toFloat();
        const bool on = (! custom && presetName.isEmpty() && i == selected);
        neonFill (g, cell, 9.0f, on, Theme::sidechain);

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
    if (saveRect.contains (pt)) { askSaveName(); return; }
    if (prevRect.contains (pt)) { step (-1); return; }
    if (nextRect.contains (pt)) { step (1); return; }
    if (nameRect.contains (pt)) { showPresetMenu(); return; }
    for (int i = 0; i < 16; ++i)
        if (cellRects[i].contains (pt)) { setShape (i); return; }
}

// ------------------------------------------------------------------ CurveView (editable)
juce::Point<float> CurveView::toScreen (juce::Point<float> p) const
{
    const auto b = area();
    return { b.getX() + p.x * b.getWidth(), b.getBottom() - p.y * b.getHeight() };
}

juce::Point<float> CurveView::toNorm (juce::Point<float> s) const
{
    const auto b = area();
    return { juce::jlimit (0.0f, 1.0f, (s.x - b.getX()) / b.getWidth()),
             juce::jlimit (0.0f, 1.0f, (b.getBottom() - s.y) / b.getHeight()) };
}

int CurveView::hitNode (juce::Point<float> s) const
{
    for (size_t i = 0; i < nodes.size(); ++i)
        if (toScreen (nodes[i]).getDistanceFrom (s) < 11.0f)
            return (int) i;
    return -1;
}

void CurveView::timerCallback()
{
    if (dragIndex < 0)
        nodes = proc.getCurveNodes();
    repaint();
}

void CurveView::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.position;
    int idx = hitNode (pos);

    if (e.mods.isPopupMenu())
    {
        if (idx > 0 && idx < (int) nodes.size() - 1)
        {
            nodes.erase (nodes.begin() + idx);
            proc.setCurveNodes (nodes, true);
            nodes = proc.getCurveNodes();
        }
        return;
    }

    if (idx < 0)
    {
        if (nodes.size() >= 24 || ! area().expanded (8.0f).contains (pos)) return;
        const auto np = toNorm (pos);
        size_t at = 0;
        while (at < nodes.size() && nodes[at].x < np.x) ++at;
        if (at == 0 || at >= nodes.size()) return;
        nodes.insert (nodes.begin() + (long) at, np);
        idx = (int) at;
        proc.setCurveNodes (nodes, true);
        nodes = proc.getCurveNodes();
    }
    dragIndex = idx;
}

void CurveView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragIndex < 0 || dragIndex >= (int) nodes.size()) return;
    auto np = toNorm (e.position);
    const int last = (int) nodes.size() - 1;
    const size_t di = (size_t) dragIndex;

    if (dragIndex == 0 || dragIndex == last)
        np.x = nodes[di].x;
    else
    {
        const float lo = nodes[di - 1].x + 0.01f, hi = nodes[di + 1].x - 0.01f;
        np.x = (lo > hi) ? nodes[di].x : juce::jlimit (lo, hi, np.x);
    }
    nodes[di] = np;
    proc.setCurveNodes (nodes, true);
    nodes = proc.getCurveNodes();
}

void CurveView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int idx = hitNode (e.position);
    if (idx > 0 && idx < (int) nodes.size() - 1)
    {
        nodes.erase (nodes.begin() + idx);
        proc.setCurveNodes (nodes, true);
        nodes = proc.getCurveNodes();
    }
    dragIndex = -1;
}

void CurveView::paint (juce::Graphics& g)
{
    auto full = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Theme::sidechain.panel2.brighter (0.05f), 0.0f, 0.0f, Theme::bg, 0.0f, full.getBottom(), false));
    g.fillRoundedRectangle (full, 14.0f);
    g.setColour (juce::Colour (0xff3a4f8a));
    g.drawRoundedRectangle (full.reduced (0.5f), 14.0f, 1.2f);

    const auto b = area();

    g.setColour (juce::Colour (0xff7a8fd6).withAlpha (0.16f));
    for (int i = 1; i < 4; ++i)
    {
        const float yy = b.getY() + b.getHeight() * (float) i / 4.0f;
        const float xx = b.getX() + b.getWidth() * (float) i / 4.0f;
        g.drawLine (b.getX(), yy, b.getRight(), yy, 1.0f);
        g.drawLine (xx, b.getY(), xx, b.getBottom(), 1.0f);
    }

    drawLiveWave (g, proc, b, Theme::sky.withAlpha (0.42f));

    const float depth = proc.apvts.getRawParameterValue ("depth")->load();

    auto buildPath = [&] (float d)
    {
        juce::Path p;
        const int n = juce::jmax (2, (int) b.getWidth());
        for (int i = 0; i <= n; ++i)
        {
            const float x = (float) i / (float) n;
            const float v = 1.0f - d * (1.0f - OdStartProcessor::evalNodes (nodes, x));
            const float px = b.getX() + x * b.getWidth();
            const float py = b.getBottom() - v * b.getHeight();
            if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        return p;
    };

    const juce::Path p = buildPath (1.0f);

    juce::Path fill (p);
    fill.lineTo (b.getRight(), b.getBottom());
    fill.lineTo (b.getX(), b.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (Theme::accent2.withAlpha (0.24f), 0.0f, b.getY(),
                                             Theme::accent.withAlpha (0.0f), 0.0f, b.getBottom(), false));
    g.fillPath (fill);

    for (int i = 4; i >= 1; --i)
    {
        g.setColour (Theme::accent.withAlpha (0.07f));
        g.strokePath (p, juce::PathStrokeType (2.5f + (float) i * 3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setGradientFill (juce::ColourGradient (Theme::accent, b.getX(), 0.0f, Theme::accent2, b.getRight(), 0.0f, false));
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (depth < 0.99f)
    {
        g.setColour (Theme::text.withAlpha (0.6f));
        g.strokePath (buildPath (depth), juce::PathStrokeType (1.6f));
    }

    for (size_t i = 0; i < nodes.size(); ++i)
    {
        const auto s = toScreen (nodes[i]);
        if ((int) i == dragIndex)
        {
            g.setColour (Theme::accent2.withAlpha (0.35f));
            g.fillEllipse (s.x - 12.0f, s.y - 12.0f, 24.0f, 24.0f);
        }
        g.setColour (Theme::bg);
        g.fillEllipse (s.x - 6.0f, s.y - 6.0f, 12.0f, 12.0f);
        g.setColour (juce::Colours::white);
        g.drawEllipse (s.x - 6.0f, s.y - 6.0f, 12.0f, 12.0f, 2.0f);
    }

    const float ph = juce::jlimit (0.0f, 1.0f, proc.uiPhase.load());
    const float cx = b.getX() + ph * b.getWidth();
    g.setColour (Theme::skyLight.withAlpha (0.4f));
    g.drawLine (cx, b.getY(), cx, b.getBottom(), 1.2f);
    const float cy = b.getBottom() - OdStartProcessor::evalNodes (nodes, ph) * b.getHeight();
    g.setColour (Theme::sky.withAlpha (0.3f));
    g.fillEllipse (cx - 11.0f, cy - 11.0f, 22.0f, 22.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (cx - 4.5f, cy - 4.5f, 9.0f, 9.0f);
}

// ------------------------------------------------------------------ WaveStrip
void WaveStrip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.0f, 4.0f);
    g.setColour (Theme::sky.withAlpha (0.5f));
    g.drawLine (b.getX(), b.getCentreY(), b.getRight(), b.getCentreY(), 1.0f);
    drawLiveWave (g, proc, b, Theme::sky.withAlpha (0.6f));

    const float cx = b.getX() + juce::jlimit (0.0f, 1.0f, proc.uiPhase.load()) * b.getWidth();
    g.setColour (Theme::accent.withAlpha (0.9f));
    g.drawLine (cx, b.getY(), cx, b.getBottom(), 2.0f);
}

// ------------------------------------------------------------------ KeyBadge
KeyBadge::KeyBadge (OdStartProcessor& p) : proc (p)
{
    startTimer (700);
}

void KeyBadge::analyse()
{
    const int N = OdStartProcessor::keyBufSize;
    const int p = proc.keyPos.load();

    float energy = 0.0f;
    for (int i = 0; i < N; ++i)
    {
        const float s = proc.keyBuf[(size_t) ((p + i) & (N - 1))];
        fftData[(size_t) i] = s;
        energy += s * s;
    }
    const float rms = std::sqrt (energy / (float) N);
    if (rms < 0.003f)
    {
        if (++silentCount >= 3 && bestKey != -1)
        {
            bestKey = -1;
            text = "--";
            chroma.fill (0.0f);
            repaint();
        }
        return;
    }
    silentCount = 0;

    window.multiplyWithWindowingTable (fftData.data(), (size_t) N);
    std::fill (fftData.begin() + N, fftData.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const double sr = proc.getSR();
    std::array<float, 12> c {};
    for (int bin = 1; bin < N / 2; ++bin)
    {
        const double f = (double) bin * sr / (double) N;
        if (f < 65.0) continue;
        if (f > 2000.0) break;
        const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
        const double r = std::round (midi);
        if (std::abs (midi - r) > 0.35) continue;
        const int pc = (((int) r) % 12 + 12) % 12;
        c[(size_t) pc] += std::sqrt (fftData[(size_t) bin]);
    }

    float total = 0.0f;
    for (auto v : c) total += v;
    if (total <= 0.0f) return;
    for (size_t i = 0; i < 12; ++i)
        chroma[i] = chroma[i] * 0.5f + (c[i] / total) * 0.5f;

    static const float maj[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float mnr[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    auto corr = [this] (const float* prof, int tonic) -> float
    {
        float mx = 0.0f, my = 0.0f;
        for (int i = 0; i < 12; ++i) { mx += chroma[(size_t) ((i + tonic) % 12)]; my += prof[i]; }
        mx /= 12.0f; my /= 12.0f;
        float num = 0.0f, dx = 0.0f, dy = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            const float a = chroma[(size_t) ((i + tonic) % 12)] - mx, bb = prof[i] - my;
            num += a * bb; dx += a * a; dy += bb * bb;
        }
        return (dx > 0.0f && dy > 0.0f) ? num / std::sqrt (dx * dy) : 0.0f;
    };

    float best = -2.0f;
    int bk = -1;
    for (int t = 0; t < 12; ++t)
    {
        const float sM = corr (maj, t), sm = corr (mnr, t);
        if (sM > best) { best = sM; bk = t; }
        if (sm > best) { best = sm; bk = 12 + t; }
    }

    if (bestKey < 0 || bk == bestKey)
        bestKey = bk;
    else
    {
        const float cur = (bestKey < 12) ? corr (maj, bestKey) : corr (mnr, bestKey - 12);
        if (best > cur + 0.04f) bestKey = bk;
    }

    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    text = (bestKey < 12) ? juce::String (names[bestKey]) : juce::String (names[bestKey - 12]) + "m";
    repaint();
}

void KeyBadge::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (3.0f, 2.0f);
    g.setColour (Theme::panel);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (Theme::sky.withAlpha (bestKey >= 0 ? 0.95f : 0.45f));
    g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);

    g.setFont (boldFont (11.0f));
    g.setColour (Theme::skyDim);
    g.drawText ("KEY", juce::Rectangle<float> (b.getX() + 14.0f, b.getY(), 34.0f, b.getHeight()), juce::Justification::centredLeft);

    g.setFont (boldFont (19.0f));
    g.setColour (bestKey >= 0 ? Theme::skyLight : Theme::skyDim);
    g.drawText (text, juce::Rectangle<float> (b.getX() + 46.0f, b.getY(), b.getWidth() - 54.0f, b.getHeight()), juce::Justification::centred);
}

// ------------------------------------------------------------------ MainPanel (sidechain)
MainPanel::MainPanel (OdStartProcessor& p)
    : proc (p), curve (p),
      lengthPills (p.apvts, "length", juce::StringArray { "1/8", "1/4", "1/2", "1/1" }),
      modePills   (p.apvts, "mode",   juce::StringArray { "SYNC", "AUDIO" }),
      keyBadge (p), shapePanel (p),
      texLed (*p.apvts.getParameter ("texture"), [this] (float v) { texBtn.setLed (v > 0.5f); }, nullptr)
{
    setLookAndFeel (&laf);

    addAndMakeVisible (curve);
    addAndMakeVisible (lengthPills);
    addAndMakeVisible (modePills);
    addAndMakeVisible (keyBadge);
    addAndMakeVisible (shapePanel);

    mix.setName ("mix");
    setupKnob (mix,   nullptr, "");
    setupKnob (depth, &lDepth, "DEPTH");

    xover.setSliderStyle (juce::Slider::LinearHorizontal);
    xover.setTextBoxStyle (juce::Slider::TextBoxRight, false, 74, 22);
    xover.getProperties().set ("tint", "sky");
    addAndMakeVisible (xover);

    addAndMakeVisible (band);
    listen.setComponentID ("listen");
    addAndMakeVisible (listen);

    addAndMakeVisible (texBtn);
    texBtn.onClick = [this] { if (onOpenTexture) onOpenTexture(); };
    texLed.sendInitialUpdate();

    auto& a = proc.apvts;
    aMix    = std::make_unique<SA> (a, "mix", mix);
    aDepth  = std::make_unique<SA> (a, "depth", depth);
    aXover  = std::make_unique<SA> (a, "xover", xover);
    aBand   = std::make_unique<BA> (a, "band", band);
    aListen = std::make_unique<BA> (a, "listen", listen);

    auto pct = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    auto fromPct = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue() / 100.0; };
    mix.textFromValueFunction   = [pct] (double v) { return "MIX " + pct (v); };
    mix.valueFromTextFunction   = fromPct;
    depth.textFromValueFunction = pct;
    depth.valueFromTextFunction = fromPct;
    xover.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + " Hz"; };
    xover.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue(); };
    mix.updateText(); depth.updateText(); xover.updateText();

    band.onStateChange = [this]
    {
        const float al = band.getToggleState() ? 1.0f : 0.4f;
        xover.setAlpha (al);
        listen.setAlpha (al);
    };
    band.onStateChange();
}

void MainPanel::setupKnob (juce::Slider& s, juce::Label* l, const juce::String& name)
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

void MainPanel::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (Theme::bgTop, 0.0f, 0.0f, Theme::bg, 0.0f, (float) getHeight(), false));
    g.fillAll();

    drawGraffitiTitle (g, { 22.0f, 14.0f, 270.0f, 84.0f });

    g.setFont (boldFont (11.0f));
    g.setColour (Theme::accent);
    g.drawText ("VOLUME SHAPER", juce::Rectangle<float> (26.0f, 90.0f, 200.0f, 14.0f), juce::Justification::centredLeft);
}

void MainPanel::resized()
{
    auto r = getLocalBounds().reduced (22);
    auto left = r.removeFromLeft (270);
    r.removeFromLeft (22);

    auto topRow = r.removeFromTop (38);
    lengthPills.setBounds (topRow.removeFromLeft (250));
    modePills.setBounds (topRow.removeFromRight (170));
    topRow.removeFromRight (14);
    keyBadge.setBounds (topRow.removeFromRight (110));
    r.removeFromTop (10);
    shapePanel.setBounds (r.removeFromBottom (142));
    r.removeFromBottom (10);
    curve.setBounds (r);

    left.removeFromTop (88);
    mix.setBounds (left.removeFromTop (240));
    left.removeFromTop (6);
    auto bandRow = left.removeFromTop (38);
    band.setBounds (bandRow.removeFromLeft (90));
    bandRow.removeFromLeft (8);
    listen.setBounds (bandRow.removeFromLeft (44));
    xover.setBounds (left.removeFromTop (32));
    left.removeFromTop (8);

    auto depthCol = left.removeFromLeft (132);
    lDepth.setBounds (depthCol.removeFromTop (16));
    depth.setBounds (depthCol);

    left.removeFromLeft (6);
    texBtn.setBounds (left.removeFromTop (60).withTrimmedTop (10));
}

// ------------------------------------------------------------------ TexturePage
TexturePage::TexturePage (OdStartProcessor& p)
    : proc (p), wave (p)
{
    setLookAndFeel (&laf);

    addAndMakeVisible (backBtn);
    backBtn.onClick = [this] { if (onBack) onBack(); };
    addAndMakeVisible (wave);
    addAndMakeVisible (onBtn);
    addAndMakeVisible (satBtn);
    addAndMakeVisible (crushBtn);
    addAndMakeVisible (followBtn);

    setupKnob (intensity, false);
    setupKnob (texMix, false);
    setupKnob (drive, true);
    setupKnob (bits, true);
    setupKnob (rate, true);

    setupLabel (lInt, "INTENSITY");
    setupLabel (lMixL, "MIX");
    setupLabel (lDrive, "DRIVE");
    setupLabel (lBits, "BITS");
    setupLabel (lRate, "RATE");

    auto& a = proc.apvts;
    aInt    = std::make_unique<SA> (a, "texamt", intensity);
    aMix    = std::make_unique<SA> (a, "texmix", texMix);
    aDrive  = std::make_unique<SA> (a, "satdrive", drive);
    aBits   = std::make_unique<SA> (a, "crushbits", bits);
    aRate   = std::make_unique<SA> (a, "crushrate", rate);
    aOn     = std::make_unique<BA> (a, "texture", onBtn);
    aSat    = std::make_unique<BA> (a, "sat", satBtn);
    aCrush  = std::make_unique<BA> (a, "crush", crushBtn);
    aFollow = std::make_unique<BA> (a, "texfollow", followBtn);

    auto pct = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    auto fromNum = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue(); };
    drive.textFromValueFunction = pct;
    drive.valueFromTextFunction = [fromNum] (const juce::String& t) { return fromNum (t) / 100.0; };
    bits.textFromValueFunction  = [] (double v) { return juce::String (juce::roundToInt (12.0 - v * 9.0)) + " bit"; };
    bits.valueFromTextFunction  = [fromNum] (const juce::String& t) { return juce::jlimit (0.0, 1.0, (12.0 - fromNum (t)) / 9.0); };
    rate.textFromValueFunction  = [] (double v) { return "1/" + juce::String (1 + juce::roundToInt (v * 15.0)); };
    rate.valueFromTextFunction  = [fromNum] (const juce::String& t) { return juce::jlimit (0.0, 1.0, (fromNum (t) - 1.0) / 15.0); };
    drive.updateText(); bits.updateText(); rate.updateText();

    onBtn.onStateChange = [this] { updateDim(); };
    updateDim();
}

void TexturePage::setupKnob (juce::Slider& s, bool withText)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (withText ? juce::Slider::TextBoxBelow : juce::Slider::NoTextBox, false, 110, 24);
    addAndMakeVisible (s);
}

void TexturePage::setupLabel (juce::Label& l, const juce::String& t)
{
    l.setText (t, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (boldFont (11.0f));
    l.setColour (juce::Label::textColourId, Theme::texture.dim);
    addAndMakeVisible (l);
}

void TexturePage::updateDim()
{
    const float al = onBtn.getToggleState() ? 1.0f : 0.4f;
    for (auto* c : std::initializer_list<juce::Component*> { &satBtn, &crushBtn, &followBtn, &intensity, &texMix,
                                                              &drive, &bits, &rate })
        c->setAlpha (al);
}

void TexturePage::paint (juce::Graphics& g)
{
    const auto& P = Theme::texture;
    g.setGradientFill (juce::ColourGradient (P.bgTop, 0.0f, 0.0f, P.bg, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // titulo
    g.setFont (italicFont (30.0f));
    g.setColour (Theme::accent);
    g.drawText ("TEXTURAS", juce::Rectangle<int> (303, 12, 300, 38), juce::Justification::centred);
    g.setColour (juce::Colours::white);
    g.drawText ("TEXTURAS", juce::Rectangle<int> (300, 9, 300, 38), juce::Justification::centred);

    auto panel = [&] (juce::Rectangle<float> r, float alpha)
    {
        g.setColour (P.panel.withAlpha (alpha));
        g.fillRoundedRectangle (r, 14.0f);
        g.setColour (P.border.withAlpha (alpha));
        g.drawRoundedRectangle (r.reduced (0.5f), 14.0f, 1.2f);
    };
    panel ({ 22.0f, 56.0f, 856.0f, 72.0f }, 1.0f);
    panel ({ 22.0f, 136.0f, 420.0f, 276.0f }, 1.0f);
    panel ({ 458.0f, 136.0f, 420.0f, 276.0f }, 1.0f);

    g.setFont (boldFont (14.0f));
    g.setColour (P.text);
    g.drawText ("SATURATION", juce::Rectangle<int> (40, 150, 240, 28), juce::Justification::centredLeft);
    g.drawText ("CRUSH", juce::Rectangle<int> (476, 150, 240, 28), juce::Justification::centredLeft);

    g.setFont (boldFont (12.0f));
    g.setColour (P.dim);
    g.drawText ("La textura aparece donde la curva baja el volumen.", juce::Rectangle<int> (228, 424, 560, 34),
                juce::Justification::centredLeft);

    // proximamente
    const char* names[4] = { "GLITCH", "REVERB", "DELAY", "FILTER" };
    const juce::String soon (juce::CharPointer_UTF8 ("PR\xc3\x93XIMAMENTE"));
    for (int i = 0; i < 4; ++i)
    {
        const float x = 22.0f + (float) i * 217.0f;
        panel ({ x, 472.0f, 205.0f, 86.0f }, 0.55f);
        g.setFont (boldFont (14.0f));
        g.setColour (P.dim);
        g.drawText (names[i], juce::Rectangle<float> (x + 16.0f, 488.0f, 170.0f, 22.0f), juce::Justification::centredLeft);
        g.setFont (boldFont (11.0f));
        g.setColour (Theme::accent.withAlpha (0.8f));
        g.drawText (soon, juce::Rectangle<float> (x + 16.0f, 516.0f, 170.0f, 18.0f), juce::Justification::centredLeft);
    }
}

void TexturePage::resized()
{
    backBtn.setBounds (22, 12, 150, 34);
    onBtn.setBounds (758, 12, 120, 34);

    intensity.setBounds (28, 60, 60, 52);
    lInt.setBounds (14, 111, 88, 14);
    texMix.setBounds (812, 60, 60, 52);
    lMixL.setBounds (810, 111, 64, 14);
    wave.setBounds (116, 60, 680, 64);

    satBtn.setBounds (442 - 16 - 62, 148, 62, 30);
    lDrive.setBounds (122, 178, 220, 16);
    drive.setBounds (122, 194, 220, 210);

    crushBtn.setBounds (878 - 16 - 62, 148, 62, 30);
    lBits.setBounds (478, 178, 170, 16);
    bits.setBounds (478, 194, 170, 210);
    lRate.setBounds (688, 178, 170, 16);
    rate.setBounds (688, 194, 170, 210);

    followBtn.setBounds (22, 424, 196, 34);
}

// ------------------------------------------------------------------ Editor
OdStartEditor::OdStartEditor (OdStartProcessor& p)
    : juce::AudioProcessorEditor (p), sidePage (p), texPage (p)
{
    addChildComponent (sidePage);
    addChildComponent (texPage);
    for (auto* page : std::initializer_list<juce::Component*> { &sidePage, &texPage })
    {
        page->setBounds (0, 0, 900, 580);
        page->setTransform (juce::AffineTransform::scale (0.8f));
    }
    sidePage.onOpenTexture = [this] { showTexture (true); };
    texPage.onBack = [this] { showTexture (false); };
    showTexture (false);
    setSize (720, 464);
}

void OdStartEditor::showTexture (bool show)
{
    sidePage.setVisible (! show);
    texPage.setVisible (show);
}
