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

    juce::AudioProcessorValueTreeState apvts;

private:
    void pullParameters();

    static constexpr int kChunk = 32;

    saturmb::SaturEngine engine;
    juce::dsp::Oversampling<float> oversampling { 2, 1,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    juce::SmoothedValue<float> inGain, outGain, mixSm;
    int maxBlockSize = 512;

    std::atomic<float>* freqP[saturmb::kNumBands] {};
    std::atomic<float>* gainP[saturmb::kNumBands] {};
    std::atomic<float>* qP[saturmb::kNumBands] {};
    std::atomic<float>* algoP[saturmb::kNumBands] {};
    std::atomic<float>* chanP[saturmb::kNumBands] {};
    std::atomic<float>* inputP = nullptr;
    std::atomic<float>* outputP = nullptr;
    std::atomic<float>* mixP = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SaturMBAudioProcessor)
};
