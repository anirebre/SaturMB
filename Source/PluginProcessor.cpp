#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace saturmb;

namespace
{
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

juce::String dbText (float v, int decimals = 1) { return (v > 0.0f ? "+" : "") + juce::String (v, decimals) + " dB"; }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout SaturMBAudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    const float defF[kNumBands] = { 60.0f, 109.54f, 316.23f, 1414.21f, 4000.0f };
    const float defG[kNumBands] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    const float defQ[kNumBands] = { 0.71f, 0.78f, 1.05f, 0.40f, 0.71f };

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
        auto id = [&] (int p) { return ParameterID { idFor (ids::prefix (p), b), 1 }; };

        layout.add (std::make_unique<AudioParameterFloat> (id (ids::F), n + "Frecuencia", fr, defF[b],
                        AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return freqToText (v); })
                            .withValueFromStringFunction ([] (const String& s) { return textToFreq (s); })));

        layout.add (std::make_unique<AudioParameterFloat> (id (ids::G), n + "Ganancia",
                        NormalisableRange<float> (kMinGainDb, kMaxGainDb, 0.01f), defG[b],
                        AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " dB"; })));

        layout.add (std::make_unique<AudioParameterFloat> (id (ids::Q), n + "Q", qr, defQ[b],
                        AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return String (v, 2); })));

        layout.add (std::make_unique<AudioParameterChoice> (id (ids::A), n + "Saturacion", algos, (int) Tubo));
        layout.add (std::make_unique<AudioParameterChoice> (id (ids::C), n + "Canal", chans, 0));

        layout.add (std::make_unique<AudioParameterFloat> (id (ids::D), n + "Drive",
                        NormalisableRange<float> (0.0f, 36.0f, 0.1f), 10.0f,
                        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));

        layout.add (std::make_unique<AudioParameterFloat> (id (ids::L), n + "Nivel",
                        NormalisableRange<float> (kMinLevelDb, 12.0f, 0.1f), 0.0f,
                        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
                            return v <= kMinLevelDb + 0.05f ? String ("-inf") : dbText (v); })));

        layout.add (std::make_unique<AudioParameterFloat> (id (ids::X), n + "Mezcla",
                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));

        layout.add (std::make_unique<AudioParameterFloat> (id (ids::Y), n + "Dinamica",
                        NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
                        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
                            if (std::fabs (v) < 0.005f) return String ("Off");
                            return String (v < 0.0f ? "Gate " : "Comp ") + String (roundToInt (std::fabs (v) * 100.0f)) + " %"; })));

        static const char* const toneNames[4] = { "Graves", "Medios", "Agudos", "Presencia" };
        for (int k = 0; k < 4; ++k)
            layout.add (std::make_unique<AudioParameterFloat> (id (ids::TB + k), n + toneNames[k],
                            NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return dbText (v); })));

        layout.add (std::make_unique<AudioParameterBool> (id (ids::SO), n + "Solo", false));
        layout.add (std::make_unique<AudioParameterBool> (id (ids::MU), n + "Mute", false));
        layout.add (std::make_unique<AudioParameterBool> (id (ids::BY), n + "Bypass", false));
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
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "os", 1 }, "Calidad",
                    StringArray { "Normal", "Buena 2x", "Alta 4x", "M\xC3\xA1xima 8x" }, 1));
    return layout;
}

SaturMBAudioProcessor::SaturMBAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SaturMB", createLayout())
{
    for (int b = 0; b < kNumBands; ++b)
        for (int p = 0; p < ids::Count; ++p)
            bandP[b][p] = apvts.getRawParameterValue (idFor (ids::prefix (p), b));
    inputP = apvts.getRawParameterValue ("input");
    outputP = apvts.getRawParameterValue ("output");
    mixP = apvts.getRawParameterValue ("mix");
    osP = apvts.getRawParameterValue ("os");

    for (int i = 0; i < 3; ++i)
        oversamplers[i] = std::make_unique<juce::dsp::Oversampling<float>> (
            2, (size_t) (i + 1), juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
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
        auto v = [&] (int p) { return bandP[b][p]->load(); };
        BandParams p;
        p.freq = v (ids::F);
        p.gainDb = v (ids::G);
        p.q = v (ids::Q);
        p.algo = (int) v (ids::A);
        p.chan = (int) v (ids::C);
        p.driveDb = v (ids::D);
        p.levelDb = v (ids::L);
        p.mix = v (ids::X) * 0.01f;
        p.dyn = v (ids::Y);
        for (int k = 0; k < kNumTone; ++k)
            p.toneDb[k] = v (ids::TB + k);
        p.solo = v (ids::SO) > 0.5f;
        p.mute = v (ids::MU) > 0.5f;
        p.bypass = v (ids::BY) > 0.5f;
        engine.setTarget (b, p);
    }
    inGain.setTargetValue (juce::Decibels::decibelsToGain (inputP->load()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outputP->load()));
    mixSm.setTargetValue (mixP->load() * 0.01f);
}

