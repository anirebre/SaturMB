#include "PluginEditor.h"

using namespace saturmb;

namespace
{
constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f;
const juce::Colour bgTop (0xff101a4c), bgMid (0xff0c1038), bgBottom (0xff0f0f2a), panelCol (0xff23233f);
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
    editor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff111128));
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
    startTimerHz (30);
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

// El area del grafico deja un margen superior para el pico de 15 dB y la linea base abajo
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

void BandGraph::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float w = bounds.getWidth(), baseY = gainToY (0.0f);

    // rejilla
    g.setColour (juce::Colour (0xff2b3a7a).withAlpha (0.35f));
    for (float decade = 10.0f; decade <= 10000.0f; decade *= 10.0f)
        for (int m = 1; m <= 9; ++m)
        {
            const float f = decade * (float) m;
            if (f < kMinHz || f > kMaxHz) continue;
            const float x = freqToX (f);
            g.drawVerticalLine ((int) x, 0.0f, bounds.getBottom());
        }
    for (int i = 0; i <= 4; ++i)
        g.drawHorizontalLine ((int) gainToY (kMaxGainDb * (float) i / 4.0f), 0.0f, w);

    // curvas por banda (respuesta de cada filtro, base = 0 dB)
    const double fsDisplay = 44100.0;
    for (int b = 0; b < kNumBands; ++b)
    {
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
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.85f), 0.0f, topY, c.withAlpha (0.30f), 0.0f, baseY, false));
        g.fillPath (path);
    }

    // puntos
    for (int b = 0; b < kNumBands; ++b)
    {
        const auto p = dotPos (b);
        const float r = (b == hovered || b == dragging) ? 9.0f : 7.0f;
        if (b == hovered || b == dragging)
        {
            g.setColour (ui::bandColour (b).withAlpha (0.35f));
            g.fillEllipse (p.x - 15.0f, p.y - 15.0f, 30.0f, 30.0f);
        }
        g.setColour (juce::Colours::white);
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }
}

void BandGraph::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitTest (e.position);
    if (h != hovered) { hovered = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void BandGraph::mouseDown (const juce::MouseEvent& e)
{
    dragging = hitTest (e.position);
    if (dragging >= 0)
    {
        par ("f", dragging)->beginChangeGesture();
        par ("g", dragging)->beginChangeGesture();
    }
}

void BandGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;
    setParam (par ("f", dragging), juce::jlimit (kMinHz, kMaxHz, xToFreq (e.position.x)));
    setParam (par ("g", dragging), yToGain (e.position.y));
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
// Knob look
//==============================================================================
void DarkKnobLnF::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    const auto r = juce::Rectangle<float> (d, d).withCentre (area.getCentre());
    const auto c = s.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path track;
    track.addCentredArc (r.getCentreX(), r.getCentreY(), d / 2.0f, d / 2.0f, 0.0f, start, end, true);
    g.setColour (juce::Colour (0xff25254a));
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float angle = start + pos * (end - start);
    // para Entrada/Salida el arco parte del centro; para Mezcla desde el inicio
    const float from = s.getProperties()["bipolar"] ? start + 0.5f * (end - start) : start;
    juce::Path val;
    val.addCentredArc (r.getCentreX(), r.getCentreY(), d / 2.0f, d / 2.0f, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (c);
    g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
// Editor
//==============================================================================
SaturMBAudioProcessorEditor::SaturMBAudioProcessorEditor (SaturMBAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), graph (p)
{
    setLookAndFeel (&lnf);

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
            addAndMakeVisible (*cell);
    }

    makeKnob (inKnob, "Entrada", "input", ui::bandColour (0));
    makeKnob (outKnob, "Salida", "output", ui::bandColour (2));
    makeKnob (mixKnob, "Mezcla", "mix", ui::bandColour (4));
    inKnob.slider.getProperties().set ("bipolar", true);
    outKnob.slider.getProperties().set ("bipolar", true);

    setSize (900, 700); // al final: resized() usa los componentes ya creados
}

SaturMBAudioProcessorEditor::~SaturMBAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void SaturMBAudioProcessorEditor::makeKnob (Knob& k, const juce::String& text, const char* id, juce::Colour c)
{
    k.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, c);
    k.slider.setColour (juce::Slider::textBoxTextColourId, c.brighter (0.2f));
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k.slider.setDoubleClickReturnValue (true, juce::String (id) == "mix" ? 100.0 : 0.0);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, juce::Colour (0xffb8bde0));
    k.label.setFont (juce::FontOptions (16.0f));
    addAndMakeVisible (k.label);

    k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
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

void SaturMBAudioProcessorEditor::paint (juce::Graphics& g)
{
    const int W = getWidth();
    const auto graphB = graph.getBounds();

    g.setGradientFill (juce::ColourGradient (bgTop, 0.0f, 0.0f, bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (bgMid.withAlpha (0.0f), 0.0f, (float) graphB.getY(),
                                             bgMid.withAlpha (0.6f), 0.0f, (float) graphB.getBottom(), false));
    g.fillRect (0, graphB.getY(), W, graphB.getHeight());

    // iconos de tipo de filtro
    for (int b = 0; b < kNumBands; ++b)
    {
        g.setColour (ui::bandColour (b));
        g.strokePath (bandIcon (b, iconArea[b].toFloat()), juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // etiquetas de frecuencia
    g.setColour (juce::Colour (0xffd9dcf5));
    g.setFont (juce::FontOptions (16.0f));
    const float marks[] = { 30, 100, 300, 1000, 3000, 10000 };
    const char* txt[] = { "30", "100", "300", "1k", "3k", "10k" };
    for (int i = 0; i < 6; ++i)
    {
        const float x = (float) graphB.getX() + (float) graphB.getWidth() * std::log (marks[i] / kMinHz) / std::log (kMaxHz / kMinHz);
        g.drawText (txt[i], juce::Rectangle<float> (x - 30.0f, (float) graphB.getBottom() + 6.0f, 60.0f, 22.0f), juce::Justification::centred);
    }

    // tabla
    g.setColour (panelCol);
    g.fillRoundedRectangle (tableArea.toFloat(), 3.0f);

    // marca
    g.setColour (juce::Colour (0xff6c70a8));
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("SaturMB", 16, getHeight() - 30, 120, 20, juce::Justification::left);
}

void SaturMBAudioProcessorEditor::resized()
{
    const int W = getWidth();
    graph.setBounds (0, 64, W, 250);

    const int colW = (tableArea = juce::Rectangle<int> (30, 350, W - 60, 190)).getWidth() / kNumBands;
    for (int b = 0; b < kNumBands; ++b)
    {
        iconArea[b] = juce::Rectangle<int> (30, 20, 34, 22).withCentre ({ tableArea.getX() + colW * b + colW / 2, 32 });
        for (int row = 0; row < 5; ++row)
            cells[b][row]->setBounds (tableArea.getX() + colW * b + 6, tableArea.getY() + 10 + row * 34, colW - 12, 30);
    }

    const int ky = 590, kw = 100, kh = 74;
    inKnob.slider.setBounds (W / 2 - 250 - kw / 2, ky, kw, kh + 20);
    outKnob.slider.setBounds (W / 2 - kw / 2, ky, kw, kh + 20);
    mixKnob.slider.setBounds (W / 2 + 250 - kw / 2, ky, kw, kh + 20);
    inKnob.label.setBounds (inKnob.slider.getX(), ky - 20, kw, 20);
    outKnob.label.setBounds (outKnob.slider.getX(), ky - 20, kw, 20);
    mixKnob.label.setBounds (mixKnob.slider.getX(), ky - 20, kw, 20);
}
