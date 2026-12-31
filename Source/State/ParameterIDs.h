#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace ParamIDs
{
    // Input & Gate
    inline constexpr const char* inputGain      = "input_gain";
    inline constexpr const char* gateEnabled    = "gate_enabled";
    inline constexpr const char* gateThreshold  = "gate_threshold";
    inline constexpr const char* gateAttack     = "gate_attack";
    inline constexpr const char* gateRelease    = "gate_release";

    // Compressor
    inline constexpr const char* compBypass     = "comp_bypass";
    inline constexpr const char* compThreshold  = "comp_threshold";
    inline constexpr const char* compRatio      = "comp_ratio";
    inline constexpr const char* compAttack     = "comp_attack";
    inline constexpr const char* compRelease    = "comp_release";

    // Overdrive (OD-1)
    inline constexpr const char* odBypass       = "od_bypass";
    inline constexpr const char* odDrive        = "od_drive";
    inline constexpr const char* odTone         = "od_tone";
    inline constexpr const char* odLevel        = "od_level";

    // Tube Screamer (TS808)
    inline constexpr const char* tsBypass       = "ts_bypass";
    inline constexpr const char* tsDrive        = "ts_drive";
    inline constexpr const char* tsTone         = "ts_tone";
    inline constexpr const char* tsLevel        = "ts_level";

    // RAT-style Distortion
    inline constexpr const char* distBypass     = "dist_bypass";
    inline constexpr const char* distGain       = "dist_gain";
    inline constexpr const char* distFilter     = "dist_filter";
    inline constexpr const char* distLevel      = "dist_level";

    // Auto-Wah / Expression
    inline constexpr const char* wahBypass      = "wah_bypass";
    inline constexpr const char* wahPosition    = "wah_position";
    inline constexpr const char* wahQ           = "wah_q";
    inline constexpr const char* wahMix         = "wah_mix";
    inline constexpr const char* wahSens        = "wah_sens";

    // Chorus
    inline constexpr const char* chorusBypass   = "chorus_bypass";
    inline constexpr const char* chorusRate     = "chorus_rate";
    inline constexpr const char* chorusDepth    = "chorus_depth";
    inline constexpr const char* chorusMix      = "chorus_mix";

    // Delay
    inline constexpr const char* delayBypass    = "delay_bypass";
    inline constexpr const char* delayTime      = "delay_time";
    inline constexpr const char* delayFeedback  = "delay_feedback";
    inline constexpr const char* delayMix       = "delay_mix";
    inline constexpr const char* delaySync      = "delay_sync";
    inline constexpr const char* delayDivision  = "delay_division";

    // Reverb
    inline constexpr const char* reverbBypass   = "reverb_bypass";
    inline constexpr const char* reverbSize     = "reverb_size";
    inline constexpr const char* reverbDamping  = "reverb_damping";
    inline constexpr const char* reverbMix      = "reverb_mix";

    // Freeze / Sustain
    inline constexpr const char* freezeBypass   = "freeze_bypass";
    inline constexpr const char* freezeHold     = "freeze_hold";
    inline constexpr const char* freezeMix      = "freeze_mix";
    inline constexpr const char* freezeDecay    = "freeze_decay";

    // Doubler / Looper
    inline constexpr const char* doublerBypass  = "doubler_bypass";
    inline constexpr const char* doublerSpread  = "doubler_spread";
    inline constexpr const char* doublerMix     = "doubler_mix";
    inline constexpr const char* looperState    = "looper_state"; // 0=Off, 1=Rec, 2=Play, 3=Overdub
    inline constexpr const char* looperLevel    = "looper_level";

    // Amplifier
    inline constexpr const char* ampBypass      = "amp_bypass";
    inline constexpr const char* ampModel       = "amp_model"; // 0=NAM, 1=Jazz Chorus, 2=EVH 5150, 3=Mesa Dual Rectifier
    inline constexpr const char* ampGain        = "amp_gain";
    inline constexpr const char* ampBass        = "amp_bass";
    inline constexpr const char* ampMid         = "amp_mid";
    inline constexpr const char* ampTreble      = "amp_treble";
    inline constexpr const char* ampPresence    = "amp_presence";
    inline constexpr const char* ampMaster      = "amp_master";
    inline constexpr const char* ampJcChorus    = "amp_jc_chorus";
    inline constexpr const char* oversampling   = "oversampling"; // 0=2x, 1=4x

    // Dedicated EQ
    inline constexpr const char* eqBypass       = "eq_bypass";
    inline constexpr const char* eqBass         = "eq_bass";
    inline constexpr const char* eqMid          = "eq_mid";
    inline constexpr const char* eqTreble       = "eq_treble";
    inline constexpr const char* eqPresence     = "eq_presence";

    // Cabinet
    inline constexpr const char* cabBypass      = "cab_bypass";
    inline constexpr const char* cabIrA         = "cab_ir_a"; // 0..2 embedded, 3=Custom WAV
    inline constexpr const char* cabIrB         = "cab_ir_b"; // 0..2 embedded, 3=Custom WAV
    inline constexpr const char* cabMicMix      = "cab_mic_mix";
    inline constexpr const char* cabMicPosition = "cab_mic_position";

    // Output & Pitch
    inline constexpr const char* pitchSemitones = "pitch_semitones";
    inline constexpr const char* outputMaster   = "output_master";

    // Tone Matching
    inline constexpr const char* tmEnabled      = "tm_enabled";
    inline constexpr const char* tmMatchAmount  = "tm_match_amount";
    inline constexpr const char* tmGain         = "tm_gain";
    inline constexpr const char* tmEvenOdd      = "tm_even_odd";
    inline constexpr const char* tmCompAmount   = "tm_comp_amount";
    inline constexpr const char* tmCompBypass   = "tm_comp_bypass";
    inline constexpr const char* tmShaperBypass = "tm_shaper_bypass";
    inline constexpr const char* tmEqBypass     = "tm_eq_bypass";
    inline constexpr const char* tmCabBypass    = "tm_cab_bypass";

    inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        using APF = juce::AudioParameterFloat;
        using APB = juce::AudioParameterBool;
        using APC = juce::AudioParameterChoice;
        using API = juce::AudioParameterInt;
        using NR  = juce::NormalisableRange<float>;

        std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

        // Input & Gate
        p.push_back(std::make_unique<APF>(juce::ParameterID{inputGain, 1}, "Input Gain", NR{-24.0f, 24.0f, 0.1f}, 0.0f));
        p.push_back(std::make_unique<APB>(juce::ParameterID{gateEnabled, 1}, "Gate Enabled", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{gateThreshold, 1}, "Gate Threshold", NR{-80.0f, 0.0f, 0.1f}, -52.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{gateAttack, 1}, "Gate Attack", NR{0.5f, 50.0f, 0.1f, 0.5f}, 2.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{gateRelease, 1}, "Gate Release", NR{10.0f, 500.0f, 1.0f, 0.5f}, 80.0f));

        // Compressor
        p.push_back(std::make_unique<APB>(juce::ParameterID{compBypass, 1}, "Compressor Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{compThreshold, 1}, "Comp Threshold", NR{-60.0f, 0.0f, 0.1f}, -20.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{compRatio, 1}, "Comp Ratio", NR{1.0f, 20.0f, 0.1f, 0.5f}, 4.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{compAttack, 1}, "Comp Attack", NR{0.5f, 100.0f, 0.1f, 0.5f}, 10.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{compRelease, 1}, "Comp Release", NR{10.0f, 500.0f, 1.0f, 0.5f}, 100.0f));

        // Overdrive OD-1
        p.push_back(std::make_unique<APB>(juce::ParameterID{odBypass, 1}, "OD-1 Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{odDrive, 1}, "OD-1 Drive", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{odTone, 1}, "OD-1 Tone", NR{0.0f, 1.0f, 0.001f}, 0.55f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{odLevel, 1}, "OD-1 Level", NR{0.0f, 1.0f, 0.001f}, 0.65f));

        // Tube Screamer TS808
        p.push_back(std::make_unique<APB>(juce::ParameterID{tsBypass, 1}, "TS808 Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{tsDrive, 1}, "TS808 Drive", NR{0.0f, 1.0f, 0.001f}, 0.35f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{tsTone, 1}, "TS808 Tone", NR{0.0f, 1.0f, 0.001f}, 0.6f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{tsLevel, 1}, "TS808 Level", NR{0.0f, 1.0f, 0.001f}, 0.7f));

        // RAT-style Distortion
        p.push_back(std::make_unique<APB>(juce::ParameterID{distBypass, 1}, "Distortion Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{distGain, 1}, "Distortion Gain", NR{0.0f, 1.0f, 0.001f}, 0.55f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{distFilter, 1}, "Distortion Filter", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{distLevel, 1}, "Distortion Level", NR{0.0f, 1.0f, 0.001f}, 0.6f));

        // Auto-Wah
        p.push_back(std::make_unique<APB>(juce::ParameterID{wahBypass, 1}, "Wah Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{wahPosition, 1}, "Wah Position", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{wahQ, 1}, "Wah Q", NR{1.0f, 10.0f, 0.05f}, 4.5f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{wahMix, 1}, "Wah Mix", NR{0.0f, 1.0f, 0.001f}, 1.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{wahSens, 1}, "Wah Sensitivity", NR{0.0f, 1.0f, 0.001f}, 0.6f));

        // Chorus
        p.push_back(std::make_unique<APB>(juce::ParameterID{chorusBypass, 1}, "Chorus Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{chorusRate, 1}, "Chorus Rate", NR{0.1f, 8.0f, 0.01f, 0.5f}, 1.2f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{chorusDepth, 1}, "Chorus Depth", NR{0.0f, 1.0f, 0.001f}, 0.45f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{chorusMix, 1}, "Chorus Mix", NR{0.0f, 1.0f, 0.001f}, 0.4f));

        // Delay
        p.push_back(std::make_unique<APB>(juce::ParameterID{delayBypass, 1}, "Delay Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{delayTime, 1}, "Delay Time", NR{20.0f, 2000.0f, 1.0f, 0.4f}, 380.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{delayFeedback, 1}, "Delay Feedback", NR{0.0f, 0.92f, 0.005f}, 0.35f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{delayMix, 1}, "Delay Mix", NR{0.0f, 1.0f, 0.001f}, 0.3f));
        p.push_back(std::make_unique<APB>(juce::ParameterID{delaySync, 1}, "Delay Sync", false));
        p.push_back(std::make_unique<APC>(juce::ParameterID{delayDivision, 1}, "Delay Division",
                                          juce::StringArray{"1/2", "1/4", "1/8D", "1/8", "1/16"}, 1));

        // Reverb
        p.push_back(std::make_unique<APB>(juce::ParameterID{reverbBypass, 1}, "Reverb Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{reverbSize, 1}, "Reverb Size", NR{0.0f, 1.0f, 0.001f}, 0.55f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{reverbDamping, 1}, "Reverb Damping", NR{0.0f, 1.0f, 0.001f}, 0.45f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{reverbMix, 1}, "Reverb Mix", NR{0.0f, 1.0f, 0.001f}, 0.28f));

        // Freeze / Sustain
        p.push_back(std::make_unique<APB>(juce::ParameterID{freezeBypass, 1}, "Freeze Bypass", true));
        p.push_back(std::make_unique<APB>(juce::ParameterID{freezeHold, 1}, "Freeze Hold", false));
        p.push_back(std::make_unique<APF>(juce::ParameterID{freezeMix, 1}, "Freeze Mix", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{freezeDecay, 1}, "Freeze Decay", NR{0.0f, 1.0f, 0.001f}, 0.7f));

        // Doubler / Looper
        p.push_back(std::make_unique<APB>(juce::ParameterID{doublerBypass, 1}, "Doubler Bypass", true));
        p.push_back(std::make_unique<APF>(juce::ParameterID{doublerSpread, 1}, "Doubler Spread", NR{5.0f, 35.0f, 0.1f}, 16.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{doublerMix, 1}, "Doubler Mix", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        p.push_back(std::make_unique<APC>(juce::ParameterID{looperState, 1}, "Looper State",
                                          juce::StringArray{"Off", "Record", "Play", "Overdub"}, 0));
        p.push_back(std::make_unique<APF>(juce::ParameterID{looperLevel, 1}, "Looper Level", NR{0.0f, 1.0f, 0.001f}, 0.8f));

        // Amplifier
        p.push_back(std::make_unique<APB>(juce::ParameterID{ampBypass, 1}, "Amp Bypass", false));
        p.push_back(std::make_unique<APC>(juce::ParameterID{ampModel, 1}, "Amp Model",
                                          juce::StringArray{"NAM Neural", "Jazz Chorus", "EVH 5150", "Mesa Dual Rec"}, 2));
        p.push_back(std::make_unique<APF>(juce::ParameterID{ampGain, 1}, "Amp Gain", NR{0.0f, 1.0f, 0.001f}, 0.62f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{ampBass, 1}, "Amp Bass", NR{0.0f, 1.0f, 0.001f}, 0.52f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{ampMid, 1}, "Amp Mid", NR{0.0f, 1.0f, 0.001f}, 0.50f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{ampTreble, 1}, "Amp Treble", NR{0.0f, 1.0f, 0.001f}, 0.58f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{ampPresence, 1}, "Amp Presence", NR{0.0f, 1.0f, 0.001f}, 0.55f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{ampMaster, 1}, "Amp Master", NR{0.0f, 1.0f, 0.001f}, 0.60f));
        p.push_back(std::make_unique<APB>(juce::ParameterID{ampJcChorus, 1}, "JC Chorus", false));
        p.push_back(std::make_unique<APC>(juce::ParameterID{oversampling, 1}, "Oversampling",
                                          juce::StringArray{"2x", "4x"}, 1));

        // Dedicated EQ
        p.push_back(std::make_unique<APB>(juce::ParameterID{eqBypass, 1}, "EQ Bypass", false));
        p.push_back(std::make_unique<APF>(juce::ParameterID{eqBass, 1}, "EQ Bass", NR{-12.0f, 12.0f, 0.1f}, 0.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{eqMid, 1}, "EQ Mid", NR{-12.0f, 12.0f, 0.1f}, 0.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{eqTreble, 1}, "EQ Treble", NR{-12.0f, 12.0f, 0.1f}, 0.0f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{eqPresence, 1}, "EQ Presence", NR{-12.0f, 12.0f, 0.1f}, 0.0f));

        // Cabinet
        p.push_back(std::make_unique<APB>(juce::ParameterID{cabBypass, 1}, "Cabinet Bypass", false));
        p.push_back(std::make_unique<APC>(juce::ParameterID{cabIrA, 1}, "Cab Mic A IR",
                                          juce::StringArray{"4x12 V30 (SM57)", "4x12 Greenback (U87)", "2x12 Jazz (R121)", "Custom WAV"}, 0));
        p.push_back(std::make_unique<APC>(juce::ParameterID{cabIrB, 1}, "Cab Mic B IR",
                                          juce::StringArray{"4x12 V30 (SM57)", "4x12 Greenback (U87)", "2x12 Jazz (R121)", "Custom WAV"}, 1));
        p.push_back(std::make_unique<APF>(juce::ParameterID{cabMicMix, 1}, "Cab Mic Mix", NR{0.0f, 1.0f, 0.001f}, 0.35f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{cabMicPosition, 1}, "Cab Mic Position", NR{0.0f, 1.0f, 0.001f}, 0.3f));

        // Output & Pitch
        p.push_back(std::make_unique<API>(juce::ParameterID{pitchSemitones, 1}, "Pitch", -12, 12, 0));
        p.push_back(std::make_unique<APF>(juce::ParameterID{outputMaster, 1}, "Output Master", NR{-60.0f, 12.0f, 0.1f}, 0.0f));

        // Tone Matching
        p.push_back(std::make_unique<APB>(juce::ParameterID{tmEnabled, 1}, "Tone Match Enable", false));
        p.push_back(std::make_unique<APF>(juce::ParameterID{tmMatchAmount, 1}, "TM Match Amount", NR{0.0f, 1.0f, 0.001f}, 0.85f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{tmGain, 1}, "TM Drive", NR{0.0f, 1.0f, 0.001f}, 0.35f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{tmEvenOdd, 1}, "TM Even/Odd", NR{0.0f, 1.0f, 0.001f}, 0.30f));
        p.push_back(std::make_unique<APF>(juce::ParameterID{tmCompAmount, 1}, "TM Compression", NR{0.0f, 1.0f, 0.001f}, 0.50f));
        p.push_back(std::make_unique<APB>(juce::ParameterID{tmCompBypass, 1}, "TM Comp Bypass", false));
        p.push_back(std::make_unique<APB>(juce::ParameterID{tmShaperBypass, 1}, "TM Shaper Bypass", false));
        p.push_back(std::make_unique<APB>(juce::ParameterID{tmEqBypass, 1}, "TM EQ Bypass", false));
        p.push_back(std::make_unique<APB>(juce::ParameterID{tmCabBypass, 1}, "TM Cab Bypass", false));

        return { p.begin(), p.end() };
    }
}
