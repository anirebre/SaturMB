#include "PluginEditor.h"

using namespace saturmb;

namespace
{
constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f;
const juce::Colour bgTop (0xff383838), bgMid (0xff242424), bgBottom (0xff252525), panelCol (0xff333333);
const juce::Colour panelDark (0xff292929), borderCol (0xff484848), plateCol (0xff464646);
const juce::Colour textDim (0xffc0c0c0), accentRed (0xffff2a00);
} // namespace

//==============================================================================
// ValueCell
//==============================================================================
ValueCell::ValueCell (juce::RangedAudioParameter& p, juce::Colour c, bool cyc)
    : param (p), colour (c), isChoice (dynamic_cast<juce::AudioParameterChoice*> (&p) != nullptr), cycles (cyc)
{
    setMouseCursor (isChoice ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::UpDownResizeCursor);
}

void ValueCell::paint (juce::Graphics& g)
{
    g.setColour (hover ? colour.brighter (0.4f) : colour);
    g.setFont (juce::FontOptions (16.0f));
    g.drawText (param.getCurrentValueAsText(), getLocalBounds(), juce::Justification::centred);
}

void ValueCell::mouseDown (const juce::MouseEvent&)
{
    if (onTouch)
        onTouch();
    dragged = false;
    dragStartValue = param.getValue();
    if (! isChoice)
        param.beginChangeGesture();
}

void ValueCell::mouseDrag (const juce::MouseEvent& e)
{
    if (isChoice)
        return;
    if (std::abs (e.getDistanceFromDragStartY()) > 2)
        dragged = true;
    const float sens = e.mods.isShiftDown() ? 1000.0f : 200.0f;
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStartValue - (float) e.getDistanceFromDragStartY() / sens));
    repaint();
}

void ValueCell::mouseUp (const juce::MouseEvent& e)
{
    if (! isChoice)
    {
        param.endChangeGesture();
        return;
    }
    if (! getLocalBounds().contains (e.getPosition()))
        return;

    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&param);
    if (cycles)
    {
        const int n = choice->choices.size();
        const int next = (choice->getIndex() + 1) % n;
        param.beginChangeGesture();
        param.setValueNotifyingHost (param.convertTo0to1 ((float) next));
        param.endChangeGesture();
        repaint();
        return;
    }

    juce::PopupMenu menu;
    for (int i = 0; i < choice->choices.size(); ++i)
        menu.addItem (i + 1, choice->choices[i], true, i == choice->getIndex());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [this, safe = juce::Component::SafePointer<ValueCell> (this)] (int r) {
                            if (safe == nullptr || r == 0) return;
                            param.beginChangeGesture();
                            param.setValueNotifyingHost (param.convertTo0to1 ((float) (r - 1)));
                            param.endChangeGesture();
                            repaint();
                        });
}

void ValueCell::mouseDoubleClick (const juce::MouseEvent&)
{
    if (isChoice)
        return;
    editor = std::make_unique<juce::TextEditor>();
    editor->setJustification (juce::Justification::centred);
    editor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff1e1e1e));
    editor->setColour (juce::TextEditor::textColourId, colour);
    editor->setColour (juce::TextEditor::outlineColourId, colour);
    editor->setText (param.getCurrentValueAsText(), false);
    editor->onReturnKey = [this] { commitEdit(); };
    editor->onEscapeKey = [this] { editor.reset(); repaint(); };
    editor->onFocusLost = [this] { editor.reset(); repaint(); };
    addAndMakeVisible (*editor);
    editor->setBounds (getLocalBounds());
    editor->grabKeyboardFocus();
    editor->selectAll();
}

void ValueCell::commitEdit()
{
    if (editor == nullptr)
        return;
    const auto text = editor->getText();
    param.beginChangeGesture();
    param.setValueNotifyingHost (param.getValueForText (text));
    param.endChangeGesture();
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ValueCell> (this)] {
        if (safe != nullptr) { safe->editor.reset(); safe->repaint(); }
    });
}

void ValueCell::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&param);
    param.beginChangeGesture();
    if (choice != nullptr)
    {
        const int n = choice->choices.size();
        const int next = juce::jlimit (0, n - 1, choice->getIndex() + (w.deltaY > 0 ? -1 : 1));
        param.setValueNotifyingHost (param.convertTo0to1 ((float) next));
    }
    else
        param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, param.getValue() + w.deltaY * 0.1f));
    param.endChangeGesture();
    repaint();
}

//==============================================================================
// BandGraph
//==============================================================================
BandGraph::BandGraph (SaturMBAudioProcessor& p) : proc (p)
{
    spec.fill (-120.0f);
    startTimerHz (30);
}

