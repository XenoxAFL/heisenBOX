cmake_minimum_required(VERSION 3.22)

# ---------------------------------------------------------------------------
#  heisenBOX – granular buffer effect (Particular-Sound)
#  Name/IDs centrally here. Rename the product by changing these values.
# ---------------------------------------------------------------------------
set(PRODUCT_NAME      "heisenBOX")
set(COMPANY_NAME      "Particular-Sound")
set(BUNDLE_ID         "de.particularsound.heisenbox")
set(PLUGIN_CODE       "Hbox")
set(MANUFACTURER_CODE "PtSd")

project(HEISENBOX VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# JUCE: use a local checkout if present (./JUCE or -DJUCE_DIR=...), otherwise fetch it.
if(NOT DEFINED JUCE_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
endif()
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.9
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(HG_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND HG_FORMATS AU)
endif()

option(HG_COPY_AFTER_BUILD "Install the plugins into the system plugin folders after building" ON)

juce_add_plugin(HeisenBox
    PRODUCT_NAME              "${PRODUCT_NAME}"
    COMPANY_NAME              "${COMPANY_NAME}"
    BUNDLE_ID                 "${BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE  ${MANUFACTURER_CODE}
    PLUGIN_CODE               ${PLUGIN_CODE}
    FORMATS                   ${HG_FORMATS}
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD   ${HG_COPY_AFTER_BUILD}
    VST3_CATEGORIES           Fx Delay
    AU_MAIN_TYPE              kAudioUnitType_MusicEffect
    DESCRIPTION               "Granular buffer effect")

# Factory presets: every .hgpreset file in Presets/ is embedded into the plugin
file(GLOB HG_FACTORY_PRESETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Presets/*.hgpreset")
list(SORT HG_FACTORY_PRESETS)

juce_add_binary_data(HeisenBoxData SOURCES
    ${HG_FACTORY_PRESETS}
    Resources/Logo.png
    Resources/BarlowSemiCondensed-Medium.ttf
    Resources/BarlowSemiCondensed-SemiBold.ttf
    Resources/BarlowSemiCondensed-Bold.ttf)

target_sources(HeisenBox PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Presets.cpp
    Source/UI.cpp)

target_compile_definitions(HeisenBox PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(HeisenBox
    PRIVATE
        HeisenBoxData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# CLAP format via clap-juce-extensions (MIT)
option(HG_BUILD_CLAP "Build the CLAP format" ON)
if(HG_BUILD_CLAP)
    include(FetchContent)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG        6da5b6dc5b3c342c99409410c2251c3f95a0b761
        GIT_SUBMODULES_RECURSE TRUE)
    FetchContent_MakeAvailable(clap-juce-extensions)
    clap_juce_extensions_plugin(TARGET HeisenBox
        CLAP_ID "de.particularsound.heisenbox"
        CLAP_FEATURES audio-effect granular glitch stereo)
endif()

# Optional offline DSP test (not part of the plugin)
option(HG_BUILD_TESTS "Build offline DSP test" OFF)
if(HG_BUILD_TESTS)
    juce_add_console_app(HeisenBoxTest PRODUCT_NAME "HeisenBoxTest")
    target_sources(HeisenBoxTest PRIVATE
        Tests/OfflineTest.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Presets.cpp
        Source/UI.cpp)
    target_compile_definitions(HeisenBoxTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="${PRODUCT_NAME}"
        JucePlugin_Manufacturer="${COMPANY_NAME}"
        JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(HeisenBoxTest PRIVATE
        HeisenBoxData juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
