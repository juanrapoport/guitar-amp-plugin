#include "../Source/PluginProcessor.h"
#include "../Source/State/ParameterIDs.h"
#include <cmath>
#include <iostream>

namespace
{
    bool hasFiniteAudio(const juce::AudioBuffer<float>& buf)
    {
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        {
            const float* d = buf.getReadPointer(ch);
            for (int i = 0; i < buf.getNumSamples(); ++i)
            {
                if (!std::isfinite(d[i]))
                    return false;
            }
        }
        return true;
    }

    void fillSine(juce::AudioBuffer<float>& buf, double freqHz, double sampleRate, float amp = 0.25f)
    {
        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            const float s = amp * std::sin(2.0f * juce::MathConstants<float>::pi * static_cast<float>(freqHz * i / sampleRate));
            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                buf.setSample(ch, i, s);
        }
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    ToneForgeAudioProcessor proc;
    const double sr = 48000.0;
    const int blockSize = 512;
    proc.prepareToPlay(sr, blockSize);

    juce::AudioBuffer<float> buf(2, blockSize);
    juce::MidiBuffer midi;

    // 1. Test all 8 factory presets produce finite, non-NaN audio
    auto& pm = proc.getPresetManager();
    for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
    {
        pm.loadFactoryPreset(i);
        fillSine(buf, 440.0, sr, 0.2f);
        proc.processBlock(buf, midi);
        if (!hasFiniteAudio(buf))
        {
            std::cerr << "FAIL: Non-finite audio on factory preset " << i << "\n";
            return 1;
        }
    }
    std::cout << "[PASS] All " << pm.getNumFactoryPresets() << " factory presets processed cleanly.\n";

    // 2. Test Pitch Tuner accuracy on A4 (440 Hz)
    {
        auto& tuner = proc.getInputStage().getTuner();
        tuner.reset();
        juce::AudioBuffer<float> tunerBuf(1, 4096);
        fillSine(tunerBuf, 440.0, sr, 0.5f);
        tuner.pushSamples(tunerBuf.getReadPointer(0), tunerBuf.getNumSamples());
        const auto reading = tuner.computeReading();
        if (!reading.valid || reading.midiNote != 69 || std::abs(reading.cents) > 5.0f)
        {
            std::cerr << "FAIL: Tuner expected A4 (69), got midi=" << reading.midiNote
                      << " freq=" << reading.frequencyHz << " cents=" << reading.cents << "\n";
            return 1;
        }
        std::cout << "[PASS] Tuner detected A4 (" << reading.frequencyHz << " Hz, " << reading.cents << " cents).\n";
    }

    // 3. Test dynamic chain reordering + state XML round-trip persistence
    {
        auto& chain = proc.getSignalChain();
        chain.resetOrderToDefault();
        const auto initialOrder = chain.serializeOrder();

        // Move Delay (index 8) before Amp (index 4)
        chain.moveNode(8, 4);
        const auto reordered = chain.serializeOrder();
        if (reordered == initialOrder)
        {
            std::cerr << "FAIL: Chain reorder did not change order.\n";
            return 1;
        }

        // Save full state & restore into fresh processor
        juce::MemoryBlock stateBlock;
        proc.getStateInformation(stateBlock);

        ToneForgeAudioProcessor proc2;
        proc2.prepareToPlay(sr, blockSize);
        proc2.setStateInformation(stateBlock.getData(), static_cast<int>(stateBlock.getSize()));

        if (proc2.getSignalChain().serializeOrder() != reordered)
        {
            std::cerr << "FAIL: Chain order did not persist across state save/restore.\n";
            return 1;
        }
        std::cout << "[PASS] Dynamic chain reorder persisted: " << reordered << "\n";
    }

    // 4. Test MIDI Learn for Wah expression CC
    {
        auto& ml = proc.getMidiLearnManager();
        ml.startLearning(ParamIDs::wahPosition, false);

        juce::MidiBuffer learnMidi;
        learnMidi.addEvent(juce::MidiMessage::controllerEvent(1, 11, 100), 0);
        fillSine(buf, 330.0, sr, 0.2f);
        proc.processBlock(buf, learnMidi);

        if (ml.getCcForParam(ParamIDs::wahPosition) != 11)
        {
            std::cerr << "FAIL: MIDI Learn failed to bind CC 11 to wah_position.\n";
            return 1;
        }

        juce::MidiBuffer ctrlMidi;
        ctrlMidi.addEvent(juce::MidiMessage::controllerEvent(1, 11, 127), 0);
        proc.processBlock(buf, ctrlMidi);
        const float wahVal = proc.getAPVTS().getRawParameterValue(ParamIDs::wahPosition)->load();
        if (wahVal < 0.95f)
        {
            std::cerr << "FAIL: MIDI CC 11 did not update wah_position (got " << wahVal << ").\n";
            return 1;
        }
        std::cout << "[PASS] MIDI Learn bound CC 11 -> wah_position = " << wahVal << "\n";
    }