void BandGraph::timerCallback()
{
    if (! isShowing() || getWidth() <= 0 || getHeight() <= 0)
        return;

    proc.copyScope (fftBuf.data(), kFftSize);
    std::fill (fftBuf.begin() + kFftSize, fftBuf.end(), 0.0f);
    window.multiplyWithWindowingTable (fftBuf.data(), (size_t) kFftSize);
    fft.performFrequencyOnlyForwardTransform (fftBuf.data());

    for (int i = 0; i < kFftSize / 2; ++i)
    {
        const float db = juce::Decibels::gainToDecibels (fftBuf[(size_t) i] / (kFftSize * 0.25f), -120.0f);
        spec[(size_t) i] = db > spec[(size_t) i] ? spec[(size_t) i] + 0.6f * (db - spec[(size_t) i])
                                                  : spec[(size_t) i] - 1.5f; // caida suave
    }
    repaint();
}

juce::RangedAudioParameter* BandGraph::par (const char* prefix, int b) const
{
    return proc.apvts.getParameter (juce::String (prefix) + juce::String (b + 1));
}

float BandGraph::getParam (const char* prefix, int b) const
{
    return proc.apvts.getRawParameterValue (juce::String (prefix) + juce::String (b + 1))->load();
}

void BandGraph::setParam (juce::RangedAudioParameter* p, float v)
{
    p->setValueNotifyingHost (p->convertTo0to1 (v));
}

float BandGraph::freqToX (float f) const
{
    return (float) getWidth() * std::log (f / kMinHz) / std::log (kMaxHz / kMinHz);
}

float BandGraph::xToFreq (float x) const
{
    return kMinHz * std::exp (juce::jlimit (0.0f, 1.0f, x / (float) getWidth()) * std::log (kMaxHz / kMinHz));
}

float BandGraph::gainToY (float g) const
{
    const float top = 12.0f, bottom = (float) getHeight() - 8.0f;
    return bottom - (g / kMaxGainDb) * (bottom - top);
}

float BandGraph::yToGain (float y) const
{
    const float top = 12.0f, bottom = (float) getHeight() - 8.0f;
    return juce::jlimit (kMinGainDb, kMaxGainDb, (bottom - y) / (bottom - top) * kMaxGainDb);
}

juce::Point<float> BandGraph::dotPos (int b) const
{
    return { freqToX (getParam ("f", b)), gainToY (getParam ("g", b)) };
}

int BandGraph::hitTest (juce::Point<float> p) const
{
    int best = -1;
    float bestD = 22.0f;
    for (int b = 0; b < kNumBands; ++b)
    {
        const float d = dotPos (b).getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = b; }
    }
    return best;
}

void BandGraph::drawSpectrum (juce::Graphics& g, float baseY)
{
    const float w = (float) getWidth(), topY = 6.0f;
    const double fs = proc.getHostSampleRate();
    juce::Path line;
    bool started = false;
    for (float x = 0.0f; x <= w; x += 2.0f)
    {
        const float f = xToFreq (x);
        const float bin = f / (float) fs * (float) kFftSize;
        const int i0 = juce::jlimit (0, kFftSize / 2 - 2, (int) bin);
        const float fr = juce::jlimit (0.0f, 1.0f, bin - (float) i0);
        float db = spec[(size_t) i0] * (1.0f - fr) + spec[(size_t) i0 + 1] * fr;
        db += 3.0f * std::log2 (f / 1000.0f); // inclinacion de +3 dB/oct para que la musica se vea plana
        const float t = juce::jlimit (0.0f, 1.0f, (db + 85.0f) / 75.0f);
        const float y = baseY - t * (baseY - topY);
        if (! started) { line.startNewSubPath (x, y); started = true; }
        else line.lineTo (x, y);
    }
    juce::Path fill (line);
    fill.lineTo (w, baseY);
    fill.lineTo (0.0f, baseY);
    fill.closeSubPath();
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillPath (fill);
    g.setColour (juce::Colours::white.withAlpha (0.30f));
    g.strokePath (line, juce::PathStrokeType (1.2f));
}

