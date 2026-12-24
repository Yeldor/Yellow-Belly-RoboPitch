cmake_minimum_required(VERSION 3.22)

# The oldest macOS it runs on: every Apple silicon Mac, and Intel ones back to about 2014. Windows ignores this.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS supported")

project(RoboPitch VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime: the plugin is handed out as a download, and a dynamic CRT
# crashes inside hosts that ship an older MSVCP140.dll (VS 17.10+ std::mutex change)
# or fails to load on machines without the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---------------------------------------------------------------------------
#  JUCE - local copy, the one next door in MathParameter, or fetch it.
# ---------------------------------------------------------------------------
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../MathParameter/JUCE/CMakeLists.txt")
    message(STATUS "RoboPitch: reusing JUCE from ../MathParameter")
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../MathParameter/JUCE" JUCE-build)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.14
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

include(brandkit/brandkit.cmake)

# The manufacturer and plugin codes never change: DAWs find the plugin in saved
# projects by them, whatever it is called.
juce_add_plugin(RoboPitch
    VERSION                  ${PROJECT_VERSION}
    COMPANY_NAME             "${BRAND}"
    BUNDLE_ID                "com.yeldor.robopitch"
    PLUGIN_MANUFACTURER_CODE Trst
    PLUGIN_CODE              Rbpt
    FORMATS                  VST3 AU Standalone
    PRODUCT_NAME             "${BRAND} RoboPitch"
    ICON_BIG                 "${CMAKE_CURRENT_SOURCE_DIR}/brandkit/farmer-icon.png"
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    VST3_CATEGORIES          Fx "Pitch Shift"
    AU_MAIN_TYPE             kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD  FALSE)

juce_generate_juce_header(RoboPitch)

set(RP_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/HourglassDisplay.cpp
    Source/PitchWheel.cpp
    Source/StepSequencer.cpp
    Source/WaveScope.cpp
    Source/PresetBar.cpp)

target_sources(RoboPitch PRIVATE ${RP_SOURCES})

set(RP_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    RP_VERSION_STRING="${PROJECT_VERSION}")

target_compile_definitions(RoboPitch PUBLIC ${RP_DEFS})

set(RP_BRAND PRODUCT "${BRAND} RoboPitch" REPO ${BRAND_SLUG}-RoboPitch KEY robopitch-win64)
brandkit_add(RoboPitch ${RP_BRAND})

target_link_libraries(RoboPitch
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
#  Offline harness: renders audio through the processor, checks the pitch,
#  and snapshots the editor to PNG. Not shipped.
#    cmake -B build -DRP_BUILD_TOOLS=ON
# ---------------------------------------------------------------------------
option(RP_BUILD_TOOLS "Build the offline RoboPitch test harness" OFF)

if (RP_BUILD_TOOLS)
    juce_add_console_app(RoboPitchTest PRODUCT_NAME "RoboPitchTest")
    juce_generate_juce_header(RoboPitchTest)
    target_sources(RoboPitchTest PRIVATE Tools/RoboPitchTest.cpp ${RP_SOURCES})
    target_include_directories(RoboPitchTest PRIVATE Source)
    brandkit_add(RoboPitchTest ${RP_BRAND})
    target_compile_definitions(RoboPitchTest PUBLIC
        ${RP_DEFS}
        JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Name="RoboPitch"
        JucePlugin_IsSynth=0
        JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0
        JucePlugin_VSTNumMidiInputs=0
        JucePlugin_VSTNumMidiOutputs=0)
    target_link_libraries(RoboPitchTest
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()

if (RP_BUILD_TOOLS AND WIN32)
    # Loads the built .vst3 through JUCE's VST3 host, the way a DAW does.
    juce_add_console_app(HostCheck PRODUCT_NAME "HostCheck")
    juce_generate_juce_header(HostCheck)
    target_sources(HostCheck PRIVATE Tools/HostCheck.cpp)
    target_compile_definitions(HostCheck PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(HostCheck
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