    // 5. Test Rubber Band Pitch Shifter (+5 semitones)
    {
        if (auto* p = proc.getAPVTS().getParameter(ParamIDs::pitchSemitones))
            p->setValueNotifyingHost(p->convertTo0to1(5.0f));

        for (int b = 0; b < 8; ++b)
        {
            fillSine(buf, 220.0, sr, 0.25f);
            proc.processBlock(buf, midi);
            if (!hasFiniteAudio(buf))
            {
                std::cerr << "FAIL: Non-finite audio with Rubber Band pitch shifter active.\n";
                return 1;
            }
        }
        std::cout << "[PASS] Rubber Band pitch shifter (+5 st) processed 8 blocks cleanly.\n";
    }

    // 6. Test Blind Tone Matching (ReferenceAnalyzer + Cepstral IR + Learn Input + Persistence)
    {
        // Synthesize a 1-second harmonically rich saturated guitar-like WAV file
        const juce::File tmpWav = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                      .getChildFile("toneforge_test_ref.wav");
        {
            juce::WavAudioFormat wav;
            auto stream = std::make_unique<juce::FileOutputStream>(tmpWav);
            if (stream->openedOk())
            {
                stream->setPosition(0);
                stream->truncate();
                auto writer = std::unique_ptr<juce::AudioFormatWriter>(
                    wav.createWriterFor(stream.get(), sr, 1, 16, {}, 0));
                if (writer)
                {
                    stream.release();
                    juce::AudioBuffer<float> refAudio(1, static_cast<int>(sr));
                    for (int i = 0; i < refAudio.getNumSamples(); ++i)
                    {
                        const float t = static_cast<float>(i) / static_cast<float>(sr);
                        // Fundamental E3 (164.8 Hz) + saturated harmonics
                        const float raw = 0.7f * std::sin(2.0f * juce::MathConstants<float>::pi * 164.81f * t)
                                        + 0.35f * std::sin(2.0f * juce::MathConstants<float>::pi * 329.62f * t)
                                        + 0.25f * std::sin(2.0f * juce::MathConstants<float>::pi * 494.43f * t);
                        refAudio.setSample(0, i, std::tanh(raw * 2.5f) * 0.6f);
                    }
                    writer->writeFromAudioSampleBuffer(refAudio, 0, refAudio.getNumSamples());
                }
            }
        }

        ToneForge::ToneMatchProfile profile;
        juce::String err;
        if (!ToneForge::ReferenceAnalyzer::analyzeFileSync(tmpWav, profile, err) || !profile.valid)
        {
            std::cerr << "FAIL: ReferenceAnalyzer failed: " << err << "\n";
            tmpWav.deleteFile();
            return 1;
        }
        tmpWav.deleteFile();

        if (profile.estimatedCabinetIr.size() != ToneForge::ToneMatchProfile::kIrLength)
        {
            std::cerr << "FAIL: Expected 2048-tap cepstral IR.\n";
            return 1;
        }

        proc.getToneMatchEngine().applyProfile(profile, &proc.getAPVTS());
        proc.getToneMatchEngine().setLearningInput(true);
        for (int b = 0; b < 10; ++b)
        {
            fillSine(buf, 164.81, sr, 0.3f);
            proc.processBlock(buf, midi);
            if (!hasFiniteAudio(buf))
            {
                std::cerr << "FAIL: Non-finite audio with ToneMatchEngine active.\n";
                return 1;
            }
        }
        proc.getToneMatchEngine().setLearningInput(false);

        // Verify ToneMatch state + base64 IR persists across save/restore
        juce::MemoryBlock tmState;
        proc.getStateInformation(tmState);
        ToneForgeAudioProcessor proc3;
        proc3.prepareToPlay(sr, blockSize);
        proc3.setStateInformation(tmState.getData(), static_cast<int>(tmState.getSize()));

        const auto restored = proc3.getToneMatchEngine().getProfile();
        if (!restored.valid || restored.estimatedCabinetIr.size() != ToneForge::ToneMatchProfile::kIrLength)
        {
            std::cerr << "FAIL: ToneMatch profile/IR did not persist across state save/restore.\n";
            return 1;
        }

        std::cout << "[PASS] Tone Match analyzed WAV (THD=" << profile.measuredThdPercent
                  << "%, Crest=" << profile.measuredCrestFactorDb
                  << " dB, Latency=" << proc.getLatencySamples() << " smp) and persisted IR.\n";
    }

    std::cout << "ALL TONEFORGE DSP VERIFICATION TESTS PASSED!\n";
    return 0;
}