void BandGraph::paint (juce::Graphics& g)
{
    if (getWidth() <= 0 || getHeight() <= 0)
        return;

    const auto bounds = getLocalBounds().toFloat();
    const float w = bounds.getWidth(), baseY = gainToY (0.0f);

    // rejilla
    g.setColour (juce::Colour (0xff4d4d4d).withAlpha (0.30f));
    for (float decade = 10.0f; decade <= 10000.0f; decade *= 10.0f)
        for (int m = 1; m <= 9; ++m)
        {
            const float f = decade * (float) m;
            if (f < kMinHz || f > kMaxHz) continue;
            g.drawVerticalLine ((int) freqToX (f), 0.0f, bounds.getBottom());
        }
    for (int i = 0; i <= 4; ++i)
        g.drawHorizontalLine ((int) gainToY (kMaxGainDb * (float) i / 4.0f), 0.0f, w);

    drawSpectrum (g, baseY);

    bool anySolo = false;
    for (int b = 0; b < kNumBands; ++b)
        anySolo |= getParam ("so", b) > 0.5f && getParam ("mu", b) < 0.5f;

    // curvas por banda (respuesta de cada filtro, base = 0 dB)
    const double fsDisplay = 44100.0;
    for (int b = 0; b < kNumBands; ++b)
    {
        const bool silent = getParam ("mu", b) > 0.5f || (anySolo && getParam ("so", b) < 0.5f);
        const float dim = silent ? 0.25f : 1.0f;

        const auto coeffs = makeBand (shapeForBand (b), fsDisplay, getParam ("f", b), getParam ("q", b), getParam ("g", b));
        juce::Path path;
        path.startNewSubPath (0.0f, baseY);
        const int steps = juce::jmax (2, (int) w / 3);
        for (int i = 0; i <= steps; ++i)
        {
            const float x = w * (float) i / (float) steps;
            const float db = (float) magnitudeDb (coeffs, (double) xToFreq (x), fsDisplay);
            path.lineTo (x, gainToY (juce::jlimit (0.0f, kMaxGainDb, db)));
        }
        path.lineTo (w, baseY);
        path.closeSubPath();

        const auto c = ui::bandColour (b);
        const float topY = gainToY (getParam ("g", b));
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.85f * dim), 0.0f, topY, c.withAlpha (0.30f * dim), 0.0f, baseY, false));
        g.fillPath (path);
        if (b == selected)
        {
            g.setColour (c.brighter (0.3f).withAlpha (0.9f));
            g.strokePath (path, juce::PathStrokeType (1.6f));
        }
    }

    // puntos
    for (int b = 0; b < kNumBands; ++b)
    {
        const auto p = dotPos (b);
        const bool active = b == hovered || b == dragging;
        const float r = active ? 9.0f : 7.0f;
        if (active)
        {
            g.setColour (ui::bandColour (b).withAlpha (0.35f));
            g.fillEllipse (p.x - 15.0f, p.y - 15.0f, 30.0f, 30.0f);
        }
        if (b == selected)
        {
            g.setColour (ui::bandColour (b).brighter (0.4f));
            g.drawEllipse (p.x - 12.0f, p.y - 12.0f, 24.0f, 24.0f, 2.0f);
        }
        g.setColour (juce::Colours::white);
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }

    if (mouseInside)
    {
        const float cx = juce::jlimit (0.0f, w, mousePos.x);
        const float hz = juce::jlimit (kMinHz, kMaxHz, xToFreq (cx));
        const juce::String label = hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz"
                                                 : juce::String (hz, hz < 100.0f ? 2 : 1) + " Hz";

        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawVerticalLine ((int) std::round (cx), 0.0f, bounds.getBottom());

        const juce::Font font (juce::FontOptions (12.0f));
        g.setFont (font);
        const float pillW = std::max (58.0f, font.getStringWidthFloat (label) + 14.0f);
        const float pillH = 20.0f;
        const float px = juce::jlimit (4.0f, std::max (4.0f, w - pillW - 4.0f), cx + 10.0f);
        const float py = juce::jlimit (4.0f, std::max (4.0f, bounds.getHeight() - pillH - 4.0f), mousePos.y - pillH - 6.0f);
        const juce::Rectangle<float> pill (px, py, pillW, pillH);

        g.setColour (juce::Colour (0xff222222).withAlpha (0.92f));
        g.fillRoundedRectangle (pill, 4.0f);
        g.setColour (juce::Colour (0xff545454));
        g.drawRoundedRectangle (pill, 4.0f, 1.0f);
        g.setColour (juce::Colours::white);
        g.drawText (label, pill, juce::Justification::centred, false);
    }
}

