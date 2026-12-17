#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Engine.h"

class SaturMBAudioProcessor : public juce::AudioProcessor
{
public:
    SaturMBAudioProcessor();
    ~SaturMBAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String idFor (const char* prefix, int band) { return juce::String (prefix) + juce::String (band + 1); }

    // Presets
    static const juce::StringArray& getFactoryPresetNames();
    void loadFactoryPreset (int index);
    static juce::File getPresetDir();
    juce::StringArray getUserPresetNames() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);

    // A/B: devuelve el slot activo (0 = A, 1 = B)
    int toggleAB();
    int getABSlot() const { return abCurrent; }

    // Espectro: copia las ultimas n muestras (mono) de la salida
    void copyScope (float* dest, int n) const;
    double getHostSampleRate() const { return hostSampleRate.load(); }

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> uiScale { 0.0f }; // tamano de la ventana (0 = automatico)

private:
    void pullParameters();
    void selectOversampling (int index);

    static constexpr int kChunk = 32;
    static constexpr int kScopeSize = 8192;

    saturmb::SaturEngine engine;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversamplers[3]; // 2x, 4x, 8x
    int osIndex = -1; // 0 = sin oversampling, 1..3 = 2x/4x/8x

    juce::SmoothedValue<float> inGain, outGain, mixSm;
    int maxBlockSize = 512;
    double currentRate = 44100.0;
    std::atomic<double> hostSampleRate { 44100.0 };

    std::atomic<float>* bandP[saturmb::kNumBands][16] {};
    std::atomic<float>* inputP = nullptr;
    std::atomic<float>* outputP = nullptr;
    std::atomic<float>* mixP = nullptr;
    std::atomic<float>* osP = nullptr;

    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopePos { 0 };

    juce::ValueTree abSlot[2];
    int abCurrent = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SaturMBAudioProcessor)
};

// Identificadores de parametros por banda (prefijo + numero de banda)
namespace ids
{
enum BandParam { F, G, Q, A, C, D, L, X, Y, TB, TM, TT, TP, SO, MU, BY, Count };
inline const char* prefix (int p)
{
    static const char* const n[Count] = { "f", "g", "q", "a", "c", "d", "l", "x", "y", "tb", "tm", "tt", "tp", "so", "mu", "by" };
    return n[p];
}
} // namespace ids