void SaturMBAudioProcessor::selectOversampling (int index)
{
    index = juce::jlimit (0, 3, index);
    const int factor = 1 << index;
    osIndex = index;

    engine.prepare (currentRate * factor);
    mixSm.reset (currentRate * factor, 0.02);
    pullParameters();
    mixSm.setCurrentAndTargetValue (mixSm.getTargetValue());
    engine.snapToTargets();

    int latency = 0;
    if (index > 0)
    {
        oversamplers[index - 1]->reset();
        latency = juce::roundToInt (oversamplers[index - 1]->getLatencyInSamples());
    }
    setLatencySamples (latency);
}

void SaturMBAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentRate = sampleRate;
    hostSampleRate = sampleRate;
    maxBlockSize = juce::jmax (1, samplesPerBlock);
    for (auto& o : oversamplers)
        o->initProcessing ((size_t) maxBlockSize);

    inGain.reset (sampleRate, 0.02);
    outGain.reset (sampleRate, 0.02);
    pullParameters();
    inGain.setCurrentAndTargetValue (inGain.getTargetValue());
    outGain.setCurrentAndTargetValue (outGain.getTargetValue());

    selectOversampling ((int) osP->load());
    scope.fill (0.0f);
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
    if ((int) osP->load() != osIndex)
        selectOversampling ((int) osP->load());

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = inGain.getNextValue();
        l[i] *= g;
        r[i] *= g;
    }

    auto runEngine = [this] (float* L, float* R, int n)
    {
        for (int pos = 0; pos < n; pos += kChunk)
        {
            const int chunk = juce::jmin (kChunk, n - pos);
            engine.advance (chunk);
            for (int i = 0; i < chunk; ++i)
                engine.process (L[pos + i], R[pos + i], mixSm.getNextValue());
        }
    };

    if (osIndex == 0)
    {
        runEngine (l, r, numSamples);
    }
    else
    {
        auto& os = *oversamplers[osIndex - 1];
        juce::dsp::AudioBlock<float> block (buffer);

        for (int start = 0; start < numSamples; start += maxBlockSize)
        {
            const int len = juce::jmin (maxBlockSize, numSamples - start);
            auto sub = block.getSubBlock ((size_t) start, (size_t) len);
            auto osBlock = os.processSamplesUp (sub);
            runEngine (osBlock.getChannelPointer (0), osBlock.getChannelPointer (1), (int) osBlock.getNumSamples());
            os.processSamplesDown (sub);
        }
    }

    int pos = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = outGain.getNextValue();
        l[i] *= g;
        r[i] *= g;
        scope[(size_t) ((pos + i) & (kScopeSize - 1))] = 0.5f * (l[i] + r[i]);
    }
    scopePos.store ((pos + numSamples) & (kScopeSize - 1), std::memory_order_release);
}

void SaturMBAudioProcessor::copyScope (float* dest, int n) const
{
    const int end = scopePos.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        dest[i] = scope[(size_t) ((end - n + i + kScopeSize * 2) & (kScopeSize - 1))];
}

juce::AudioProcessorEditor* SaturMBAudioProcessor::createEditor()
{
    return new SaturMBAudioProcessorEditor (*this);
}

void SaturMBAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
    {
        xml->setAttribute ("uiScale", (double) uiScale.load());
        copyXmlToBinary (*xml, destData);
    }
}

void SaturMBAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            uiScale = (float) xml->getDoubleAttribute ("uiScale", 0.0);
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
        }
}

//==============================================================================
// Presets
//==============================================================================
const juce::StringArray& SaturMBAudioProcessor::getFactoryPresetNames()
{
    static const juce::StringArray names {
        "Init", "Calor de cinta", "Grave con cuerpo", "Brillo de v\xC3\xA1lvula",
        "Guitarra rota", "Lo-fi", "Master suave", "Voz con mordida" };
    return names;
}

