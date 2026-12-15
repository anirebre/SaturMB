#pragma once
#include "PluginProcessor.h"

namespace ui
{
inline juce::Colour bandColour (int b)
{
    static const juce::uint32 c[saturmb::kNumBands] = { 0xffd63af0, 0xff8a4cf5, 0xff6a5cf5, 0xff4a8df5, 0xff3fb4ee };
    return juce::Colour (c[b]);
}
} // namespace ui

// Celda de texto editable ligada a un parametro (arrastrar, doble clic = escribir, clic = menu en parametros de lista)
class ValueCell : public juce::Component
{
public:
    ValueCell (juce::RangedAudioParameter& p, juce::Colour c, bool cyclesOnClick = false);
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void resized() override { if (editor) editor->setBounds (getLocalBounds()); }

private:
    void commitEdit();
    juce::RangedAudioParameter& param;
    juce::Colour colour;
    bool isChoice, cycles, hover = false, dragged = false;
    float dragStartValue = 0.0f;
    std::unique_ptr<juce::TextEditor> editor;
};

// Grafico de las 5 bandas con puntos arrastrables
class BandGraph : public juce::Component, private juce::Timer
{
public:
    explicit BandGraph (SaturMBAudioProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override { repaint(); }
    float freqToX (float f) const;
    float xToFreq (float x) const;
    float gainToY (float g) const;
    float yToGain (float y) const;
    juce::Point<float> dotPos (int b) const;
    int hitTest (juce::Point<float>) const;
    juce::RangedAudioParameter* par (const char* prefix, int b) const;
    void setParam (juce::RangedAudioParameter* p, float realValue);
    float getParam (const char* prefix, int b) const;

    SaturMBAudioProcessor& proc;
    int hovered = -1, dragging = -1;
};

class DarkKnobLnF : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

class SaturMBAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SaturMBAudioProcessorEditor (SaturMBAudioProcessor&);
    ~SaturMBAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    void makeKnob (Knob&, const juce::String& text, const char* id, juce::Colour c);

    SaturMBAudioProcessor& proc;
    DarkKnobLnF lnf;
    BandGraph graph;
    std::unique_ptr<ValueCell> cells[saturmb::kNumBands][5];
    Knob inKnob, outKnob, mixKnob;
    juce::Rectangle<int> tableArea, iconArea[saturmb::kNumBands];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SaturMBAudioProcessorEditor)
};
