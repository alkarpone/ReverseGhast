cmake_minimum_required(VERSION 3.22)
set(REVERSEGHAST_VERSION "0.6" CACHE STRING "Release version for the plugin")
if(NOT REVERSEGHAST_VERSION MATCHES "^([0-9])\\.([0-9])(\\.([0-9]))?$")
    message(FATAL_ERROR "Use a version with single-digit components, such as 0.5 or 1.0.1.")
endif()
set(reverseghast_major "${CMAKE_MATCH_1}")
set(reverseghast_minor "${CMAKE_MATCH_2}")
set(reverseghast_patch "${CMAKE_MATCH_4}")
if(reverseghast_patch STREQUAL "0")
    message(FATAL_ERROR "Omit the zero patch component, for example use 0.5 instead of 0.5.0.")
endif()
if(reverseghast_patch STREQUAL "")
    set(reverseghast_patch "0")
endif()
project(ReverseGhast VERSION "${REVERSEGHAST_VERSION}" LANGUAGES C CXX)
set(reverseghast_product_name "ReverseGhast${REVERSEGHAST_VERSION}")
# Each release gets a distinct four-character JUCE plug-in code.
set(reverseghast_plugin_code "R${reverseghast_major}${reverseghast_minor}${reverseghast_patch}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(REVERSEGHAST_JUCE_PATH "$ENV{JUCE_DIR}" CACHE PATH "Path to a shared JUCE 8.0.14 source checkout")
if(NOT EXISTS "${REVERSEGHAST_JUCE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR "Set REVERSEGHAST_JUCE_PATH to a JUCE 8.0.14 source checkout.")
endif()
add_subdirectory("${REVERSEGHAST_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

set(reverseghast_formats VST3 Standalone)
if(APPLE)
    list(APPEND reverseghast_formats AU)
endif()

juce_add_plugin(ReverseGhast
    PRODUCT_NAME "${reverseghast_product_name}"
    COMPANY_NAME "Vojta"
    BUNDLE_ID "com.alkarpone.reverseghast.v${reverseghast_major}${reverseghast_minor}${reverseghast_patch}"
    PLUGIN_MANUFACTURER_CODE RgAu
    PLUGIN_CODE "${reverseghast_plugin_code}"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS ${reverseghast_formats})

if(WIN32)
    option(REVERSEGHAST_DEPLOY_VST3 "Copy the built VST3 to the system plug-in folder" ON)
    set(REVERSEGHAST_VST3_DESTINATION "C:/Program Files/Common Files/VST3/ReverseGhast"
        CACHE PATH "Directory for versioned VST3 bundles")
    set(reverseghast_vst3_bundle
        "${CMAKE_CURRENT_BINARY_DIR}/ReverseGhast_artefacts/$<CONFIG>/VST3/${reverseghast_product_name}.vst3")
    if(REVERSEGHAST_DEPLOY_VST3)
        add_custom_command(TARGET ReverseGhast_VST3 POST_BUILD
            COMMAND "${CMAKE_COMMAND}"
                "-DSOURCE_BUNDLE=${reverseghast_vst3_bundle}"
                "-DDESTINATION=${REVERSEGHAST_VST3_DESTINATION}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/DeployVst3.cmake"
            VERBATIM)
    endif()
endif()

target_sources(ReverseGhast PRIVATE
    Source/EditorHelp.cpp
    Source/FactoryPatches.cpp
    Source/KickBassDisplay.cpp
    Source/Modulation.cpp
    Source/SmartMacros.cpp
    Source/SmartMacroDisplay.cpp
    Source/PatchVariation.cpp
    Source/ModulationDisplay.cpp
    Source/KickParameters.cpp
    Source/LoudnessParameters.cpp
    Source/PluginEditor.cpp
    Source/PluginProcessor.cpp
    Source/SynthParameters.cpp
    Source/DSP/BodyProcessor.cpp
    Source/DSP/ClipperProcessor.cpp
    Source/DSP/DistortionAlgorithms.cpp
    Source/DSP/DistortionEngine.cpp
    Source/DSP/DistortionStageProcessor.cpp
    Source/DSP/EnvelopeFollower.cpp
    Source/DSP/FlangerProcessor.cpp
    Source/DSP/KickAnalysis.cpp
    Source/DSP/KickBassEngine.cpp
    Source/DSP/KickPreview.cpp
    Source/DSP/KickTiming.cpp
    Source/DSP/LoudnessDynamics.cpp
    Source/DSP/LoudnessEngine.cpp
    Source/DSP/LoudnessOutput.cpp
    Source/DSP/ParametricEq.cpp
    Source/DSP/ResonanceSuppressor.cpp
    Source/DSP/ModulationCurve.cpp
    Source/DSP/ModulationSources.cpp
    Source/DSP/MotionLFO.cpp
    Source/DSP/MonoVoice.cpp
    Source/DSP/NotchBankProcessor.cpp
    Source/DSP/Oscillator.cpp
    Source/DSP/OutputProtection.cpp
    Source/DSP/PhaserFilterProcessor.cpp
    Source/DSP/PostEQProcessor.cpp
    Source/DSP/PreEQProcessor.cpp
    Source/DSP/SpectrumAnalysis.cpp
    Source/DSP/SubProcessor.cpp
    Source/DSP/SynthEnvelopes.cpp
    Source/DSP/SynthFilter.cpp
    Source/DSP/TextureProcessor.cpp
    Source/DSP/ThreeBandCrossover.cpp)

target_compile_definitions(ReverseGhast PUBLIC
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_compile_options(ReverseGhast PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/bigobj>")
target_link_libraries(ReverseGhast
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

include(CTest)
if(BUILD_TESTING)
    add_executable(ReverseGhastTests Tests/DspTests.cpp Tests/SynthTests.cpp Tests/DistortionTests.cpp Tests/LoudnessTests.cpp
        Tests/KickBassTests.cpp Tests/ModulationSourceTests.cpp Tests/ModulationTests.cpp Tests/SmartMacroTests.cpp Tests/EditorTests.cpp)
    target_include_directories(ReverseGhastTests PRIVATE
        Source "$<TARGET_PROPERTY:ReverseGhast,INCLUDE_DIRECTORIES>")
    target_compile_definitions(ReverseGhastTests PRIVATE
        "$<TARGET_PROPERTY:ReverseGhast,COMPILE_DEFINITIONS>")
    target_link_libraries(ReverseGhastTests PRIVATE ReverseGhast)
    add_test(NAME ReverseGhast.Dsp COMMAND ReverseGhastTests)
    add_test(NAME ReverseGhast.Editor COMMAND ReverseGhastTests --editor)
endif()