void SaturMBAudioProcessor::loadFactoryPreset (int index)
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    auto set = [this] (const juce::String& id, float v)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    // b, estilo, frecuencia, ganancia, drive, mezcla, nivel, dinamica, graves, medios, agudos, presencia, canal
    auto band = [&] (int b, int algo, float f, float g, float drive, float mix = 100.0f, float level = 0.0f,
                     float dyn = 0.0f, float tb = 0.0f, float tm = 0.0f, float tt = 0.0f, float tp = 0.0f, int chan = 0)
    {
        set (idFor ("a", b), (float) algo);
        set (idFor ("f", b), f);
        set (idFor ("g", b), g);
        set (idFor ("d", b), drive);
        set (idFor ("x", b), mix);
        set (idFor ("l", b), level);
        set (idFor ("y", b), dyn);
        set (idFor ("tb", b), tb);
        set (idFor ("tm", b), tm);
        set (idFor ("tt", b), tt);
        set (idFor ("tp", b), tp);
        set (idFor ("c", b), (float) chan);
    };

    switch (index)
    {
        case 1: // Calor de cinta
            band (0, Cinta, 60.0f, 5.0f, 8.0f, 100.0f, 0.0f, 0.0f, 2.0f);
            band (1, Cinta, 200.0f, 6.0f, 9.0f);
            band (2, Cinta, 700.0f, 5.0f, 8.0f);
            band (3, Cinta, 2500.0f, 3.0f, 6.0f, 80.0f, -2.0f);
            band (4, Calido, 9000.0f, 2.0f, 5.0f, 60.0f, -4.0f, 0.0f, 0.0f, 0.0f, -3.0f);
            break;
        case 2: // Grave con cuerpo
            band (0, Transformador, 55.0f, 9.0f, 12.0f, 100.0f, 0.0f, 0.2f, 3.0f);
            band (1, Tubo, 150.0f, 7.0f, 10.0f);
            band (2, Limpio, 700.0f, 0.0f, 0.0f);
            band (3, Limpio, 2500.0f, 0.0f, 0.0f);
            band (4, Limpio, 9000.0f, 0.0f, 0.0f);
            break;
        case 3: // Brillo de valvula
            band (0, Limpio, 60.0f, 0.0f, 0.0f);
            band (1, Tubo, 250.0f, 3.0f, 8.0f, 70.0f);
            band (2, Tubo, 1000.0f, 5.0f, 10.0f, 100.0f, -1.0f);
            band (3, Calido, 3500.0f, 8.0f, 12.0f, 100.0f, -2.0f, 0.0f, 0.0f, 0.0f, 2.0f);
            band (4, Calido, 10000.0f, 6.0f, 10.0f, 80.0f, -3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f);
            break;
        case 4: // Guitarra rota
            band (0, Duro, 80.0f, 3.0f, 14.0f, 80.0f);
            band (1, Ampli, 250.0f, 6.0f, 20.0f, 100.0f, -2.0f);
            band (2, Ampli, 900.0f, 9.0f, 24.0f, 100.0f, -4.0f, 0.3f);
            band (3, Foldback, 3000.0f, 4.0f, 18.0f, 40.0f, -8.0f);
            band (4, Diodo, 8000.0f, 3.0f, 12.0f, 60.0f, -6.0f);
            break;
        case 5: // Lo-fi
            band (0, Cinta, 60.0f, 4.0f, 10.0f);
            band (1, Bits, 180.0f, 6.0f, 14.0f, 70.0f);
            band (2, Destruir, 800.0f, 7.0f, 12.0f, 45.0f, -3.0f);
            band (3, Difuso, 3000.0f, 5.0f, 14.0f, 60.0f);
            band (4, Cinta, 9000.0f, 2.0f, 6.0f, 100.0f, -6.0f, 0.0f, 0.0f, 0.0f, -6.0f);
            break;
        case 6: // Master suave
            band (0, Transformador, 50.0f, 2.0f, 6.0f, 40.0f);
            band (1, Cinta, 200.0f, 2.0f, 6.0f, 40.0f);
            band (2, Calido, 800.0f, 1.5f, 5.0f, 35.0f);
            band (3, Tubo, 3000.0f, 2.0f, 6.0f, 40.0f);
            band (4, Calido, 10000.0f, 2.0f, 5.0f, 35.0f, -2.0f);
            set ("mix", 70.0f);
            break;
        case 7: // Voz con mordida
            band (0, Limpio, 70.0f, 0.0f, 0.0f);
            band (1, Tubo, 220.0f, 3.0f, 8.0f, 60.0f);
            band (2, Ampli, 1200.0f, 6.0f, 12.0f, 50.0f, -2.0f, 0.2f);
            band (3, Transformador, 3500.0f, 7.0f, 12.0f, 60.0f, -2.0f, 0.0f, 0.0f, 0.0f, 1.0f);
            band (4, Calido, 10000.0f, 4.0f, 8.0f, 50.0f, -4.0f, -0.2f);
            break;
        default: // 0 = Init
            break;
    }
}

juce::File SaturMBAudioProcessor::getPresetDir()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("SaturMB").getChildFile ("Presets");
}

juce::StringArray SaturMBAudioProcessor::getUserPresetNames() const
{
    juce::StringArray names;
    for (const auto& f : getPresetDir().findChildFiles (juce::File::findFiles, false, "*.xml"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool SaturMBAudioProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty())
        return false;
    auto dir = getPresetDir();
    if (! dir.createDirectory().wasOk())
        return false;
    if (auto xml = apvts.copyState().createXml())
        return xml->writeTo (dir.getChildFile (clean + ".xml"));
    return false;
}

bool SaturMBAudioProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (getPresetDir().getChildFile (juce::File::createLegalFileName (name) + ".xml"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    return true;
}

int SaturMBAudioProcessor::toggleAB()
{
    abSlot[abCurrent] = apvts.copyState();
    abCurrent ^= 1;
    if (abSlot[abCurrent].isValid())
        apvts.replaceState (abSlot[abCurrent]);
    else
        abSlot[abCurrent] = apvts.copyState(); // la primera vez, B parte como copia de A
    return abCurrent;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SaturMBAudioProcessor();
}
