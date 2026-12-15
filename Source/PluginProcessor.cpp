#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace saturmb;

namespace
{
juce::String idFor (const char* prefix, int band) { return juce::String (prefix) + juce::String (band + 1); }

juce::String freqToText (float v)
{
    if (v >= 1000.0f) return juce::String (v / 1000.0f, 2) + " kHz";
    return juce::String (v, v < 100.0f ? 2 : 1) + " Hz";
}

float textToFreq (const juce::String& s)
{
    const auto t = s.trim().toLowerCase();
    float v = t.getFloatValue();
    if (t.contains ("k")) v *= 1000.0f;
    return v;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout SaturMBAudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    const float defF[kNumBands] = { 42.08f, 164.0f, 632.5f, 2460.0f, 9600.0f };
    const float defG[kNumBands] = { 6.0f, 6.0f, 9.0f, 6.0f, 6.0f };

    StringArray algos;
    for (int i = 0; i < NumAlgos; ++i)
        algos.add (String::fromUTF8 (algoNames[i]));
    const StringArray chans { "Stereo", "Mid", "Side" };

    for (int b = 0; b < kNumBands; ++b)
    {
        NormalisableRange<float> fr (20.0f, 20000.0f, 0.01f);
        fr.setSkewForCentre (1000.0f);
        NormalisableRange<float> qr (0.1f, 10.0f, 0.01f);
        qr.setSkewForCentre (1.0f);

        const String n = "Banda " + String (b + 1) + " ";

        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idFor ("f", b), 1 }, n + "Frecuencia", fr, defF[b],
                        AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return freqToText (v); })
                            .withValueFromStringFunction ([] (const String& s) { return textToFreq (s); })));

        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idFor ("g", b), 1 }, n + "Ganancia",
                        NormalisableRange<float> (kMinGainDb, kMaxGainDb, 0.01f), defG[b],
                        AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " dB"; })));

        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idFor ("q", b), 1 }, n + "Q", qr, 0.71f,
                        AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return String (v, 2); })));

        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { idFor ("a", b), 1 }, n + "Saturacion", algos, (int) Tubo));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { idFor ("c", b), 1 }, n + "Canal", chans, 0));
    }

    auto dbAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Entrada",
                    NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Salida",
                    NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mezcla",
                    NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                    AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));
    return layout;
}

SaturMBAudioProcessor::SaturMBAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SaturMB", createLayout())
{
    for (int b = 0; b < kNumBands; ++b)
    {
        freqP[b] = apvts.getRawParameterValue (idFor ("f", b));
        gainP[b] = apvts.getRawParameterValue (idFor ("g", b));
        qP[b] = apvts.getRawParameterValue (idFor ("q", b));
        algoP[b] = apvts.getRawParameterValue (idFor ("a", b));
        chanP[b] = apvts.getRawParameterValue (idFor ("c", b));
    }
    inputP = apvts.getRawParameterValue ("input");
    outputP = apvts.getRawParameterValue ("output");
    mixP = apvts.getRawParameterValue ("mix");
}

bool SaturMBAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SaturMBAudioProcessor::pullParameters()
{
    for (int b = 0; b < kNumBands; ++b)
    {
        BandParams p;
        p.freq = freqP[b]->load();
        p.gainDb = gainP[b]->load();
        p.q = qP[b]->load();
        p.algo = (int) algoP[b]->load();
        p.chan = (int) chanP[b]->load();
        engine.setTarget (b, p);
    }
    inGain.setTargetValue (juce::Decibels::decibelsToGain (inputP->load()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outputP->load()));
    mixSm.setTargetValue (mixP->load() * 0.01f);
}

void SaturMBAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlockSize = juce::jmax (1, samplesPerBlock);
    oversampling.initProcessing ((size_t) maxBlockSize);
    oversampling.reset();
    setLatencySamples (juce::roundToInt (oversampling.getLatencyInSamples()));

    engine.prepare (sampleRate * 2.0);
    inGain.reset (sampleRate, 0.02);
    outGain.reset (sampleRate, 0.02);
    mixSm.reset (sampleRate * 2.0, 0.02);

    pullParameters();
    inGain.setCurrentAndTargetValue (inGain.getTargetValue());
    outGain.setCurrentAndTargetValue (outGain.getTargetValue());
    mixSm.setCurrentAndTargetValue (mixSm.getTargetValue());
    engine.snapToTargets();
}

void SaturMBAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (buffer.getNumChannels() < 2)
        return;

    pullParameters();

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = inGain.getNextValue();
        l[i] *= g;
        r[i] *= g;
    }

    juce::dsp::AudioBlock<float> block (buffer);

    for (int start = 0; start < numSamples; start += maxBlockSize)
    {
        const int len = juce::jmin (maxBlockSize, numSamples - start);
        auto sub = block.getSubBlock ((size_t) start, (size_t) len);
        auto osBlock = oversampling.processSamplesUp (sub);

        const int n = (int) osBlock.getNumSamples();
        float* L = osBlock.getChannelPointer (0);
        float* R = osBlock.getChannelPointer (1);

        for (int pos = 0; pos < n; pos += kChunk)
        {
            const int chunk = juce::jmin (kChunk, n - pos);
            engine.advance (chunk);
            for (int i = 0; i < chunk; ++i)
                engine.process (L[pos + i], R[pos + i], mixSm.getNextValue());
        }

        oversampling.processSamplesDown (sub);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = outGain.getNextValue();
        l[i] *= g;
        r[i] *= g;
    }
}

juce::AudioProcessorEditor* SaturMBAudioProcessor::createEditor()
{
    return new SaturMBAudioProcessorEditor (*this);
}

void SaturMBAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SaturMBAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SaturMBAudioProcessor();
}
