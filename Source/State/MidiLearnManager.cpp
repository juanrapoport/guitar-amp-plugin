#include "MidiLearnManager.h"

namespace ToneForge
{
    void MidiLearnManager::startLearning(const juce::String& paramId, bool isToggle)
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        learning = true;
        learningParamId = paramId;
        learningIsToggle = isToggle;
    }

    void MidiLearnManager::cancelLearning()
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        learning = false;
        learningParamId.clear();
    }

    bool MidiLearnManager::isLearning() const
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        return learning;
    }

    juce::String MidiLearnManager::getLearningParamId() const
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        return learningParamId;
    }

    void MidiLearnManager::clearMappingForParam(const juce::String& paramId)
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        for (auto it = ccToBinding.begin(); it != ccToBinding.end(); )
        {
            if (it->second.paramId == paramId)
                it = ccToBinding.erase(it);
            else
                ++it;
        }
    }

    void MidiLearnManager::clearAllMappings()
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        ccToBinding.clear();
    }

    int MidiLearnManager::getCcForParam(const juce::String& paramId) const
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        for (const auto& [cc, binding] : ccToBinding)
        {
            if (binding.paramId == paramId)
                return cc;
        }
        return -1;
    }

    void MidiLearnManager::processMidiBuffer(const juce::MidiBuffer& midi,
                                             juce::AudioProcessorValueTreeState& apvts)
    {
        if (midi.isEmpty())
            return;

        const juce::SpinLock::ScopedTryLockType sl(lock);
        if (!sl.isLocked())
            return;

        for (const auto metadata : midi)
        {
            const auto msg = metadata.getMessage();
            if (!msg.isController())
                continue;

            const int ccNum = msg.getControllerNumber();
            const int ccVal = msg.getControllerValue();

            if (learning && learningParamId.isNotEmpty())
            {
                // Remove any previous CC bound to this same param
                for (auto it = ccToBinding.begin(); it != ccToBinding.end(); )
                {
                    if (it->second.paramId == learningParamId)
                        it = ccToBinding.erase(it);
                    else
                        ++it;
                }

                ccToBinding[ccNum] = MidiBinding { learningParamId, learningIsToggle, ccVal };
                learning = false;
                learningParamId.clear();
                continue;
            }

            auto it = ccToBinding.find(ccNum);
            if (it == ccToBinding.end())
                continue;

            auto& binding = it->second;
            if (auto* param = apvts.getParameter(binding.paramId))
            {
                if (binding.isToggle)
                {
                    // Toggle on rising edge >= 64
                    if (ccVal >= 64 && binding.lastCcValue < 64)
                    {
                        const float current = param->getValue();
                        param->setValueNotifyingHost(current > 0.5f ? 0.0f : 1.0f);
                    }
                }
                else
                {
                    const float norm = juce::jlimit(0.0f, 1.0f, static_cast<float>(ccVal) / 127.0f);
                    param->setValueNotifyingHost(norm);
                }
            }
            binding.lastCcValue = ccVal;
        }
    }

    std::unique_ptr<juce::XmlElement> MidiLearnManager::saveToXml() const
    {
        auto root = std::make_unique<juce::XmlElement>("MidiMappings");
        const juce::SpinLock::ScopedLockType sl(lock);
        for (const auto& [cc, binding] : ccToBinding)
        {
            auto* child = root->createNewChildElement("Map");
            child->setAttribute("cc", cc);
            child->setAttribute("param", binding.paramId);
            child->setAttribute("toggle", binding.isToggle ? 1 : 0);
        }
        return root;
    }

    void MidiLearnManager::loadFromXml(const juce::XmlElement* xml)
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        ccToBinding.clear();
        if (xml == nullptr)
            return;

        for (auto* child : xml->getChildIterator())
        {
            if (child->hasTagName("Map"))
            {
                const int cc = child->getIntAttribute("cc", -1);
                const auto param = child->getStringAttribute("param");
                const bool toggle = child->getIntAttribute("toggle", 1) != 0;
                if (cc >= 0 && cc <= 127 && param.isNotEmpty())
                    ccToBinding[cc] = MidiBinding { param, toggle, 0 };
            }
        }
    }
}
