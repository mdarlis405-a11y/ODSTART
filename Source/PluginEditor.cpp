#include "PluginEditor.h"
#include "ThinFont.h"

static_assert (OdStartProcessor::keyBufSize == 32768, "El detector de tonalidad usa una FFT de orden 15");

static juce::Font boldFont (float h) { return juce::Font (juce::FontOptions (h, juce::Font::bold)); }

static void neonFill (juce::Graphics& g, juce::Rectangle<float> b, float rad, bool on, const Palette& p)
{
    // estilo "hardware": rectangulo de esquinas suaves, borde fino y una barra de luz abajo cuando esta activo
    rad = juce::jmin (rad, 7.0f);
    g.setColour (on ? p.primary.withAlpha (0.10f) : p.panel);
    g.fillRoundedRectangle (b, rad);
    g.setColour (on ? p.primary.withAlpha (0.85f) : p.dim.withAlpha (0.32f));
    g.drawRoundedRectangle (b.reduced (0.5f), rad, 1.0f);
    if (on)
    {
        const float x0 = b.getX() + b.getWidth() * 0.22f, x1 = b.getRight() - b.getWidth() * 0.22f, y = b.getBottom() - 3.5f;
        g.setColour (p.secondary.withAlpha (0.25f));
        g.fillRoundedRectangle (x0 - 3.0f, y - 2.5f, x1 - x0 + 6.0f, 6.0f, 3.0f);
        g.setGradientFill (juce::ColourGradient (p.primary, x0, 0.0f, p.secondary, x1, 0.0f, false));
        g.fillRoundedRectangle (x0, y - 0.5f, x1 - x0, 2.0f, 1.0f);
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

// Titulo con letra fina y normal (trazos), con un brillo suave
static const ThinGlyph* findGlyph (juce::juce_wchar c)
{
    for (int i = 0; i < numThinGlyphs; ++i)
        if ((juce::juce_wchar) thinGlyphs[i].c == c) return &thinGlyphs[i];
    return nullptr;
}

static void drawThinTitle (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r,
                           bool centred, juce::Colour glow, float stretch = 1.0f, float gap = 0.42f)
{
    const float space = 0.55f + (gap - 0.42f);
    float units = 0.0f;
    for (auto ch : text)
    {
        if (ch == ' ') units += space;
        else if (auto* gl = findGlyph (ch)) units += gl->w * stretch + gap;
    }
    units -= gap;
    if (units <= 0.0f) return;

    const float h = juce::jmin (r.getHeight(), r.getWidth() / units);
    const float totalW = units * h;
    float x = centred ? r.getX() + (r.getWidth() - totalW) * 0.5f : r.getX();
    const float y = r.getY() + (r.getHeight() - h) * 0.5f;

    juce::Path p;
    for (auto ch : text)
    {
        if (ch == ' ') { x += space * h; continue; }
        auto* gl = findGlyph (ch);
        if (gl == nullptr) continue;
        for (int s = 0; s < gl->numStrokes; ++s)
        {
            const auto& st = gl->strokes[s];
            for (int k = 0; k < st.n; ++k)
            {
                const float px = x + st.pts[2 * k] * h * stretch, py = y + st.pts[2 * k + 1] * h;
                if (k == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
            }
        }
        x += (gl->w * stretch + gap) * h;
    }

    const float th = juce::jmax (1.3f, h * 0.06f);
    g.setColour (glow.withAlpha (0.10f));
    g.strokePath (p, juce::PathStrokeType (th + 6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (glow.withAlpha (0.22f));
    g.strokePath (p, juce::PathStrokeType (th + 2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white.withAlpha (0.96f));
    g.strokePath (p, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
    const auto n = s.getName();
    l->setFont (boldFont (n == "mix" ? 20.0f : (n == "small" ? 11.0f : 13.0f)));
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
    const float thick = juce::jmax (3.0f, r * 0.09f);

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
            g.setColour (pal.primary.withAlpha (0.04f));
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

    const float dotR = juce::jmax (2.0f, br * 0.07f);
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
    if (s.getName() == "drywet")
    {
        // control ancho y elegante: carril de cristal con marcas finas y un cursor vertical
        auto tr = juce::Rectangle<float> ((float) x + 6.0f, (float) y + (float) h * 0.5f - 11.0f, (float) w - 12.0f, 22.0f);
        g.setColour (juce::Colour (0xff040607));
        g.fillRoundedRectangle (tr, 8.0f);
        auto fill = tr.withRight (juce::jlimit (tr.getX() + 4.0f, tr.getRight(), pos));
        g.setGradientFill (juce::ColourGradient (pal.primary.withAlpha (0.20f), tr.getX(), 0.0f, Theme::sky.withAlpha (0.55f), tr.getRight(), 0.0f, false));
        g.fillRoundedRectangle (fill, 8.0f);
        g.setColour (pal.dim.withAlpha (0.35f));
        for (int k = 1; k < 20; ++k)
        {
            const float tx = tr.getX() + tr.getWidth() * (float) k / 20.0f;
            const float th = (k % 5 == 0) ? 7.0f : 3.5f;
            g.drawLine (tx, tr.getBottom() - 2.0f - th, tx, tr.getBottom() - 2.0f, 1.0f);
        }
        g.setColour (pal.border.withAlpha (0.9f));
        g.drawRoundedRectangle (tr.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (Theme::sky.withAlpha (0.25f));
        g.fillRoundedRectangle (pos - 6.0f, tr.getY() - 6.0f, 12.0f, tr.getHeight() + 12.0f, 6.0f);
        g.setColour (juce::Colour (0xffffffff));
        g.fillRoundedRectangle (pos - 2.5f, tr.getY() - 5.0f, 5.0f, tr.getHeight() + 10.0f, 2.5f);
        return;
    }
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
    g.setFont (boldFont (b.getHeight() < 24.0f ? 10.5f : 13.0f));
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
    const float pillH = hasLed ? 40.0f : full.getHeight();
    auto b = juce::Rectangle<float> (full.getX(), full.getY(), full.getWidth(), pillH).reduced (2.0f);
    const float rad = 8.0f;

    g.setColour (pal.panel);
    g.fillRoundedRectangle (b, rad);
    g.setColour (accent.withAlpha (down ? 0.22f : (over ? 0.12f : 0.0f)));
    g.fillRoundedRectangle (b, rad);
    g.setColour (accent.withAlpha (0.7f));
    g.drawRoundedRectangle (b.reduced (0.5f), rad, 1.0f);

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
    g.setFont (boldFont (13.0f));
    g.drawText (label, textArea, juce::Justification::centred);

    if (hasLed)
    {
        // estado de las texturas, siempre visible debajo del boton
        g.setFont (boldFont (11.0f));
        g.setColour (ledOn ? accent : pal.dim);
        g.drawText (ledOn ? "ON" : "OFF",
                    juce::Rectangle<float> (full.getX(), pillH + 3.0f, full.getWidth(), 16.0f),
                    juce::Justification::centred);
    }
}

// ------------------------------------------------------------------ PillGroup
PillGroup::PillGroup (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::StringArray& l,
                      const Palette& p, float fs)
    : param (*apvts.getParameter (id)), labels (l), pal (p), fontSize (fs),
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
        neonFill (g, cell, cell.getHeight() * 0.5f, on, pal);
        g.setColour (on ? pal.onText : pal.text.withAlpha (0.65f));
        g.setFont (boldFont (fontSize));
        g.drawText (labels[i], cell, juce::Justification::centred);
    }
}

void PillGroup::mouseDown (const juce::MouseEvent& e)
{
    const int idx = juce::jlimit (0, labels.size() - 1, e.x * labels.size() / juce::jmax (1, getWidth()));
    attach.setValueAsCompleteGesture ((float) idx);
}

// ------------------------------------------------------------------ TabStrip
TabStrip::TabStrip (const juce::StringArray& l, const Palette& p, float fs, bool mom)
    : labels (l), pal (p), fontSize (fs), momentary (mom)
{
}

void TabStrip::setSelected (int i)
{
    selected = juce::jlimit (0, labels.size() - 1, i);
    repaint();
    if (onChange) onChange (selected);
}

void TabStrip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const int n = labels.size();
    const float cw = b.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        auto cell = juce::Rectangle<float> (b.getX() + (float) i * cw, b.getY(), cw, b.getHeight()).reduced (2.0f, 1.0f);
        const bool on = ! momentary && i == selected;
        neonFill (g, cell, cell.getHeight() * 0.5f, on, pal);

        const bool lit = isLit != nullptr && isLit (i);
        auto textR = cell;
        if (lit)
        {
            g.setColour (on ? juce::Colours::white : pal.secondary);
            g.fillEllipse (cell.getX() + 8.0f, cell.getCentreY() - 2.5f, 5.0f, 5.0f);
            textR = textR.withTrimmedLeft (8.0f);
        }
        g.setColour (on ? pal.onText : pal.text.withAlpha (0.7f));
        g.setFont (boldFont (fontSize));
        g.drawText (labels[i], textR, juce::Justification::centred);
    }
}

void TabStrip::mouseDown (const juce::MouseEvent& e)
{
    const int idx = juce::jlimit (0, labels.size() - 1, e.x * labels.size() / juce::jmax (1, getWidth()));
    if (momentary)
    {
        if (onChange) onChange (idx);
        return;
    }
    setSelected (idx);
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
    auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", presetName.isNotEmpty() ? presetName : juce::String ("My preset"));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<ShapePanel> safe (this);
    w->enterModalState (true,
                        juce::ModalCallbackFunction::create ([safe, w] (int result)
                        {
                            if (result == 1 && safe != nullptr)
                            {
                                const auto name = w->getTextEditorContents ("name").trim();
                                if (name.isNotEmpty())
                                {
                                    safe->proc.savePreset (name, 0);
                                    safe->presetName = name;
                                    safe->repaint();
                                }
                            }
                        }),
                        true);
}

void ShapePanel::showPresetMenu (juce::Rectangle<int> target)
{
    const auto files = proc.getPresetFiles (0);
    juce::PopupMenu m;
    m.addSectionHeader ("SAVED");
    if (files.isEmpty())
        m.addItem (1, "(nothing saved yet)", false);
    else
        for (int i = 0; i < files.size(); ++i)
            m.addItem (100 + i, files[i].getFileNameWithoutExtension());

    if (! files.isEmpty())
    {
        m.addSeparator();
        juce::PopupMenu del;
        for (int i = 0; i < files.size(); ++i)
            del.addItem (1000 + i, files[i].getFileNameWithoutExtension());
        m.addSubMenu ("Delete...", del);
    }

    juce::Component::SafePointer<ShapePanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (target)).withMinimumWidth (190),
                     [safe, files] (int r)
                     {
                         if (safe == nullptr) return;
                         if (r >= 1000 && (r - 1000) < files.size())
                         {
                             files[r - 1000].deleteFile();
                         }
                         else if (r >= 100 && (r - 100) < files.size())
                         {
                             if (safe->proc.loadPresetFile (files[r - 100], 0))
                             {
                                 safe->presetName = files[r - 100].getFileNameWithoutExtension();
                                 safe->repaint();
                             }
                         }
                     });
}

void ShapePanel::resized()
{
    auto r = getLocalBounds();
    auto nav = r.removeFromTop (30);
    saveRect = nav.removeFromLeft (66).reduced (2, 0);
    usbRect  = nav.removeFromLeft (40).reduced (2, 0);
    prevRect = nav.removeFromLeft (50).reduced (2, 0);
    nextRect = nav.removeFromRight (50).reduced (2, 0);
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

    // GUARDADOS (pendrive)
    {
        auto b = usbRect.toFloat();
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (Theme::sky);
        g.drawRoundedRectangle (b, 8.0f, 1.5f);

        const float ix = b.getCentreX() - 11.0f, iy = b.getCentreY() - 5.5f;
        g.drawRect (ix, iy + 2.0f, 7.0f, 7.0f, 1.4f);                           // conector
        g.fillRect (ix + 1.8f, iy + 4.0f, 1.6f, 1.6f);
        g.fillRect (ix + 4.2f, iy + 4.0f, 1.6f, 1.6f);
        g.drawRoundedRectangle (ix + 7.0f, iy, 15.0f, 11.0f, 2.5f, 1.6f);       // cuerpo
        g.fillEllipse (ix + 16.5f, iy + 4.0f, 3.0f, 3.0f);                      // agujero
    }

    // flechas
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
        const float sz = 7.0f;
        ch.startNewSubPath (c.x - dir * 3.0f, c.y - sz);
        ch.lineTo (c.x + dir * 3.0f, c.y);
        ch.lineTo (c.x - dir * 3.0f, c.y + sz);
        g.setColour (Theme::accent);
        g.strokePath (ch, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const juce::String label = presetName.isNotEmpty() ? presetName.toUpperCase()
                                                       : (custom ? juce::String ("CUSTOM") : names[juce::jlimit (0, names.size() - 1, selected)].toUpperCase());
    g.setFont (boldFont (14.0f));
    g.setColour (Theme::accent2.withAlpha (0.25f));
    g.drawText (label, nameRect.expanded (1, 1), juce::Justification::centred);
    g.setColour (Theme::text);
    g.drawText (label, nameRect, juce::Justification::centred);

    for (int i = 0; i < 16; ++i)
    {
        const int shapeIdx = gridShapes[i];
        auto cell = cellRects[i].toFloat();
        const bool on = (! custom && presetName.isEmpty() && shapeIdx == selected);
        neonFill (g, cell, 9.0f, on, Theme::sidechain);

        auto ic = cell.reduced (14.0f, 11.0f);
        juce::Path p;
        for (int s = 0; s <= 32; ++s)
        {
            const float x = (float) s / 32.0f;
            const float px = ic.getX() + x * ic.getWidth();
            const float py = ic.getBottom() - OdStartProcessor::curveShape (shapeIdx, x) * ic.getHeight();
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
    if (usbRect.contains (pt)) { showPresetMenu (usbRect); return; }
    if (prevRect.contains (pt)) { step (-1); return; }
    if (nextRect.contains (pt)) { step (1); return; }
    if (nameRect.contains (pt)) { showPresetMenu (nameRect); return; }
    for (int i = 0; i < 16; ++i)
        if (cellRects[i].contains (pt)) { setShape (gridShapes[i]); return; }
}

// ------------------------------------------------------------------ CurveView (editable)
CurveView::CurveView (OdStartProcessor& p, int w, bool tex)
    : proc (p), which (w), texStyle (tex)
{
    nodes = fetch();
    startTimerHz (30);
}

OdStartProcessor::Nodes CurveView::fetch() const
{
    return which == 0 ? proc.getCurveNodes() : proc.getTexNodes (which - 1);
}

void CurveView::store (const OdStartProcessor::Nodes& n)
{
    if (which == 0) proc.setCurveNodes (n, true);
    else            proc.setTexNodes (which - 1, n);
}

void CurveView::setWhich (int w)
{
    which = w;
    dragIndex = -1;
    nodes = fetch();
    repaint();
}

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
        nodes = fetch();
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
            store (nodes);
            nodes = fetch();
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
        store (nodes);
        nodes = fetch();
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
    store (nodes);
    nodes = fetch();
}

void CurveView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int idx = hitNode (e.position);
    if (idx > 0 && idx < (int) nodes.size() - 1)
    {
        nodes.erase (nodes.begin() + idx);
        store (nodes);
        nodes = fetch();
    }
    dragIndex = -1;
}

void CurveView::paint (juce::Graphics& g)
{
    const Palette& pal = texStyle ? Theme::texture : Theme::sidechain;
    const juce::Colour c1 = texStyle ? Theme::sky : Theme::accent;
    const juce::Colour c2 = texStyle ? Theme::accent : Theme::accent2;

    auto full = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (pal.panel2.brighter (0.05f), 0.0f, 0.0f, pal.bg, 0.0f, full.getBottom(), false));
    g.fillRoundedRectangle (full, 14.0f);
    g.setColour (texStyle ? pal.border : juce::Colour (0xff3a3560));
    g.drawRoundedRectangle (full.reduced (0.5f), 14.0f, 1.2f);

    const auto b = area();

    g.setColour (juce::Colour (0xff8ccfff).withAlpha (0.16f));
    for (int i = 1; i < 4; ++i)
    {
        const float yy = b.getY() + b.getHeight() * (float) i / 4.0f;
        const float xx = b.getX() + b.getWidth() * (float) i / 4.0f;
        g.drawLine (b.getX(), yy, b.getRight(), yy, 1.0f);
        g.drawLine (xx, b.getY(), xx, b.getBottom(), 1.0f);
    }
    if (which >= 2)   // curvas de filtro y pitch: el centro es "sin cambio"
    {
        g.setColour (Theme::skyLight.withAlpha (0.28f));
        g.drawLine (b.getX(), b.getCentreY(), b.getRight(), b.getCentreY(), 1.2f);
    }

    if (which == 0)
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
    g.setGradientFill (juce::ColourGradient (c2.withAlpha (0.24f), 0.0f, b.getY(),
                                             c1.withAlpha (0.0f), 0.0f, b.getBottom(), false));
    g.fillPath (fill);

    for (int i = 4; i >= 1; --i)
    {
        g.setColour (c1.withAlpha (0.07f));
        g.strokePath (p, juce::PathStrokeType (2.5f + (float) i * 3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setGradientFill (juce::ColourGradient (c1, b.getX(), 0.0f, c2, b.getRight(), 0.0f, false));
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (which == 0 && depth < 0.99f)
    {
        g.setColour (Theme::text.withAlpha (0.6f));
        g.strokePath (buildPath (depth), juce::PathStrokeType (1.6f));
    }

    for (size_t i = 0; i < nodes.size(); ++i)
    {
        const auto s = toScreen (nodes[i]);
        if ((int) i == dragIndex)
        {
            g.setColour (c2.withAlpha (0.35f));
            g.fillEllipse (s.x - 12.0f, s.y - 12.0f, 24.0f, 24.0f);
        }
        g.setColour (pal.bg);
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

    if (caption.isNotEmpty())
    {
        g.setFont (boldFont (11.0f));
        g.setColour (pal.dim);
        g.drawText (caption, juce::Rectangle<float> (b.getX() + 6.0f, b.getBottom() - 16.0f, b.getWidth() - 12.0f, 14.0f),
                    juce::Justification::centredLeft);
    }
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
        return;   // silencio: se mantiene la tonalidad que ya se habia detectado

    window.multiplyWithWindowingTable (fftData.data(), (size_t) N);
    std::fill (fftData.begin() + N, fftData.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const double sr = proc.getSR();
    std::array<float, 12> c {};
    for (int bin = 1; bin < N / 2; ++bin)
    {
        const double f = (double) bin * sr / (double) N;
        if (f < 55.0) continue;
        if (f > 2000.0) break;
        const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
        const double r = std::round (midi);
        if (std::abs (midi - r) > 0.35) continue;
        const int pc = (((int) r) % 12 + 12) % 12;
        c[(size_t) pc] += std::sqrt (fftData[(size_t) bin]) * (f < 300.0 ? 1.3f : 1.0f);
    }

    float total = 0.0f;
    for (auto v : c) total += v;
    if (total <= 0.0f) return;

    // acumulacion larga: el resultado es el tono de la cancion, no el del acorde de ahora
    const float a = juce::jmax (0.04f, 1.0f / (float) (observations + 1));
    for (size_t i = 0; i < 12; ++i)
        longChroma[i] += (c[i] / total - longChroma[i]) * a;
    if (observations < 1000) ++observations;

    static const float maj[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float mnr[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    auto corr = [this] (const float* prof, int tonic) -> float
    {
        float mx = 0.0f, my = 0.0f;
        for (int i = 0; i < 12; ++i) { mx += longChroma[(size_t) ((i + tonic) % 12)]; my += prof[i]; }
        mx /= 12.0f; my /= 12.0f;
        float num = 0.0f, dx = 0.0f, dy = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            const float aa = longChroma[(size_t) ((i + tonic) % 12)] - mx, bb = prof[i] - my;
            num += aa * bb; dx += aa * aa; dy += bb * bb;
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

    if (bestKey < 0)
    {
        if (observations >= 3) bestKey = bk;
    }
    else if (bk != bestKey)
    {
        const float cur = (bestKey < 12) ? corr (maj, bestKey) : corr (mnr, bestKey - 12);
        // la relativa (Am <-> C) comparte notas: solo se cambia hacia ella con una diferencia muy clara
        const int relative = (bestKey < 12) ? 12 + (bestKey + 9) % 12 : (bestKey - 12 + 3) % 12;
        const float margin = (bk == relative) ? 0.25f : 0.08f;
        if (best > cur + margin)
        {
            if (bk == candidate) ++candCount; else { candidate = bk; candCount = 1; }
            if (candCount >= 4) { bestKey = bk; candidate = -1; candCount = 0; }
        }
        else { candidate = -1; candCount = 0; }
    }
    else { candidate = -1; candCount = 0; }

    if (bestKey >= 0)
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        text = (bestKey < 12) ? juce::String (names[bestKey]) : juce::String (names[bestKey - 12]) + "m";
    }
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
    : proc (p), curve (p, 0, false),
      lengthPills (p.apvts, "length", juce::StringArray { "1/8", "1/4", "1/2", "1/1" }),
      modePills   (p.apvts, "mode",   juce::StringArray { "SYNC", "AUDIO", "MIDI" }),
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

    addAndMakeVisible (powerBtn);
    aPower = std::make_unique<BA> (proc.apvts, "scon", powerBtn);
    powerBtn.onStateChange = [this]
    {
        const float al = powerBtn.getToggleState() ? 1.0f : 0.45f;
        for (auto* w : std::initializer_list<juce::Component*> { &curve, &shapePanel, &mix, &depth, &lDepth, &lengthPills, &modePills })
            w->setAlpha (al);
    };
    powerBtn.onStateChange();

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

    drawThinTitle (g, "FRISAO SIDE", { 26.0f, 24.0f, 262.0f, 34.0f }, false, Theme::accent, 1.18f, 0.55f);

    g.setFont (boldFont (11.0f));
    g.setColour (Theme::accent);
    g.drawText ("VOLUME SHAPER", juce::Rectangle<float> (26.0f, 66.0f, 200.0f, 14.0f), juce::Justification::centredLeft);
}

void MainPanel::resized()
{
    auto r = getLocalBounds().reduced (22);
    auto left = r.removeFromLeft (270);
    r.removeFromLeft (22);

    auto topRow = r.removeFromTop (38);
    lengthPills.setBounds (topRow.removeFromLeft (250));
    modePills.setBounds (topRow.removeFromRight (236));
    topRow.removeFromRight (14);
    keyBadge.setBounds (topRow.removeFromRight (110));
    r.removeFromTop (10);
    shapePanel.setBounds (r.removeFromBottom (142));
    r.removeFromBottom (10);
    curve.setBounds (r);

    powerBtn.setBounds (left.getRight() - 34, 62, 30, 30);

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
    // altura suficiente para el boton y su texto de estado debajo
    texBtn.setBounds (left.removeFromTop (66).withTrimmedTop (4));
}

// ------------------------------------------------------------------ PowerButton
void PowerButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const bool on = getToggleState();
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    const auto c = b.getCentre();
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto col = on ? juce::Colour (Theme::sky) : juce::Colour (Theme::dim);

    if (on)
    {
        g.setColour (Theme::accent.withAlpha (0.22f));
        g.fillEllipse (c.x - r * 1.15f, c.y - r * 1.15f, r * 2.3f, r * 2.3f);
    }
    g.setColour (juce::Colour (0xff060a0c));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (on ? Theme::accent : Theme::dim.withAlpha (over ? 0.9f : 0.5f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.4f);

    const float ir = r * 0.46f;
    juce::Path arc;
    arc.addCentredArc (c.x, c.y + 0.5f, ir, ir, 0.0f, 0.62f, juce::MathConstants<float>::twoPi - 0.62f, true);
    arc.startNewSubPath (c.x, c.y - ir * 1.15f);
    arc.lineTo (c.x, c.y - 0.5f);
    g.setColour (col);
    g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// ------------------------------------------------------------------ PortalOrb
static float readNorm (juce::RangedAudioParameter* p) { return p->getValue(); }

PortalOrb::PortalOrb (OdStartProcessor& p, const juce::String& idX, const juce::String& idY,
                      const juce::String& t, const juce::String& h, juce::Colour c)
    : proc (p), pX (p.apvts.getParameter (idX)), pY (p.apvts.getParameter (idY)), title (t), hint (h), tint (c)
{
    for (auto& q : parts) respawn (q, true);
    startTimerHz (24);
}

void PortalOrb::respawn (Particle& q, bool anywhere)
{
    q.ang = rng.nextFloat() * juce::MathConstants<float>::twoPi;
    q.rad = anywhere ? rng.nextFloat() : rng.nextFloat() * 0.06f;
    q.speed = 0.004f + rng.nextFloat() * 0.016f;
    q.len = 0.04f + rng.nextFloat() * 0.18f;
    q.bright = 0.35f + rng.nextFloat() * 0.65f;
}

juce::Rectangle<float> PortalOrb::disc() const
{
    auto b = getLocalBounds().toFloat().withTrimmedBottom (36.0f).reduced (4.0f);
    const float d = juce::jmin (b.getWidth(), b.getHeight());
    return juce::Rectangle<float> (d, d).withCentre (b.getCentre());
}

juce::Point<float> PortalOrb::puck() const
{
    const auto d = disc();
    const float r = d.getWidth() * 0.5f;
    const auto c = d.getCentre();
    return { c.x + (readNorm (pX) * 2.0f - 1.0f) * r * 0.82f, c.y - (readNorm (pY) * 2.0f - 1.0f) * r * 0.82f };
}

void PortalOrb::setFrom (const juce::MouseEvent& e, bool begin)
{
    const auto d = disc();
    const float r = d.getWidth() * 0.5f;
    const auto c = d.getCentre();
    float vx = ((float) e.x - c.x) / (r * 0.82f), vy = (c.y - (float) e.y) / (r * 0.82f);
    const float len = std::sqrt (vx * vx + vy * vy);
    if (len > 1.0f) { vx /= len; vy /= len; }          // el punto vive dentro del circulo
    const float x = vx * 0.5f + 0.5f, y = vy * 0.5f + 0.5f;
    if (begin) { pX->beginChangeGesture(); pY->beginChangeGesture(); dragging = true; }
    pX->setValueNotifyingHost (x);
    pY->setValueNotifyingHost (y);
}

void PortalOrb::mouseUp (const juce::MouseEvent&)
{
    if (dragging) { pX->endChangeGesture(); pY->endChangeGesture(); dragging = false; }
}

void PortalOrb::mouseDoubleClick (const juce::MouseEvent&)
{
    for (auto* p : { pX, pY })
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (0.5f);                 // centro = sin efecto
        p->endChangeGesture();
    }
}

void PortalOrb::timerCallback()
{
    if (! isShowing()) return;
    const bool on = proc.apvts.getRawParameterValue ("texture")->load() > 0.5f;
    const float tl = juce::jlimit (0.0f, 1.0f, proc.uiTexLevel.load() * 1.6f);
    const float il = juce::jlimit (0.0f, 1.0f, proc.uiInLevel.load() * 1.4f);
    lvl += (tl - lvl) * 0.25f;
    inLvl += (il - inLvl) * 0.25f;
    const float y = readNorm (pY) * 2.0f - 1.0f, x = readNorm (pX) * 2.0f - 1.0f;
    amount = std::min (1.0f, std::sqrt (x * x + y * y));
    const float energy = on ? 0.12f + 0.88f * amount * (0.5f + lvl + 0.5f * inLvl) : 0.06f;
    spin += 0.002f + 0.01f * (x * 0.5f + 0.5f) * energy;
    for (auto& q : parts)
    {
        q.rad += q.speed * (0.4f + 2.6f * energy);
        if (q.rad > 1.0f) respawn (q, false);
    }
    repaint();
}

void PortalOrb::paint (juce::Graphics& g)
{
    const auto d = disc();
    const auto c = d.getCentre();
    const float R = d.getWidth() * 0.5f;
    const bool on = proc.apvts.getRawParameterValue ("texture")->load() > 0.5f;
    const float py = amount, px = readNorm (pX);
    const float act = on ? 1.0f : 0.4f;

    juce::ColourGradient bg (juce::Colour (0xff0d1a1d), c.x, c.y, juce::Colour (0xff030506), c.x + R, c.y + R, true);
    g.setGradientFill (bg);
    g.fillEllipse (d);

    g.saveState();
    juce::Path clip; clip.addEllipse (d);
    g.reduceClipRegion (clip);
    const int shown = (int) ((float) parts.size() * (0.3f + 0.7f * py));
    for (int i = 0; i < shown; ++i)
    {
        const auto& q = parts[(size_t) i];
        const float a = q.ang + spin * (0.3f + px);
        const float r0 = q.rad * R, r1 = juce::jmax (0.0f, q.rad - q.len * (0.3f + py + lvl)) * R;
        const juce::Point<float> p0 { c.x + std::cos (a) * r0, c.y + std::sin (a) * r0 };
        const juce::Point<float> p1 { c.x + std::cos (a) * r1, c.y + std::sin (a) * r1 };
        const auto col = juce::Colour (Theme::accent).interpolatedWith (tint, q.rad);
        g.setColour (col.withAlpha (0.30f * q.bright * act));
        g.drawLine ({ p0, p1 }, 1.0f);
        g.setColour (juce::Colour (0xffeafaf6).withAlpha (0.8f * q.bright * act));
        g.fillEllipse (p0.x - 1.1f, p0.y - 1.1f, 2.2f, 2.2f);
    }
    const float coreR = 3.5f + 9.0f * (lvl + 0.4f * inLvl) * act;
    g.setColour (tint.withAlpha (0.16f * act));
    g.fillEllipse (c.x - coreR * 2.2f, c.y - coreR * 2.2f, coreR * 4.4f, coreR * 4.4f);
    g.setColour (juce::Colour (0xffeafaf6).withAlpha (0.9f * act));
    g.fillEllipse (c.x - coreR * 0.45f, c.y - coreR * 0.45f, coreR * 0.9f, coreR * 0.9f);
    g.restoreState();

    // anillo fino violeta -> color del circulo
    juce::ColourGradient ring (juce::Colour (Theme::accent), d.getX(), d.getY(), tint, d.getRight(), d.getBottom(), false);
    ring.multiplyOpacity (on ? 1.0f : 0.55f);
    g.setGradientFill (ring);
    g.drawEllipse (d, 1.2f);

    // titulo y ayuda
    auto cap = getLocalBounds().toFloat().removeFromBottom (34.0f);
    g.setFont (boldFont (12.0f));
    g.setColour (Theme::text.withAlpha (on ? 1.0f : 0.6f));
    g.drawText (title, cap.removeFromTop (18.0f), juce::Justification::centred);
    g.setFont (boldFont (9.5f));
    g.setColour (Theme::dim);
    g.drawText (hint, cap, juce::Justification::centredTop);

    const auto pk = puck();
    g.setColour (tint.withAlpha (0.22f));
    g.fillEllipse (pk.x - 11.0f, pk.y - 11.0f, 22.0f, 22.0f);
    g.setColour (juce::Colour (0xffffffff));
    g.fillEllipse (pk.x - 4.5f, pk.y - 4.5f, 9.0f, 9.0f);
    g.setColour (tint);
    g.drawEllipse (pk.x - 8.0f, pk.y - 8.0f, 16.0f, 16.0f, 1.2f);
}

// ------------------------------------------------------------------ TexPresetBar
TexPresetBar::TexPresetBar (OdStartProcessor& p)
    : proc (p), param (*p.apvts.getParameter ("texpreset")),
      attach (param, [this] (float v) { selected = juce::roundToInt (v); repaint(); })
{
    attach.sendInitialUpdate();
}

void TexPresetBar::resized()
{
    auto r = getLocalBounds();
    saveRect = r.removeFromLeft (34);
    usbRect  = r.removeFromLeft (34);
    nextRect = r.removeFromRight (30);
    prevRect = r.removeFromRight (30);
    nameRect = r;
}

void TexPresetBar::choose (int i)
{
    const int n = OdStartProcessor::numTexPresets();
    userName.clear();
    proc.applyTexPreset (((i % n) + n) % n);
    repaint();
}

void TexPresetBar::askSaveName()
{
    auto* w = new juce::AlertWindow ("Save texture", "Texture name:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", userName.isNotEmpty() ? userName : juce::String ("My texture"));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<TexPresetBar> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result == 1 && safe != nullptr)
        {
            const auto name = w->getTextEditorContents ("name").trim();
            if (name.isNotEmpty())
            {
                safe->proc.savePreset (name, 1);
                safe->userName = name;
                safe->repaint();
            }
        }
    }), true);
}

void TexPresetBar::showMenu()
{
    const auto files = proc.getPresetFiles (1);
    juce::PopupMenu m;
    m.addSectionHeader ("SOUNDS");
    for (int i = 0; i < OdStartProcessor::numTexPresets(); ++i)
        m.addItem (1 + i, OdStartProcessor::texPresetName (i), true, userName.isEmpty() && i == selected);
    m.addSeparator();
    m.addSectionHeader ("GUARDADOS");
    if (files.isEmpty())
        m.addItem (50, "(nothing saved yet)", false);
    else
        for (int i = 0; i < files.size(); ++i)
            m.addItem (100 + i, files[i].getFileNameWithoutExtension());
    if (! files.isEmpty())
    {
        juce::PopupMenu del;
        for (int i = 0; i < files.size(); ++i)
            del.addItem (1000 + i, files[i].getFileNameWithoutExtension());
        m.addSubMenu ("Delete...", del);
    }

    juce::Component::SafePointer<TexPresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (200),
                     [safe, files] (int r)
                     {
                         if (safe == nullptr) return;
                         if (r >= 1000 && (r - 1000) < files.size()) files[r - 1000].deleteFile();
                         else if (r >= 100 && (r - 100) < files.size())
                         {
                             if (safe->proc.loadPresetFile (files[r - 100], 1))
                             {
                                 safe->userName = files[r - 100].getFileNameWithoutExtension();
                                 safe->repaint();
                             }
                         }
                         else if (r >= 1 && r <= OdStartProcessor::numTexPresets()) safe->choose (r - 1);
                     });
}

void TexPresetBar::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    if (saveRect.contains (pt)) { askSaveName(); return; }
    if (usbRect.contains (pt))  { showMenu(); return; }
    if (prevRect.contains (pt)) { choose (selected - 1); return; }
    if (nextRect.contains (pt)) { choose (selected + 1); return; }
    if (nameRect.contains (pt)) showMenu();
}

void TexPresetBar::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff040607));
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (Theme::sidechain.border);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

    // SAVE (disquete)
    {
        const auto c = saveRect.toFloat().getCentre();
        g.setColour (Theme::sky);
        g.drawRoundedRectangle (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f, 2.5f, 1.5f);
        g.fillRect (c.x - 4.0f, c.y - 7.0f, 8.0f, 4.5f);
        g.drawRect (c.x - 3.5f, c.y + 1.0f, 7.0f, 6.0f, 1.2f);
    }
    // GUARDADOS (pendrive)
    {
        const auto c = usbRect.toFloat().getCentre();
        const float ix = c.x - 10.0f, iy = c.y - 5.0f;
        g.setColour (Theme::sky);
        g.drawRect (ix, iy + 1.5f, 6.0f, 7.0f, 1.3f);
        g.drawRoundedRectangle (ix + 6.0f, iy, 14.0f, 10.0f, 2.5f, 1.5f);
        g.fillEllipse (ix + 14.5f, iy + 3.5f, 3.0f, 3.0f);
    }

    g.setFont (boldFont (13.0f));
    g.setColour (Theme::text);
    const auto label = userName.isNotEmpty() ? userName : OdStartProcessor::texPresetName (selected);
    g.drawText (label.toUpperCase(), nameRect.reduced (6, 0), juce::Justification::centred);

    for (int k = 0; k < 2; ++k)
    {
        const auto c = (k == 0 ? prevRect : nextRect).toFloat().getCentre();
        const float dir = k == 0 ? -1.0f : 1.0f;
        juce::Path ch;
        ch.startNewSubPath (c.x - dir * 3.0f, c.y - 6.0f);
        ch.lineTo (c.x + dir * 3.0f, c.y);
        ch.lineTo (c.x - dir * 3.0f, c.y + 6.0f);
        g.setColour (Theme::accent);
        g.strokePath (ch, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

// ------------------------------------------------------------------ TexturePage (FRISAO TEXTURE)
TexturePage::TexturePage (OdStartProcessor& p)
    : proc (p),
      orbGran  (p, "o1x",  "o1y", "GRAIN", "SIZE  /  DENSITY", Theme::accent),
      orbSpace (p, "o2x", "o2y",  "SPACE",    "ROOM  /  BRIGHT",   Theme::sky),
      orbShine (p, "o3x",  "o3y", "SHINE",   "TIME  /  FRAGMENTS-AIR",      Theme::skyLight),
      orbDirt  (p, "o4x",  "o4y","GRIT",    "LP-HP  /  DRIVE-CRUSH",    Theme::accent2),
      presetBar (p),
      tuningPills (p.apvts, "lowcut", juce::StringArray { "FLAT", "100Hz", "180Hz", "300Hz" }, Theme::sidechain, 9.5f),
      wave (p), meters (p),
      curveTabs (juce::StringArray { "VOLUME", "FILTER", "TONE" }, Theme::sidechain, 11.0f),
      curveView (p, 1, false)
{
    setLookAndFeel (&laf);

    addAndMakeVisible (backBtn);
    backBtn.onClick = [this] { if (onBack) onBack(); };
    addAndMakeVisible (onBtn);
    for (auto* o : { &orbGran, &orbSpace, &orbShine, &orbDirt })
        addAndMakeVisible (*o);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (reverseBtn);
    addAndMakeVisible (fxOnlyBtn);
    addAndMakeVisible (diceBtn);
    addAndMakeVisible (freezeBtn);
    freezeBtn.setTooltip ("Freezes half of each phrase and plays grains / glitch / delay on it");
    diceBtn.setTooltip ("Random FX (stays in key)");
    diceBtn.onClick = [this] { proc.randomizeTexture(); };
    addAndMakeVisible (meters);
    addAndMakeVisible (outKnob);
    outKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    outKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    outKnob.setName ("small");
    outKnob.setTooltip ("Texture output level");
    addAndMakeVisible (tuningPills);
    addAndMakeVisible (wave);
    addAndMakeVisible (granKnob);
    addAndMakeVisible (granLabel);
    granKnob.setName ("big");
    granKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    granKnob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    granLabel.setText ("GRANULATOR", juce::dontSendNotification);
    granLabel.setJustificationType (juce::Justification::centred);
    granLabel.setFont (boldFont (12.0f));
    granLabel.setColour (juce::Label::textColourId, Theme::accent);

    dryWet.setName ("drywet");
    dryWet.setSliderStyle (juce::Slider::LinearHorizontal);
    dryWet.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    dryWet.getProperties().set ("tint", "sky");
    addAndMakeVisible (dryWet);

    addAndMakeVisible (curveTabs);
    addAndMakeVisible (curveView);
    curveTabs.onChange = [this] (int i) { selectCurve (i); };

    auto& a = proc.apvts;
    aOn      = std::make_unique<BA> (a, "texture", onBtn);
    aReverse = std::make_unique<BA> (a, "reverse", reverseBtn);
    aFxOnly = std::make_unique<BA> (a, "fxonly", fxOnlyBtn);
    aFreeze = std::make_unique<BA> (a, "frz", freezeBtn);
    aOut = std::make_unique<SA> (a, "texvol", outKnob);
    aGranKnob = std::make_unique<SA> (a, "granamt", granKnob);
    granKnob.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    granKnob.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue() / 100.0; };
    granKnob.updateText();
    aDryWet  = std::make_unique<SA> (a, "texmix", dryWet);

    for (auto* c : std::initializer_list<juce::Component*> {
             &orbGran, &orbSpace, &orbShine, &orbDirt, &presetBar, &reverseBtn, &fxOnlyBtn, &diceBtn, &freezeBtn, &outKnob, &meters, &tuningPills, &dryWet,
             &wave, &granKnob, &granLabel, &curveView, &curveTabs })
        allControls.push_back (c);

    onBtn.onStateChange = [this] { updateDim(); };
    selectCurve (0);
    updateDim();
}

void TexturePage::selectCurve (int i)
{
    static const char* captions[3] = { "VOLUME of the texture over the cycle",
                                       "FILTER over the cycle: middle = no change",
                                       "TONE over the cycle: middle = no change (never changes the note)" };
    curveSel = juce::jlimit (0, 2, i);
    curveView.setWhich (curveSel + 1);
    curveView.setCaption (captions[curveSel]);
}

void TexturePage::updateDim()
{
    const float al = onBtn.getToggleState() ? 1.0f : 0.45f;
    for (auto* c : allControls)
        c->setAlpha (al);
}

void TexturePage::paint (juce::Graphics& g)
{
    const auto& P = Theme::sidechain;
    g.setGradientFill (juce::ColourGradient (P.bgTop, 0.0f, 0.0f, P.bg, 0.0f, (float) getHeight(), false));
    g.fillAll();

    drawThinTitle (g, "FRISAO TEXTURE", { 190.0f, 9.0f, 520.0f, 32.0f }, true, Theme::accent, 1.45f, 0.8f);

    auto panel = [&] (juce::Rectangle<float> r, juce::Colour fill)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, 16.0f);
        g.setColour (P.border.withAlpha (0.6f));
        g.drawRoundedRectangle (r.reduced (0.5f), 16.0f, 1.0f);
    };
    panel ({ 22.0f, 50.0f, 560.0f, 516.0f }, juce::Colour (0xff040607));
    panel ({ 592.0f, 50.0f, 286.0f, 516.0f }, juce::Colour (0xff101619));

    g.setFont (boldFont (10.0f));
    g.setColour (P.dim);
    g.setFont (boldFont (8.5f));
    g.drawText ("LEVEL", juce::Rectangle<float> (814.0f, 386.0f, 60.0f, 12.0f), juce::Justification::centred);
    g.setFont (boldFont (10.0f));
    g.drawText ("DRY", juce::Rectangle<float> (610.0f, 476.0f, 50.0f, 14.0f), juce::Justification::centredLeft);
    g.drawText ("WET", juce::Rectangle<float> (790.0f, 476.0f, 70.0f, 14.0f), juce::Justification::centredRight);
}

