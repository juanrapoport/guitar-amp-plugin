#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "State/ParameterIDs.h"

ToneForgeAudioProcessor::ToneForgeAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ToneForgeState", ParamIDs::createParameterLayout()),
      presetManager(*this)
{
    presetManager.loadFactoryPreset(0);
}

void ToneForgeAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(std::max(1, samplesPerBlock));
    spec.numChannels = static_cast<juce::uint32>(std::max(1, getTotalNumOutputChannels()));

    inputStage.prepare(spec);
    signalChain.prepare(spec);
    toneMatchEngine.prepare(spec);
    outputStage.prepare(spec);
    lastReportedLatency = -1;
}

void ToneForgeAudioProcessor::releaseResources()
{
    inputStage.reset();
    signalChain.reset();
    toneMatchEngine.reset();
    outputStage.reset();
}

bool ToneForgeAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;

    const auto inSet = layouts.getMainInputChannelSet();
    if (inSet != juce::AudioChannelSet::mono() && inSet != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void ToneForgeAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();

    // If mono input into stereo output, mirror channel 0 -> channel 1 so guitar plays in stereo
    if (totalNumInputChannels == 1 && totalNumOutputChannels >= 2)
    {
        buffer.copyFrom(1, 0, buffer, 0, 0, buffer.getNumSamples());
    }
    else
    {
        for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
            buffer.clear(i, 0, buffer.getNumSamples());
    }

    // 0. Process MIDI Learn & CC mappings
    midiLearn.processMidiBuffer(midiMessages, apvts);

    // Query host BPM for tempo-synced delay
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto hostBpm = pos->getBpm())
                if (*hostBpm > 20.0)
                    bpm = *hostBpm;
        }
    }

    ToneForge::ProcessContextInfo ctx;
    ctx.sampleRate = currentSampleRate;
    ctx.bpm = bpm;
    ctx.oversamplingIndex = static_cast<int>(apvts.getRawParameterValue(ParamIDs::oversampling)->load());

    // 1. Fixed Input Stage (Gain, Smart Noise Gate, Tuner, Input Meter)
    inputStage.updateParameters(apvts);
    inputStage.process(buffer);

    // 2. User-Reorderable Signal Chain (Pedals, Amp, EQ, Cabinet)
    signalChain.process(buffer, apvts, ctx);

    // 2b. Optional Tone Matching Stage (Compressor -> Oversampled WaveShaper -> 10-band EQ -> Cepstral IR)
    toneMatchEngine.updateParameters(apvts, ctx.oversamplingIndex);
    toneMatchEngine.process(buffer);

    // Report convolution + oversampling latency to the DAW host whenever it changes
    const int newLatency = toneMatchEngine.getLatencySamples();
    if (newLatency != lastReportedLatency)
    {
        lastReportedLatency = newLatency;
        setLatencySamples(newLatency);
    }

    // 3. Fixed Output Stage (Rubber Band Pitch Shifter ±12st, Master Volume, Output Meter)
    outputStage.updateParameters(apvts);
    outputStage.process(buffer);
}

int ToneForgeAudioProcessor::getNumPrograms()
{
    return std::max(1, presetManager.getNumFactoryPresets());
}

int ToneForgeAudioProcessor::getCurrentProgram()
{
    return presetManager.getCurrentPresetIndex();
}

void ToneForgeAudioProcessor::setCurrentProgram(int index)
{
    presetManager.loadFactoryPreset(index);
}

const juce::String ToneForgeAudioProcessor::getProgramName(int index)
{
    return presetManager.getFactoryPresetName(index);
}

void ToneForgeAudioProcessor::changeProgramName(int, const juce::String&) {}

std::unique_ptr<juce::XmlElement> ToneForgeAudioProcessor::createFullStateXml()
{
    auto state = apvts.copyState();
    auto xml = state.createXml();
    if (!xml)
        return nullptr;

    xml->setAttribute("chainOrder", signalChain.serializeOrder());
    xml->setAttribute("namFilePath", signalChain.getAmpNode().getLoadedNamPath());
    xml->setAttribute("cabIrAPath", signalChain.getCabinetNode().getCustomIrPath(0));
    xml->setAttribute("cabIrBPath", signalChain.getCabinetNode().getCustomIrPath(1));

    if (auto midiXml = midiLearn.saveToXml())
        xml->addChildElement(midiXml.release());

    if (auto tmXml = toneMatchEngine.saveToXml())
        xml->addChildElement(tmXml.release());

    return xml;
}

void ToneForgeAudioProcessor::restoreFromFullStateXml(const juce::XmlElement& xml)
{
    if (!xml.hasTagName(apvts.state.getType()))
        return;

    apvts.replaceState(juce::ValueTree::fromXml(xml));

    if (xml.hasAttribute("chainOrder"))
        signalChain.deserializeOrder(xml.getStringAttribute("chainOrder"));

    const auto namPath = xml.getStringAttribute("namFilePath");
    if (namPath.isNotEmpty())
    {
        juce::String err;
        signalChain.getAmpNode().loadNamModel(juce::File(namPath), err);
    }

    const auto irAPath = xml.getStringAttribute("cabIrAPath");
    if (irAPath.isNotEmpty())
    {
        juce::String err;
        signalChain.getCabinetNode().loadCustomIr(0, juce::File(irAPath), err);
    }

    const auto irBPath = xml.getStringAttribute("cabIrBPath");
    if (irBPath.isNotEmpty())
    {
        juce::String err;
        signalChain.getCabinetNode().loadCustomIr(1, juce::File(irBPath), err);
    }

    if (auto* midiXml = xml.getChildByName("MidiMappings"))
        midiLearn.loadFromXml(midiXml);

    if (auto* tmXml = xml.getChildByName("ToneMatchData"))
        toneMatchEngine.loadFromXml(tmXml);
}

void ToneForgeAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = createFullStateXml())
        copyXmlToBinary(*xml, destData);
}

void ToneForgeAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        restoreFromFullStateXml(*xml);
}

bool ToneForgeAudioProcessor::loadNamFile(const juce::File& file, juce::String& errorOut)
{
    const bool ok = signalChain.getAmpNode().loadNamModel(file, errorOut);
    if (ok)
    {
        if (auto* param = apvts.getParameter(ParamIDs::ampModel))
            param->setValueNotifyingHost(param->convertTo0to1(0.0f)); // Switch to NAM engine
    }
    return ok;
}

bool ToneForgeAudioProcessor::loadCabIrFile(int slot, const juce::File& file, juce::String& errorOut)
{
    const bool ok = signalChain.getCabinetNode().loadCustomIr(slot, file, errorOut);
    if (ok)
    {
        const char* paramId = (slot == 0) ? ParamIDs::cabIrA : ParamIDs::cabIrB;
        if (auto* param = apvts.getParameter(paramId))
            param->setValueNotifyingHost(param->convertTo0to1(3.0f)); // Switch to Custom WAV
    }
    return ok;
}

juce::AudioProcessorEditor* ToneForgeAudioProcessor::createEditor()
{
    return new ToneForgeAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ToneForgeAudioProcessor();
}
