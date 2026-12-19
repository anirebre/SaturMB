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

    std::function<void()> onTouch; // se llama al pulsar (para seleccionar la banda)

private:
    void commitEdit();
    juce::RangedAudioParameter& param;
    juce::Colour colour;
    bool isChoice, cycles, hover = false, dragged = false;
    float dragStartValue = 0.0f;
    std::unique_ptr<juce::TextEditor> editor;
};

// Grafico de las 5 bandas con puntos arrastrables y analizador de espectro
class BandGraph : public juce::Component, private juce::Timer
{
public:
    explicit BandGraph (SaturMBAudioProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int selected = 0;
    std::function<void (int)> onSelect;

private:
    void timerCallback() override;
    float freqToX (float f) const;
    float xToFreq (float x) const;
    float gainToY (float g) const;
    float yToGain (float y) const;
    juce::Point<float> dotPos (int b) const;
    int hitTest (juce::Point<float>) const;
    juce::RangedAudioParameter* par (const char* prefix, int b) const;
    void setParam (juce::RangedAudioParameter* p, float realValue);
    float getParam (const char* prefix, int b) const;
    void drawSpectrum (juce::Graphics&, float baseY);

    static constexpr int kFftOrder = 11, kFftSize = 1 << kFftOrder;

    SaturMBAudioProcessor& proc;
    int hovered = -1, dragging = -1;
    bool mouseInside = false;
    juce::Point<float> mousePos {};

    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 2 * kFftSize> fftBuf {};
    std::array<float, kFftSize / 2> spec {};
};

class DarkKnobLnF : public juce::LookAndFeel_V4
{
public:
    DarkKnobLnF();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

// Contenido de la interfaz con tamano de diseno fijo (900x860); el editor lo escala
class SaturMBContent : public juce::Component
{
public:
    static constexpr int kDesignW = 900, kDesignH = 860;
    std::function<void (float)> onSizeChosen; // el editor cambia el tamano de la ventana
    explicit SaturMBContent (SaturMBAudioProcessor&);
    ~SaturMBContent() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> attach;
    };

    void makeKnob (Knob&, const juce::String& text, bool bipolar);
    void selectBand (int b);
    void refreshPresets (const juce::String& selectName = {});
    void askPresetName();

    SaturMBAudioProcessor& proc;
    DarkKnobLnF lnf;
    BandGraph graph;
    std::unique_ptr<ValueCell> cells[saturmb::kNumBands][5];

    // controles por banda (del panel de la banda seleccionada): Drive, Dinamica, Mezcla, Nivel, Graves, Medios, Agudos, Presencia
    static constexpr int kBandKnobs = 8;
    Knob bandKnobs[kBandKnobs];
    juce::TextButton soloBtn { "Solo" }, muteBtn { "Mute" }, bypassBtn { "Bypass" };
    std::unique_ptr<ButtonAtt> soloAtt, muteAtt, bypassAtt;

    Knob inKnob, outKnob, mixKnob;
    std::unique_ptr<SliderAtt> inAtt, outAtt, mixAtt;

    juce::ComboBox presetBox, qualityBox;
    juce::TextButton saveBtn { "Guardar" }, abBtn { "A" };
    juce::Label qualityLabel;
    std::unique_ptr<ComboAtt> qualityAtt;

    juce::ComboBox sizeBox;

    int selected = 0;
    juce::Rectangle<int> tableArea, panelArea, iconArea[saturmb::kNumBands];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SaturMBContent)
};

// Ventana del plugin: redimensionable (proporcion fija) y escala el contenido
class SaturMBAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SaturMBAudioProcessorEditor (SaturMBAudioProcessor&);
    void resized() override;

private:
    static float fitScaleToScreen();
    SaturMBAudioProcessor& proc;
    SaturMBContent content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SaturMBAudioProcessorEditor)
};