void TexturePage::resized()
{
    backBtn.setBounds (22, 10, 150, 32);
    onBtn.setBounds (844, 8, 34, 34);

    // 2x2 circulos
    const int ox = 30, oy = 58, cw = 272, ch = 252;
    orbGran.setBounds  (ox,      oy,      cw, ch);
    orbSpace.setBounds (ox + cw, oy,      cw, ch);
    orbShine.setBounds (ox,      oy + ch, cw, ch);
    orbDirt.setBounds  (ox + cw, oy + ch, cw, ch);

    presetBar.setBounds (604, 62, 262, 32);
    curveTabs.setBounds (604, 108, 262, 26);
    curveView.setBounds (600, 140, 270, 152);

    reverseBtn.setBounds (604, 302, 90, 26);
    fxOnlyBtn.setBounds (604, 404, 76, 26);
    diceBtn.setBounds (604, 436, 76, 26);
    freezeBtn.setBounds (604, 372, 76, 26);
    outKnob.setBounds (824, 344, 40, 40);
    meters.setBounds (822, 404, 46, 58);
    tuningPills.setBounds (704, 302, 162, 26);

    granLabel.setBounds (655, 334, 160, 14);
    granKnob.setBounds (655, 348, 160, 116);

    dryWet.setBounds (604, 488, 262, 36);
    wave.setBounds (606, 524, 258, 34);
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

// ------------------------------------------------------------------ MeterBars
void MeterBars::timerCallback()
{
    const float i = juce::jlimit (0.0f, 1.0f, proc.uiInLevel.load());
    const float o = juce::jlimit (0.0f, 1.0f, proc.uiOutLevel.load());
    inL  += (i - inL)  * (i > inL  ? 0.5f : 0.12f);
    outL += (o - outL) * (o > outL ? 0.5f : 0.12f);
    repaint();
}

void MeterBars::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    auto bar = [&] (juce::Rectangle<float> r, float v, const juce::String& label)
    {
        g.setColour (juce::Colour (0xff060a0c));
        g.fillRoundedRectangle (r, 2.0f);
        const float h = r.getHeight() * juce::jlimit (0.0f, 1.0f, v);
        juce::ColourGradient gr (Theme::accent2, 0.0f, r.getBottom(), Theme::sky, 0.0f, r.getY(), false);
        gr.addColour (0.8, Theme::accent);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r.withTop (r.getBottom() - h), 2.0f);
        if (v > 0.92f) { g.setColour (juce::Colour (0xffff6b6b)); g.fillRect (r.withHeight (2.0f)); }
        g.setColour (Theme::dim);
        g.setFont (boldFont (8.0f));
        g.drawText (label, juce::Rectangle<float> (r.getX() - 8.0f, r.getBottom() + 1.0f, r.getWidth() + 16.0f, 10.0f), juce::Justification::centred);
    };
    const float bw = 8.0f, top = b.getY(), hh = b.getHeight() - 12.0f;
    bar ({ b.getX() + 8.0f,  top, bw, hh }, std::sqrt (inL),  "IN");
    bar ({ b.getRight() - 8.0f - bw, top, bw, hh }, std::sqrt (outL), "OUT");
}