void BandGraph::mouseMove (const juce::MouseEvent& e)
{
    mouseInside = true;
    mousePos = e.position;
    hovered = hitTest (e.position);
    setMouseCursor (hovered >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void BandGraph::mouseExit (const juce::MouseEvent&)
{
    mouseInside = false;
    hovered = -1;
    repaint();
}

void BandGraph::mouseDown (const juce::MouseEvent& e)
{
    dragging = hitTest (e.position);
    if (dragging >= 0)
    {
        if (onSelect) onSelect (dragging);
        par ("f", dragging)->beginChangeGesture();
        par ("g", dragging)->beginChangeGesture();
    }
}

void BandGraph::mouseDrag (const juce::MouseEvent& e)
{
    mouseInside = getLocalBounds().toFloat().contains (e.position);
    mousePos = e.position;
    if (dragging < 0)
    {
        repaint();
        return;
    }
    setParam (par ("f", dragging), juce::jlimit (kMinHz, kMaxHz, xToFreq (e.position.x)));
    setParam (par ("g", dragging), yToGain (e.position.y));
    repaint();
}

void BandGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
    {
        par ("f", dragging)->endChangeGesture();
        par ("g", dragging)->endChangeGesture();
    }
    dragging = -1;
}

void BandGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = hitTest (e.position);
    if (b < 0)
        return;
    for (auto* id : { "g", "q" })
    {
        auto* p = par (id, b);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

void BandGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int b = hitTest (e.position);
    if (b < 0)
        return;
    auto* q = par ("q", b);
    q->beginChangeGesture();
    q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, q->getValue() + w.deltaY * 0.15f));
    q->endChangeGesture();
}

//==============================================================================
// Look and feel
//==============================================================================
DarkKnobLnF::DarkKnobLnF()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff3a3a3a));
    setColour (juce::ComboBox::textColourId, juce::Colour (0xffdedede));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff525252));
    setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffbdbdbd));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff2a2a2a));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xffdedede));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffb82400));
    setColour (juce::PopupMenu::headerTextColourId, juce::Colour (0xff9a9a9a));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff404040));
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xffd4d4d4));
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::Label::textColourId, textDim);
}

void DarkKnobLnF::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    if (d <= 8.0f)
        return;
    const auto r = juce::Rectangle<float> (d, d).withCentre (area.getCentre());
    const float cx = r.getCentreX(), cy = r.getCentreY();
    const float trackThick = juce::jlimit (3.5f, 6.0f, d * 0.085f);
    const float arcRadius = (d - trackThick) * 0.5f;

    // Anillo exterior oscuro empotrado
    g.setColour (juce::Colour (0xff1a1a1a));
    g.fillEllipse (r.reduced (0.5f));
    g.setColour (juce::Colour (0xff484848).withAlpha (0.65f));
    g.drawEllipse (r.reduced (0.5f), 1.0f);

    // Pista del arco inactivo
    juce::Path track;
    track.addCentredArc (cx, cy, arcRadius, arcRadius, 0.0f, start, end, true);
    g.setColour (juce::Colour (0xff262626));
    g.strokePath (track, juce::PathStrokeType (trackThick, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    // Arco activo (rojo/naranja estilo Fruity Blood Overdrive)
    const float angle = start + pos * (end - start);
    const float from = s.getProperties()["bipolar"] ? start + 0.5f * (end - start) : start;
    const float a0 = juce::jmin (from, angle), a1 = juce::jmax (from, angle);
    if (a1 - a0 > 0.005f)
    {
        const auto c = s.findColour (juce::Slider::rotarySliderFillColourId);
        juce::Path val;
        val.addCentredArc (cx, cy, arcRadius, arcRadius, 0.0f, a0, a1, true);
        g.setColour (juce::Colour (0xff111111));
        g.strokePath (val, juce::PathStrokeType (trackThick + 1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        g.setColour (c);
        g.strokePath (val, juce::PathStrokeType (trackThick - 0.5f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }

    // Sombra suave bajo el cuerpo de la perilla
    const float bodyD = d * 0.74f;
    const auto body = juce::Rectangle<float> (bodyD, bodyD).withCentre ({ cx, cy });
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (body.translated (0.0f, 1.5f));

    // Bisel metalico oscuro
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4e4e4e), cx, body.getY(),
                                             juce::Colour (0xff0e0e0e), cx, body.getBottom(), false));
    g.fillEllipse (body);

    // Tapa interior grafito oscura
    const auto cap = body.reduced (bodyD * 0.09f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3a), cx, cap.getY(),
                                             juce::Colour (0xff181818), cx, cap.getBottom(), false));
    g.fillEllipse (cap);

    // Brillo diagonal especular sutil (efecto cristal/metal pulido)
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addEllipse (cap.reduced (0.5f));
        g.reduceClipRegion (clip);

        juce::Path sheen;
        sheen.startNewSubPath (cap.getX() - 4.0f, cap.getY() - 4.0f);
        sheen.lineTo (cap.getRight() + 4.0f, cap.getY() - 4.0f);
        sheen.lineTo (cap.getRight() + 4.0f, cy + cap.getHeight() * 0.08f);
        sheen.lineTo (cap.getX() - 4.0f, cy - cap.getHeight() * 0.16f);
        sheen.closeSubPath();

        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.18f), cx, cap.getY(),
                                                 juce::Colours::white.withAlpha (0.03f), cx, cy, false));
        g.fillPath (sheen);
    }

    // Borde sutil de la tapa
    g.setColour (juce::Colour (0xff565656).withAlpha (0.45f));
    g.drawEllipse (cap, 0.9f);

    // Indicador rojo en el borde de la perilla
    const float rad = bodyD * 0.5f;
    const float pIn = rad * 0.62f, pOut = rad * 0.96f;
    const float sinA = std::sin (angle), cosA = -std::cos (angle);
    g.setColour (accentRed);
    g.drawLine (cx + sinA * pIn, cy + cosA * pIn, cx + sinA * pOut, cy + cosA * pOut,
                juce::jlimit (1.8f, 2.8f, d * 0.042f));
}

