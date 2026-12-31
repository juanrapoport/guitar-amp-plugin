cmake_minimum_required(VERSION 3.22)

project(ToneForge VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
endif()

include(FetchContent)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON CACHE BOOL "Skip FetchContent git updates after initial clone")

# ------------------------------------------------------------------------------
# 1. JUCE
# ------------------------------------------------------------------------------
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.8
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ------------------------------------------------------------------------------
# 2. Eigen (header-only dependency for NeuralAmpModelerCore)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    eigen
    GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
    GIT_TAG        3.4.0
    GIT_SHALLOW    TRUE
)
FetchContent_GetProperties(eigen)
if(NOT eigen_POPULATED)
    FetchContent_Populate(eigen)
endif()

# ------------------------------------------------------------------------------
# 3. NeuralAmpModelerCore (compiled as a clean static library)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    NeuralAmpModelerCore
    GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
    GIT_TAG        v0.6.2
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES ""
)
FetchContent_GetProperties(NeuralAmpModelerCore)
if(NOT neuralampmodelercore_POPULATED)
    FetchContent_Populate(NeuralAmpModelerCore)
endif()

file(GLOB NAM_SOURCES_TOP
    "${neuralampmodelercore_SOURCE_DIR}/NAM/*.cpp"
    "${neuralampmodelercore_SOURCE_DIR}/NAM/*.c"
)
file(GLOB NAM_SOURCES_SUB
    "${neuralampmodelercore_SOURCE_DIR}/NAM/*/*.cpp"
)

add_library(NeuralAmpModelerCore STATIC ${NAM_SOURCES_TOP} ${NAM_SOURCES_SUB})
target_compile_features(NeuralAmpModelerCore PUBLIC cxx_std_20)
target_compile_definitions(NeuralAmpModelerCore PUBLIC NAM_ENABLE_A2_FAST)
target_include_directories(NeuralAmpModelerCore
    SYSTEM PUBLIC
        "${neuralampmodelercore_SOURCE_DIR}"
        "${neuralampmodelercore_SOURCE_DIR}/Dependencies/nlohmann"
        "${eigen_SOURCE_DIR}"
)
set_target_properties(NeuralAmpModelerCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
    target_compile_options(NeuralAmpModelerCore PRIVATE -O3 -Wno-unused-parameter -Wno-sign-compare -Wno-deprecated-declarations)
endif()

# ------------------------------------------------------------------------------
# 4. Rubber Band (single-file real-time pitch shifter)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    rubberband
    GIT_REPOSITORY https://github.com/breakfastquay/rubberband.git
    GIT_TAG        v3.3.0
    GIT_SHALLOW    TRUE
)
FetchContent_GetProperties(rubberband)
if(NOT rubberband_POPULATED)
    FetchContent_Populate(rubberband)
endif()

add_library(rubberband_single STATIC "${rubberband_SOURCE_DIR}/single/RubberBandSingle.cpp")
target_include_directories(rubberband_single SYSTEM PUBLIC "${rubberband_SOURCE_DIR}")
set_target_properties(rubberband_single PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(APPLE)
    target_link_libraries(rubberband_single PUBLIC "-framework Accelerate")
elseif(NOT MSVC)
    target_compile_options(rubberband_single PRIVATE -O3 -Wno-unused-parameter -Wno-sign-compare -Wno-unused-variable -Wno-deprecated-declarations)
endif()

# ------------------------------------------------------------------------------
# 5. Plugin Formats
# ------------------------------------------------------------------------------
set(TONEFORGE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND TONEFORGE_FORMATS AU)
endif()

juce_add_plugin(ToneForge
    COMPANY_NAME "ToneForge Audio"
    BUNDLE_ID "com.toneforge.ToneForge"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Tfrg
    PLUGIN_CODE Tfg1
    FORMATS ${TONEFORGE_FORMATS}
    PRODUCT_NAME "ToneForge"
)

set(TONEFORGE_SOURCES
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp

    Source/State/ParameterIDs.h
    Source/State/MidiLearnManager.h
    Source/State/MidiLearnManager.cpp
    Source/State/PresetManager.h
    Source/State/PresetManager.cpp

    Source/ReferenceAnalyzer.h
    Source/ReferenceAnalyzer.cpp

    Source/DSP/ChainNode.h
    Source/DSP/SignalChain.h
    Source/DSP/SignalChain.cpp
    Source/DSP/InputStage.h
    Source/DSP/InputStage.cpp
    Source/DSP/PitchTuner.h
    Source/DSP/PitchTuner.cpp
    Source/DSP/Pedals.h
    Source/DSP/Pedals.cpp
    Source/DSP/AmpNode.h
    Source/DSP/AmpNode.cpp
    Source/DSP/TubeAmpModel.h
    Source/DSP/TubeAmpModel.cpp
    Source/DSP/EqNode.h
    Source/DSP/EqNode.cpp
    Source/DSP/CabinetNode.h
    Source/DSP/CabinetNode.cpp
    Source/DSP/OutputStage.h
    Source/DSP/OutputStage.cpp
    Source/DSP/ToneMatchEngine.h
    Source/DSP/ToneMatchEngine.cpp

    Source/UI/ToneForgeLookAndFeel.h
    Source/UI/ToneForgeLookAndFeel.cpp
    Source/UI/MeterComponent.h
    Source/UI/TunerComponent.h
    Source/UI/PedalCardComponent.h
    Source/UI/PedalCardComponent.cpp
    Source/UI/SignalChainBar.h
    Source/UI/SignalChainBar.cpp
    Source/UI/AmpSectionComponent.h
    Source/UI/AmpSectionComponent.cpp
    Source/UI/CabinetEqComponent.h
    Source/UI/CabinetEqComponent.cpp
    Source/UI/ToneMatchComponent.h
    Source/UI/ToneMatchComponent.cpp
)

target_sources(ToneForge PRIVATE ${TONEFORGE_SOURCES})

target_include_directories(ToneForge PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")

target_compile_definitions(ToneForge
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODAL_LOOPS_PERMITTED=0
)

target_link_libraries(ToneForge
    PRIVATE
        NeuralAmpModelerCore
        rubberband_single
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ------------------------------------------------------------------------------
# 6. Headless DSP / Processor Verification Tests
# ------------------------------------------------------------------------------
option(TONEFORGE_BUILD_TESTS "Build headless DSP and processor verification tests" ON)
if(TONEFORGE_BUILD_TESTS)
    juce_add_console_app(ToneForgeTests
        PRODUCT_NAME "ToneForgeTests"
    )
    target_sources(ToneForgeTests PRIVATE
        Tests/DSPVerificationTests.cpp
        ${TONEFORGE_SOURCES}
    )
    target_include_directories(ToneForgeTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
    target_compile_definitions(ToneForgeTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_USE_MP3AUDIOFORMAT=1
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_DISPLAY_SPLASH_SCREEN=0
            JUCE_STANDALONE_APPLICATION=1
    )
    target_link_libraries(ToneForgeTests
        PRIVATE
            NeuralAmpModelerCore
            rubberband_single
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
endif()