// ------------------------------------------------------------------ DiceButton
void DiceButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff0b1114).withAlpha (down ? 1.0f : 0.8f));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour ((over ? Theme::accent : Theme::accent.withAlpha (0.45f)));
    g.drawRoundedRectangle (b, 8.0f, 1.0f);
    // dado
    const float s = 15.0f;
    juce::Rectangle<float> d (b.getX() + 9.0f, b.getCentreY() - s * 0.5f, s, s);
    g.setColour (juce::Colour (0xffe9f5f3).withAlpha (over ? 1.0f : 0.8f));
    g.drawRoundedRectangle (d, 3.5f, 1.2f);
    const float px[5] = { 0.27f, 0.73f, 0.5f, 0.27f, 0.73f }, py[5] = { 0.27f, 0.27f, 0.5f, 0.73f, 0.73f };
    for (int i = 0; i < 5; ++i)
        g.fillEllipse (d.getX() + d.getWidth() * px[i] - 1.3f, d.getY() + d.getHeight() * py[i] - 1.3f, 2.6f, 2.6f);
    g.setColour (juce::Colour (0xffe9f5f3).withAlpha (over ? 1.0f : 0.75f));
    g.setFont (boldFont (10.0f));
    g.drawText ("RANDOM", juce::Rectangle<float> (d.getRight() + 5.0f, b.getY(), b.getRight() - d.getRight() - 6.0f, b.getHeight()), juce::Justification::centredLeft);
}