//==============================================================================
// Editor
//==============================================================================
static const char* const kKnobIds[8] = { "d", "y", "x", "l", "tb", "tm", "tt", "tp" };
static const char* const kKnobNames[8] = { "Drive", "Din\xC3\xA1mica", "Mezcla", "Nivel", "Graves", "Medios", "Agudos", "Presencia" };
static const bool kKnobBipolar[8] = { false, true, false, false, true, true, true, true };

SaturMBContent::SaturMBContent (SaturMBAudioProcessor& p)
    : proc (p), graph (p)
{
    setLookAndFeel (&lnf);

    graph.onSelect = [this] (int b) { selectBand (b); };
    addAndMakeVisible (graph);

    for (int b = 0; b < kNumBands; ++b)
    {
        const auto c = ui::bandColour (b);
        const auto sfx = juce::String (b + 1);
        cells[b][0] = std::make_unique<ValueCell> (*proc.apvts.getParameter ("f" + sfx), c);
        cells[b][1] = std::make_unique<ValueCell> (*proc.apvts.getParameter ("g" + sfx), c);
        cells[b][2] = std::make_unique<ValueCell> (*proc.apvts.getParameter ("q" + sfx), c);
        cells[b][3] = std::make_unique<ValueCell> (*proc.apvts.getParameter ("a" + sfx), c);
        cells[b][4] = std::make_unique<ValueCell> (*proc.apvts.getParameter ("c" + sfx), c, true);
        for (auto& cell : cells[b])
        {
            cell->onTouch = [this, b] { selectBand (b); };
            addAndMakeVisible (*cell);
        }
    }

    // panel de la banda seleccionada
    for (int i = 0; i < kBandKnobs; ++i)
        makeKnob (bandKnobs[i], juce::String::fromUTF8 (kKnobNames[i]), kKnobBipolar[i]);

    for (auto* b : { &soloBtn, &muteBtn, &bypassBtn })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }

    // controles globales
    makeKnob (inKnob, "Entrada", true);
    makeKnob (outKnob, "Salida", true);
    makeKnob (mixKnob, "Mezcla", false);
    inKnob.slider.setColour (juce::Slider::rotarySliderFillColourId, accentRed);
    outKnob.slider.setColour (juce::Slider::rotarySliderFillColourId, accentRed);
    mixKnob.slider.setColour (juce::Slider::rotarySliderFillColourId, accentRed);
    for (auto* k : { &inKnob, &outKnob, &mixKnob })
        k->slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffdedede));
    inAtt = std::make_unique<SliderAtt> (proc.apvts, "input", inKnob.slider);
    outAtt = std::make_unique<SliderAtt> (proc.apvts, "output", outKnob.slider);
    mixAtt = std::make_unique<SliderAtt> (proc.apvts, "mix", mixKnob.slider);

    // cabecera: presets, A/B, calidad
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        const int nFactory = SaturMBAudioProcessor::getFactoryPresetNames().size();
        if (id <= nFactory)
            proc.loadFactoryPreset (id - 1);
        else
            proc.loadUserPreset (presetBox.getText());
        selectBand (selected);
    };
    addAndMakeVisible (presetBox);

    saveBtn.onClick = [this] { askPresetName(); };
    addAndMakeVisible (saveBtn);

    abBtn.onClick = [this]
    {
        abBtn.setButtonText (proc.toggleAB() == 0 ? "A" : "B");
        selectBand (selected);
    };
    abBtn.setButtonText (proc.getABSlot() == 0 ? "A" : "B");
    addAndMakeVisible (abBtn);

    qualityLabel.setText ("Calidad", juce::dontSendNotification);
    qualityLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (qualityLabel);
    if (auto* os = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("os")))
        qualityBox.addItemList (os->choices, 1);
    addAndMakeVisible (qualityBox);
    qualityAtt = std::make_unique<ComboAtt> (proc.apvts, "os", qualityBox);

    sizeBox.setTextWhenNothingSelected (juce::String::fromUTF8 ("Tama\xC3\xB1o de ventana"));
    static const char* const sizeNames[7] = { "50 %", "60 %", "70 %", "80 %", "90 %", "100 %", "125 %" };
    for (int i = 0; i < 7; ++i)
        sizeBox.addItem (sizeNames[i], i + 1);
    sizeBox.onChange = [this]
    {
        static const float scales[7] = { 0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.25f };
        const int id = sizeBox.getSelectedId();
        if (id >= 1 && id <= 7 && onSizeChosen)
            onSizeChosen (scales[id - 1]);
    };
    addAndMakeVisible (sizeBox);

    refreshPresets();
    selectBand (0);

    setSize (kDesignW, kDesignH); // al final: resized() usa los componentes ya creados
}

