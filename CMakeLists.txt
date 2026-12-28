cmake_minimum_required(VERSION 3.22)
# Must come before project(), which otherwise fixes the target to the Mac that builds it
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(OrbitChop VERSION 0.9.2 LANGUAGES C CXX OBJC OBJCXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Downloads JUCE 8.0.4, or uses a copy you already have: -DJUCE_DIR=/path/to/JUCE
set(JUCE_DIR "" CACHE PATH "JUCE source")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(OrbitChop
    COMPANY_NAME "orbitn.n3"
    COMPANY_COPYRIGHT "Copyright (C) 2026 orbitn.n3. Licensed under the GNU AGPL v3."
    BUNDLE_ID com.orbitn-n3.orbitchop
    PLUGIN_MANUFACTURER_CODE Glen      # never change: Logic projects find the plug-in by this code
    PLUGIN_CODE Pchp
    FORMATS AU Standalone
    PRODUCT_NAME "OrbitChop"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE "kAudioUnitType_MusicDevice")

target_sources(OrbitChop PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(OrbitChop PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(OrbitChop
    PRIVATE juce::juce_audio_utils juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Runs the whole plug-in without a host: capture, chops, save/restore, export, screenshots
option(ORBITCHOP_CHECK "Build the self-check" OFF)
if(ORBITCHOP_CHECK)
    juce_add_console_app(OrbitChopCheck PRODUCT_NAME "OrbitChopCheck")
    target_sources(OrbitChopCheck PRIVATE tests/plugin_check.cpp)
    target_link_libraries(OrbitChopCheck PRIVATE OrbitChop)
    target_include_directories(OrbitChopCheck PRIVATE $<TARGET_PROPERTY:OrbitChop,INCLUDE_DIRECTORIES>)
    target_compile_definitions(OrbitChopCheck PRIVATE $<TARGET_PROPERTY:OrbitChop,COMPILE_DEFINITIONS>)
endif()
