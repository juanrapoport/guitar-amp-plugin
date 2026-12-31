#include "PresetManager.h"
#include "ParameterIDs.h"
#include "../PluginProcessor.h"

namespace ToneForge
{
    PresetManager::PresetManager(ToneForgeAudioProcessor& proc)
        : processor(proc)
    {
        buildFactoryPresets();
    }

    void PresetManager::buildFactoryPresets()
    {
        factoryPresets.clear();

        // 1. EVH 5150 - Modern Metal
        {
            FactoryPreset p;
            p.name = "5150 Modern Metal";
            p.category = "High Gain";
            p.values = {
                { ParamIDs::gateEnabled, 1.0f }, { ParamIDs::gateThreshold, -46.0f },
                { ParamIDs::compBypass, 1.0f }, { ParamIDs::odBypass, 1.0f },
                { ParamIDs::tsBypass, 0.0f }, { ParamIDs::tsDrive, 0.12f }, { ParamIDs::tsTone, 0.65f }, { ParamIDs::tsLevel, 0.85f },
                { ParamIDs::wahBypass, 1.0f }, { ParamIDs::chorusBypass, 1.0f },
                { ParamIDs::delayBypass, 1.0f }, { ParamIDs::reverbBypass, 1.0f },
                { ParamIDs::freezeBypass, 1.0f }, { ParamIDs::doublerBypass, 1.0f },
                { ParamIDs::ampBypass, 0.0f }, { ParamIDs::ampModel, 2.0f },
                { ParamIDs::ampGain, 0.72f }, { ParamIDs::ampBass, 0.55f }, { ParamIDs::ampMid, 0.52f },
                { ParamIDs::ampTreble, 0.64f }, { ParamIDs::ampPresence, 0.62f }, { ParamIDs::ampMaster, 0.58f },
                { ParamIDs::eqBypass, 0.0f }, { ParamIDs::eqBass, 1.0f }, { ParamIDs::eqMid, -1.0f }, { ParamIDs::eqTreble, 1.5f }, { ParamIDs::eqPresence, 1.0f },
                { ParamIDs::cabBypass, 0.0f }, { ParamIDs::cabIrA, 0.0f }, { ParamIDs::cabIrB, 1.0f }, { ParamIDs::cabMicMix, 0.25f }, { ParamIDs::cabMicPosition, 0.2f }
            };
            factoryPresets.push_back(std::move(p));
        }

        // 2. EVH 5150 - Shred Lead
        {
            FactoryPreset p;
            p.name = "5150 Shred Lead";
            p.category = "Lead";
            p.values = {
                { ParamIDs::gateEnabled, 1.0f }, { ParamIDs::gateThreshold, -50.0f },
                { ParamIDs::compBypass, 1.0f },
                { ParamIDs::odBypass, 0.0f }, { ParamIDs::odDrive, 0.35f }, { ParamIDs::odTone, 0.62f }, { ParamIDs::odLevel, 0.75f },
                { ParamIDs::tsBypass, 1.0f }, { ParamIDs::wahBypass, 1.0f }, { ParamIDs::chorusBypass, 1.0f },
                { ParamIDs::delayBypass, 0.0f }, { ParamIDs::delayTime, 410.0f }, { ParamIDs::delayFeedback, 0.38f }, { ParamIDs::delayMix, 0.28f },
                { ParamIDs::reverbBypass, 0.0f }, { ParamIDs::reverbSize, 0.65f }, { ParamIDs::reverbDamping, 0.45f }, { ParamIDs::reverbMix, 0.24f },
                { ParamIDs::freezeBypass, 1.0f }, { ParamIDs::doublerBypass, 1.0f },
                { ParamIDs::ampBypass, 0.0f }, { ParamIDs::ampModel, 2.0f },
                { ParamIDs::ampGain, 0.78f }, { ParamIDs::ampBass, 0.48f }, { ParamIDs::ampMid, 0.66f },
                { ParamIDs::ampTreble, 0.60f }, { ParamIDs::ampPresence, 0.55f }, { ParamIDs::ampMaster, 0.60f },
                { ParamIDs::cabBypass, 0.0f }, { ParamIDs::cabIrA, 0.0f }, { ParamIDs::cabIrB, 1.0f }, { ParamIDs::cabMicMix, 0.35f }
            };
            factoryPresets.push_back(std::move(p));
        }

        // 3. Mesa Dual Rec - Heavy Scoop
        {
            FactoryPreset p;
            p.name = "Dual Rec Heavy Scoop";
            p.category = "High Gain";
            p.values = {
                { ParamIDs::gateEnabled, 1.0f }, { ParamIDs::gateThreshold, -45.0f },
                { ParamIDs::compBypass, 1.0f }, { ParamIDs::odBypass, 1.0f },
                { ParamIDs::tsBypass, 0.0f }, { ParamIDs::tsDrive, 0.08f }, { ParamIDs::tsTone, 0.70f }, { ParamIDs::tsLevel, 0.88f },
                { ParamIDs::wahBypass, 1.0f }, { ParamIDs::chorusBypass, 1.0f },
                { ParamIDs::delayBypass, 1.0f }, { ParamIDs::reverbBypass, 1.0f },
                { ParamIDs::freezeBypass, 1.0f }, { ParamIDs::doublerBypass, 0.0f }, { ParamIDs::doublerSpread, 14.0f }, { ParamIDs::doublerMix, 0.45f },
                { ParamIDs::ampBypass, 0.0f }, { ParamIDs::ampModel, 3.0f },
                { ParamIDs::ampGain, 0.76f }, { ParamIDs::ampBass, 0.64f }, { ParamIDs::ampMid, 0.34f },
                { ParamIDs::ampTreble, 0.68f }, { ParamIDs::ampPresence, 0.66f }, { ParamIDs::ampMaster, 0.56f },
                { ParamIDs::cabBypass, 0.0f }, { ParamIDs::cabIrA, 0.0f }, { ParamIDs::cabIrB, 0.0f }, { ParamIDs::cabMicMix, 0.2f }, { ParamIDs::cabMicPosition, 0.25f }
            };
            factoryPresets.push_back(std::move(p));
        }

        // 4. Mesa Dual Rec - Rock Crunch
        {
            FactoryPreset p;
            p.name = "Dual Rec Rock Crunch";
            p.category = "Crunch";
            p.values = {
                { ParamIDs::gateEnabled, 1.0f }, { ParamIDs::gateThreshold, -55.0f },
                { ParamIDs::compBypass, 0.0f }, { ParamIDs::compThreshold, -22.0f }, { ParamIDs::compRatio, 3.0f },
                { ParamIDs::odBypass, 1.0f }, { ParamIDs::tsBypass, 1.0f }, { ParamIDs::wahBypass, 1.0f },
                { ParamIDs::chorusBypass, 1.0f },
                { ParamIDs::delayBypass, 0.0f }, { ParamIDs::delayTime, 320.0f }, { ParamIDs::delayFeedback, 0.25f }, { ParamIDs::delayMix, 0.18f },
                { ParamIDs::reverbBypass, 0.0f }, { ParamIDs::reverbSize, 0.40f }, { ParamIDs::reverbMix, 0.18f },
                { ParamIDs::freezeBypass, 1.0f }, { ParamIDs::doublerBypass, 1.0f },
                { ParamIDs::ampBypass, 0.0f }, { ParamIDs::ampModel, 3.0f },
                { ParamIDs::ampGain, 0.46f }, { ParamIDs::ampBass, 0.54f }, { ParamIDs::ampMid, 0.58f },
                { ParamIDs::ampTreble, 0.62f }, { ParamIDs::ampPresence, 0.52f }, { ParamIDs::ampMaster, 0.62f },
                { ParamIDs::cabBypass, 0.0f }, { ParamIDs::cabIrA, 1.0f }, { ParamIDs::cabIrB, 0.0f }, { ParamIDs::cabMicMix, 0.35f }
            };
            factoryPresets.push_back(std::move(p));
        }

        // 5. Jazz Chorus - Shimmer Clean
        {
            FactoryPreset p;
            p.name = "Jazz Chorus Shimmer Clean";
            p.category = "Clean";
            p.values = {
                { ParamIDs::gateEnabled, 0.0f },
                { ParamIDs::compBypass, 0.0f }, { ParamIDs::compThreshold, -24.0f }, { ParamIDs::compRatio, 3.5f },
                { ParamIDs::odBypass, 1.0f }, { ParamIDs::tsBypass, 1.0f }, { ParamIDs::wahBypass, 1.0f },
                { ParamIDs::chorusBypass, 1.0f }, { ParamIDs::delayBypass, 1.0f },
                { ParamIDs::reverbBypass, 0.0f }, { ParamIDs::reverbSize, 0.72f }, { ParamIDs::reverbDamping, 0.35f }, { ParamIDs::reverbMix, 0.32f },
                { ParamIDs::freezeBypass, 1.0f }, { ParamIDs::doublerBypass, 1.0f },
                { ParamIDs::ampBypass, 0.0f }, { ParamIDs::ampModel, 1.0f }, { ParamIDs::ampJcChorus, 1.0f },
                { ParamIDs::ampGain, 0.32f }, { ParamIDs::ampBass, 0.52f }, { ParamIDs::ampMid, 0.48f },
                { ParamIDs::ampTreble, 0.68f }, { ParamIDs::ampPresence, 0.62f }, { ParamIDs::ampMaster, 0.68f },
                { ParamIDs::cabBypass, 0.0f }, { ParamIDs::cabIrA, 2.0f }, { ParamIDs::cabIrB, 1.0f }, { ParamIDs::cabMicMix, 0.3f }
            };
            factoryPresets.push_back(std::move(p));
        }

        // 6. Jazz Chorus - Ambient Freeze Pad
        {
            FactoryPreset p;
            p.name = "JC Ambient Freeze";
            p.category = "Ambient";
            p.values = {
                { ParamIDs::gateEnabled, 0.0f },
                { ParamIDs::compBypass, 0.0f }, { ParamIDs::compThreshold, -20.0f }, { ParamIDs::compRatio, 4.0f },
                { ParamIDs::odBypass, 1.0f }, { ParamIDs::tsBypass, 1.0f }, { ParamIDs::wahBypass, 1.0f },
                { ParamIDs::chorusBypass, 0.0f }, { ParamIDs::chorusRate, 0.8f }, { ParamIDs::chorusDepth, 0.55f }, { ParamIDs::chorusMix, 0.4f },
                { ParamIDs::delayBypass, 0.0f }, { ParamIDs::delayTime, 520.0f }, { ParamIDs::delayFeedback, 0.52f }, { ParamIDs::delayMix, 0.38f },
                { ParamIDs::reverbBypass, 0.0f }, { ParamIDs::reverbSize, 0.88f }, { ParamIDs::reverbDamping, 0.3f }, { ParamIDs::reverbMix, 0.45f },
                { ParamIDs::freezeBypass, 0.0f }, { ParamIDs::freezeMix, 0.65f }, { ParamIDs::freezeDecay, 0.85f },
                { ParamIDs::doublerBypass, 1.0f },
                { ParamIDs::ampBypass, 0.0f }, { ParamIDs::ampModel, 1.0f }, { ParamIDs::ampJcChorus, 0.0f },
                { ParamIDs::ampGain, 0.35f }, { ParamIDs::ampMaster, 0.65f },
                { ParamIDs::cabBypass, 0.0f }, { ParamIDs::cabIrA, 2.0f }, { ParamIDs::cabIrB, 2.0f }, { ParamIDs::cabMicMix, 0.5f }
            };
            factoryPresets.push_back(std::move(p));
        }

        // 7. Blues Boutique - OD-1 + Wah
        {
            FactoryPreset p;
            p.name = "Blues OD-1 + Wah";
            p.category = "Blues";
            p.values = {
                { ParamIDs::gateEnabled, 0.0f },
                { ParamIDs::compBypass, 0.0f }, { ParamIDs::compThreshold, -18.0f }, { ParamIDs::compRatio, 2.5f },
                { ParamIDs::odBypass, 0.0f }, { ParamIDs::odDrive, 0.58f }, { ParamIDs::odTone, 0.54f }, { ParamIDs::odLevel, 0.72f },
                { ParamIDs::tsBypass, 1.0f },
                { ParamIDs::wahBypass, 0.0f }, { ParamIDs::wahPosition, 0.15f },
                { ParamIDs::wahSens, 0.65f }, { ParamIDs::wahQ, 4.0f }, { ParamIDs::wahMix, 0.85f },
                { ParamIDs::chorusBypass, 1.0f }, { ParamIDs::delayBypass, 1.0f },
                { ParamIDs::reverbBypass, 0.0f }, { ParamIDs::reverbSize, 0.45f }, { ParamIDs::reverbMix, 0.22f },
                { ParamIDs::freezeBypass, 1.0f }, { ParamIDs::doublerBypass, 1.0f },
                { ParamIDs::ampBypass, 0.0f }, { ParamIDs::ampModel, 1.0f },
                { ParamIDs::ampGain, 0.52f }, { ParamIDs::ampBass, 0.55f }, { ParamIDs::ampMid, 0.62f },
                { ParamIDs::ampTreble, 0.56f }, { ParamIDs::ampMaster, 0.65f },
                { ParamIDs::cabBypass, 0.0f }, { ParamIDs::cabIrA, 1.0f }, { ParamIDs::cabIrB, 2.0f }, { ParamIDs::cabMicMix, 0.4f }
            };
            factoryPresets.push_back(std::move(p));
        }

        // 8. NAM Neural Rig
        {
            FactoryPreset p;
            p.name = "NAM Neural Rig";
            p.category = "Neural";
            p.values = {
                { ParamIDs::gateEnabled, 1.0f }, { ParamIDs::gateThreshold, -52.0f },
                { ParamIDs::compBypass, 1.0f }, { ParamIDs::odBypass, 1.0f }, { ParamIDs::tsBypass, 1.0f },
                { ParamIDs::wahBypass, 1.0f }, { ParamIDs::chorusBypass, 1.0f },
                { ParamIDs::delayBypass, 1.0f }, { ParamIDs::reverbBypass, 0.0f }, { ParamIDs::reverbSize, 0.45f }, { ParamIDs::reverbMix, 0.18f },
                { ParamIDs::freezeBypass, 1.0f }, { ParamIDs::doublerBypass, 1.0f },
                { ParamIDs::ampBypass, 0.0f }, { ParamIDs::ampModel, 0.0f },
                { ParamIDs::ampGain, 0.5f }, { ParamIDs::ampBass, 0.5f }, { ParamIDs::ampMid, 0.5f },
                { ParamIDs::ampTreble, 0.5f }, { ParamIDs::ampPresence, 0.5f }, { ParamIDs::ampMaster, 0.55f },
                { ParamIDs::cabBypass, 0.0f }, { ParamIDs::cabIrA, 0.0f }, { ParamIDs::cabIrB, 1.0f }, { ParamIDs::cabMicMix, 0.35f }
            };
            factoryPresets.push_back(std::move(p));
        }

        for (auto& preset : factoryPresets)
            preset.values.emplace_back(ParamIDs::distBypass, 1.0f);
    }