SaturMBContent::~SaturMBContent()
{
    setLookAndFeel (nullptr);
}

void SaturMBContent::makeKnob (Knob& k, const juce::String& text, bool bipolar)
{
    k.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
    k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k.slider.getProperties().set ("bipolar", bipolar);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, textDim);
    k.label.setFont (juce::FontOptions (15.0f));
    addAndMakeVisible (k.label);
}

void SaturMBContent::selectBand (int b)
{
    selected = juce::jlimit (0, kNumBands - 1, b);
    graph.selected = selected;

    for (int i = 0; i < kBandKnobs; ++i)
    {
        auto& k = bandKnobs[i];
        k.attach.reset(); // desconectar antes de reconectar a otro parametro
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, accentRed);
        k.slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffdedede));
        k.attach = std::make_unique<SliderAtt> (proc.apvts, SaturMBAudioProcessor::idFor (kKnobIds[i], selected), k.slider);
    }

    soloAtt.reset(); muteAtt.reset(); bypassAtt.reset();
    for (auto* btn : { &soloBtn, &muteBtn, &bypassBtn })
    {
        btn->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffb82400));
        btn->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    }
    soloAtt = std::make_unique<ButtonAtt> (proc.apvts, SaturMBAudioProcessor::idFor ("so", selected), soloBtn);
    muteAtt = std::make_unique<ButtonAtt> (proc.apvts, SaturMBAudioProcessor::idFor ("mu", selected), muteBtn);
    bypassAtt = std::make_unique<ButtonAtt> (proc.apvts, SaturMBAudioProcessor::idFor ("by", selected), bypassBtn);

    repaint();
}

void SaturMBContent::refreshPresets (const juce::String& selectName)
{
    presetBox.clear (juce::dontSendNotification);
    const auto& factory = SaturMBAudioProcessor::getFactoryPresetNames();
    for (int i = 0; i < factory.size(); ++i)
        presetBox.addItem (factory[i], i + 1);

    const auto user = proc.getUserPresetNames();
    if (user.size() > 0)
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("Mis presets");
        for (int i = 0; i < user.size(); ++i)
            presetBox.addItem (user[i], factory.size() + 1 + i);
    }
    if (selectName.isNotEmpty())
        presetBox.setText (selectName, juce::dontSendNotification);
}

void SaturMBContent::askPresetName()
{
    auto* aw = new juce::AlertWindow ("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon, this);
    aw->addTextEditor ("name", "", "");
    aw->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true,
        juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<SaturMBContent> (this), aw] (int result)
        {
            if (result != 1 || safe == nullptr)
                return;
            const auto name = aw->getTextEditorContents ("name").trim();
            if (name.isNotEmpty() && safe->proc.saveUserPreset (name))
                safe->refreshPresets (name);
        }),
        true);
}

