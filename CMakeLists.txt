cmake_minimum_required(VERSION 3.22)

# Universal macOS binary by default; override with -DCMAKE_OSX_ARCHITECTURES=arm64 or x86_64.
if(APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

# Static MSVC runtime: the plugin then needs no Visual C++ redistributable on the target machine.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(POLAR83 VERSION 1.0.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJC OBJCXX)
endif()

option(POLAR83_BUILD_PLUGIN "Build the JUCE plugin (VST3 / AU / Standalone)" ON)
option(POLAR83_BUILD_TESTS  "Build the tests" ON)
set(POLAR83_JUCE_PATH "" CACHE PATH "Existing JUCE 8 checkout; empty = download the pinned version")
set(POLAR83_JUCE_TAG "8.0.4" CACHE STRING "JUCE tag used when downloading")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---- DSP core: C++17 standard library only ------------------------------------------------
add_library(polar83_core STATIC
    Source/OriginalPH830/PH830Engine.cpp
    Source/PhaseMatrix/PhaseMatrix.cpp
    Source/PhaseDistortion/PhaseDistortion.cpp
    Source/Resonator/Resonator.cpp
    Source/PhaseFreeze/SpectralFreeze.cpp
    Source/Modulation/ModulationEngine.cpp
    Source/TimeDesigner/TimeDesigner.cpp
    Source/PhaseEvolution/PhaseEvolution.cpp
    Source/Routing/RoutingEngine.cpp
    Source/Engine/PolarEngine.cpp
    Source/Presets/FactoryPresets.cpp)
target_include_directories(polar83_core PUBLIC Source Source/OriginalPH830)
target_compile_features(polar83_core PUBLIC cxx_std_17)
set_target_properties(polar83_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(polar83_core PUBLIC /utf-8 PRIVATE /W3)
    target_compile_definitions(polar83_core PUBLIC _USE_MATH_DEFINES NOMINMAX)
else()
    # GCC/Clang: vectorise the mode banks also in RelWithDebInfo builds.
    target_compile_options(polar83_core PRIVATE -Wall -Wextra $<$<NOT:$<CONFIG:Debug>>:-O3>)
endif()

if(POLAR83_BUILD_TESTS)
    enable_testing()
    function(polar83_test name source)
        add_executable(${name} ${source})
        target_link_libraries(${name} PRIVATE polar83_core)
        target_include_directories(${name} PRIVATE Tests)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()
    polar83_test(polar83_original  Tests/DSPTests/OriginalEngineTests.cpp)
    polar83_test(polar83_modules   Tests/DSPTests/ModuleTests.cpp)
    polar83_test(polar83_stability Tests/StabilityTests/StabilityTests.cpp)
    polar83_test(polar83_presets   Tests/PresetTests/FactoryPresetTests.cpp)
endif()

if(POLAR83_BUILD_PLUGIN)
    if(POLAR83_JUCE_PATH)
        add_subdirectory(${POLAR83_JUCE_PATH} ${CMAKE_BINARY_DIR}/juce EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG ${POLAR83_JUCE_TAG}
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()

    set(POLAR83_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND POLAR83_FORMATS AU)
    endif()

    juce_add_plugin(POLAR83
        PRODUCT_NAME "POLAR 83"
        COMPANY_NAME "POLAR 83 Project"
        BUNDLE_ID com.polar83project.polar83
        PLUGIN_MANUFACTURER_CODE Pl83
        PLUGIN_CODE Pol8
        FORMATS ${POLAR83_FORMATS}
        VST3_CATEGORIES Fx Modulation Stereo
        AU_MAIN_TYPE kAudioUnitType_MusicEffect
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_SYNTH FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "The standalone application processes live audio input."
        COPY_PLUGIN_AFTER_BUILD FALSE)

    target_sources(POLAR83 PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/ParameterLayout.cpp
        Source/Presets/PresetManager.cpp
        Source/Presets/PresetState.cpp
        Source/GUI/Theme.cpp
        Source/GUI/Controls.cpp
        Source/GUI/PluginEditor.cpp
        Source/GUI/Page.cpp
        Source/GUI/VintagePage.cpp
        Source/GUI/MatrixPage.cpp
        Source/GUI/MotionPage.cpp
        Source/GUI/ExperimentalPage.cpp
        Source/GUI/TimeDesignerPage.cpp
        Source/GUI/PresetPage.cpp)
    target_compile_definitions(POLAR83 PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=0)
    target_link_libraries(POLAR83
        PRIVATE
            polar83_core
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    if(POLAR83_BUILD_TESTS)
        # Uses the plugin's shared code with the same settings; JUCE is not compiled again.
        add_executable(polar83_integration Tests/IntegrationTests/PluginTests.cpp)
        target_include_directories(polar83_integration PRIVATE $<TARGET_PROPERTY:POLAR83,INCLUDE_DIRECTORIES>)
        target_compile_definitions(polar83_integration PRIVATE $<TARGET_PROPERTY:POLAR83,COMPILE_DEFINITIONS>)
        target_link_libraries(polar83_integration PRIVATE POLAR83)
        add_test(NAME polar83_integration COMMAND polar83_integration)
    endif()
endif()

# Renders the audio examples in Documentation/Demo through the real engine and factory presets.
option(POLAR83_BUILD_DEMO "Build the demo renderer" OFF)
if(POLAR83_BUILD_DEMO)
    add_executable(polar83_demo Tools/RenderDemo.cpp)
    target_link_libraries(polar83_demo PRIVATE polar83_core)
endif()