    juce::String PresetManager::getFactoryPresetName(int index) const
    {
        if (index < 0 || index >= static_cast<int>(factoryPresets.size()))
            return {};
        return factoryPresets[static_cast<size_t>(index)].name;
    }

    void PresetManager::loadFactoryPreset(int index)
    {
        if (index < 0 || index >= static_cast<int>(factoryPresets.size()))
            return;

        currentPresetIndex = index;
        const auto& preset = factoryPresets[static_cast<size_t>(index)];
        auto& apvts = processor.getAPVTS();

        for (const auto& [paramId, val] : preset.values)
        {
            if (auto* param = apvts.getParameter(paramId))
                param->setValueNotifyingHost(param->convertTo0to1(val));
        }

        processor.getSignalChain().setOrder(preset.chainOrder);
    }

    bool PresetManager::saveUserPreset(const juce::File& file)
    {
        auto xml = processor.createFullStateXml();
        if (!xml)
            return false;
        return xml->writeTo(file);
    }

    bool PresetManager::loadUserPreset(const juce::File& file)
    {
        if (!file.existsAsFile())
            return false;

        auto xml = juce::XmlDocument::parse(file);
        if (!xml)
            return false;

        processor.restoreFromFullStateXml(*xml);
        return true;
    }

    juce::File PresetManager::getDefaultUserPresetsFolder() const
    {
        auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                       .getChildFile("ToneForge")
                       .getChildFile("Presets");
        if (!dir.exists())
            dir.createDirectory();
        return dir;
    }
}