static juce::Path bandIcon (int b, juce::Rectangle<float> r)
{
    juce::Path p;
    const float l = r.getX(), rr = r.getRight(), t = r.getY(), bt = r.getBottom(), m = r.getCentreX();
    if (b == 0) // low shelf (alto -> bajo)
    {
        p.startNewSubPath (l, t);
        p.lineTo (l + r.getWidth() * 0.3f, t);
        p.quadraticTo (m, t, m, r.getCentreY());
        p.quadraticTo (m, bt, rr - r.getWidth() * 0.25f, bt);
        p.lineTo (rr, bt);
    }
    else if (b == kNumBands - 1) // high shelf (bajo -> alto)
    {
        p.startNewSubPath (l, bt);
        p.lineTo (l + r.getWidth() * 0.25f, bt);
        p.quadraticTo (m, bt, m, r.getCentreY());
        p.quadraticTo (m, t, rr - r.getWidth() * 0.3f, t);
        p.lineTo (rr, t);
    }
    else // campana
    {
        p.startNewSubPath (l, bt);
        p.lineTo (l + r.getWidth() * 0.15f, bt);
        p.cubicTo (m - r.getWidth() * 0.1f, bt, m - r.getWidth() * 0.12f, t, m, t);
        p.cubicTo (m + r.getWidth() * 0.12f, t, m + r.getWidth() * 0.1f, bt, rr - r.getWidth() * 0.15f, bt);
        p.lineTo (rr, bt);
    }
    return p;
}

void SaturMBContent::paint (juce::Graphics& g)
{
    const int W = getWidth();
    const auto graphB = graph.getBounds();

    g.setGradientFill (juce::ColourGradient (bgTop, 0.0f, 0.0f, bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (bgMid.withAlpha (0.0f), 0.0f, (float) graphB.getY(),
                                             bgMid.withAlpha (0.6f), 0.0f, (float) graphB.getBottom(), false));
    g.fillRect (0, graphB.getY(), W, graphB.getHeight());

    // iconos de tipo de filtro (el de la banda seleccionada, mas grueso)
    for (int b = 0; b < kNumBands; ++b)
    {
        g.setColour (ui::bandColour (b).withAlpha (b == selected ? 1.0f : 0.65f));
        g.strokePath (bandIcon (b, iconArea[b].toFloat()),
                      juce::PathStrokeType (b == selected ? 3.2f : 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // etiquetas de frecuencia
    g.setColour (juce::Colour (0xffd2d2d2));
    g.setFont (juce::FontOptions (16.0f));
    const float marks[] = { 30, 100, 300, 1000, 3000, 10000 };
    const char* txt[] = { "30", "100", "300", "1k", "3k", "10k" };
    for (int i = 0; i < 6; ++i)
    {
        const float x = (float) graphB.getX() + (float) graphB.getWidth() * std::log (marks[i] / kMinHz) / std::log (kMaxHz / kMinHz);
        g.drawText (txt[i], juce::Rectangle<float> (x - 30.0f, (float) graphB.getBottom() + 6.0f, 60.0f, 22.0f), juce::Justification::centred);
    }

    // tabla con la columna seleccionada resaltada
    g.setColour (panelCol);
    g.fillRoundedRectangle (tableArea.toFloat(), 4.0f);
    g.setColour (borderCol);
    g.drawRoundedRectangle (tableArea.toFloat(), 4.0f, 1.0f);
    const int colW = tableArea.getWidth() / kNumBands;
    g.setColour (ui::bandColour (selected).withAlpha (0.14f));
    g.fillRoundedRectangle ((float) (tableArea.getX() + colW * selected + 2), (float) tableArea.getY() + 2.0f,
                            (float) colW - 4.0f, (float) tableArea.getHeight() - 4.0f, 3.0f);

    // panel de la banda seleccionada
    g.setColour (panelDark);
    g.fillRoundedRectangle (panelArea.toFloat(), 4.0f);
    g.setColour (borderCol);
    g.drawRoundedRectangle (panelArea.toFloat(), 4.0f, 1.0f);
    g.setColour (ui::bandColour (selected));
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    static const char* const kinds[kNumBands] = { "Shelf grave", "Campana", "Campana", "Campana", "Shelf agudo" };
    g.drawText ("BANDA " + juce::String (selected + 1) + "  \xE2\x80\xA2  " + juce::String::fromUTF8 (kinds[selected]),
                panelArea.getX() + 14, panelArea.getY() + 8, 340, 24, juce::Justification::centredLeft);

    // placas oscuras bajo las etiquetas de las perillas (estilo Fruity Blood Overdrive)
    auto drawPlate = [&] (const juce::Rectangle<int>& b)
    {
        const auto rf = b.toFloat().reduced (4.0f, 0.0f);
        g.setColour (plateCol);
        g.fillRoundedRectangle (rf, 3.5f);
        g.setColour (borderCol);
        g.drawRoundedRectangle (rf, 3.5f, 1.0f);
    };
    for (int i = 0; i < kBandKnobs; ++i)
        drawPlate (bandKnobs[i].label.getBounds());
    for (auto* k : { &inKnob, &outKnob, &mixKnob })
        drawPlate (k->label.getBounds());

    // marca
    g.setColour (juce::Colour (0xff8a8a8a));
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("SaturMB", 16, getHeight() - 30, 120, 20, juce::Justification::left);
}

void SaturMBContent::resized()
{
    const int W = getWidth();

    presetBox.setBounds (16, 8, 230, 28);
    saveBtn.setBounds (252, 8, 80, 28);
    abBtn.setBounds (338, 8, 44, 28);
    sizeBox.setBounds (400, 8, 170, 28);
    qualityLabel.setBounds (W - 250, 8, 80, 28);
    qualityBox.setBounds (W - 164, 8, 148, 28);

    graph.setBounds (0, 84, W, 240);

    tableArea = juce::Rectangle<int> (30, 358, W - 60, 170);
    const int colW = tableArea.getWidth() / kNumBands;
    for (int b = 0; b < kNumBands; ++b)
    {
        iconArea[b] = juce::Rectangle<int> (34, 22).withCentre ({ tableArea.getX() + colW * b + colW / 2, 62 });
        for (int row = 0; row < 5; ++row)
            cells[b][row]->setBounds (tableArea.getX() + colW * b + 6, tableArea.getY() + 8 + row * 32, colW - 12, 30);
    }

    panelArea = juce::Rectangle<int> (30, 540, W - 60, 176);
    const int bw = 70;
    bypassBtn.setBounds (panelArea.getRight() - 12 - bw, panelArea.getY() + 8, bw, 26);
    muteBtn.setBounds (bypassBtn.getX() - 6 - bw, panelArea.getY() + 8, bw, 26);
    soloBtn.setBounds (muteBtn.getX() - 6 - bw, panelArea.getY() + 8, bw, 26);

    const int kcol = (panelArea.getWidth() - 12) / kBandKnobs;
    for (int i = 0; i < kBandKnobs; ++i)
    {
        const int x = panelArea.getX() + 6 + kcol * i;
        bandKnobs[i].label.setBounds (x, panelArea.getY() + 40, kcol, 18);
        bandKnobs[i].slider.setBounds (x, panelArea.getY() + 58, kcol, 112);
    }

    const int ky = 744, kw = 100, kh = 104;
    inKnob.slider.setBounds (W / 2 - 250 - kw / 2, ky, kw, kh);
    outKnob.slider.setBounds (W / 2 - kw / 2, ky, kw, kh);
    mixKnob.slider.setBounds (W / 2 + 250 - kw / 2, ky, kw, kh);
    for (auto* k : { &inKnob, &outKnob, &mixKnob })
        k->label.setBounds (k->slider.getX(), ky - 20, kw, 20);
}

//==============================================================================
// Ventana redimensionable
//==============================================================================
float SaturMBAudioProcessorEditor::fitScaleToScreen()
{
    float s = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = d->userArea;
        if (area.getHeight() < 300 || area.getWidth() < 300)
            return 1.0f; // pantalla no detectada: tamano normal
        // margen amplio: la ventana de FL Studio anade barra de titulo y bordes
        s = juce::jmin (0.85f,
                        (float) (area.getHeight() - 200) / (float) SaturMBContent::kDesignH,
                        (float) (area.getWidth() - 80) / (float) SaturMBContent::kDesignW);
    }
    return juce::jlimit (0.5f, 1.0f, s);
}

SaturMBAudioProcessorEditor::SaturMBAudioProcessorEditor (SaturMBAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), content (p)
{
    float s = proc.uiScale.load(); // leer antes: setResizeLimits dispara resized() y lo sobrescribiria
    addAndMakeVisible (content);
    content.onSizeChosen = [this] (float scale)
    {
        setSize (juce::roundToInt ((float) SaturMBContent::kDesignW * scale),
                 juce::roundToInt ((float) SaturMBContent::kDesignH * scale));
    };

    const float w = (float) SaturMBContent::kDesignW, h = (float) SaturMBContent::kDesignH;
    // Evita bucles de redimensionado en FL Studio Patcher al usar setFixedAspectRatio con ventana incrustada;
    // el tamano se cambia desde el selector "Tamano de ventana" (50 %-125 %).
    setResizable (false, false);

    if (s < 0.5f || s > 1.5f)
        s = fitScaleToScreen();
    setSize (juce::roundToInt (w * s), juce::roundToInt (h * s));
}

void SaturMBAudioProcessorEditor::resized()
{
    if (getWidth() <= 0 || getHeight() <= 0)
        return;

    const float s = (float) getWidth() / (float) SaturMBContent::kDesignW;
    content.setBounds (0, 0, SaturMBContent::kDesignW, SaturMBContent::kDesignH);
    content.setTransform (juce::AffineTransform::scale (s));
    if (s >= 0.5f && s <= 1.5f)
        proc.uiScale = s;
}
