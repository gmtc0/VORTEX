cmake_minimum_required(VERSION 3.22)
project(VORTEX VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VORTEX_BUILD_TESTS "Compilar el test de audio del motor" ON)
set(VORTEX_JUCE_DIR "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")

if(VORTEX_JUCE_DIR)
    add_subdirectory(${VORTEX_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(VORTEX_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND VORTEX_FORMATS AU)
endif()

juce_add_plugin(VORTEX
    COMPANY_NAME "VORTEX Audio"
    PRODUCT_NAME "VORTEX"
    PLUGIN_MANUFACTURER_CODE Vrtx
    PLUGIN_CODE Vtx1
    FORMATS ${VORTEX_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(VORTEX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/VortexEngine.cpp)

target_compile_definitions(VORTEX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(VORTEX PRIVATE
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

if(VORTEX_BUILD_TESTS)
    add_executable(VortexEngineTest Tests/EngineTest.cpp Source/VortexEngine.cpp)
    target_compile_features(VortexEngineTest PRIVATE cxx_std_17)
endif()

if(VORTEX_BUILD_TESTS AND UNIX AND NOT APPLE)
    juce_add_console_app(VortexGuiShot PRODUCT_NAME "VortexGuiShot")
    target_sources(VortexGuiShot PRIVATE Tests/GuiShot.cpp)
    add_dependencies(VortexGuiShot VORTEX_VST3)
    target_link_libraries(VortexGuiShot PRIVATE
        ${CMAKE_BINARY_DIR}/VORTEX_artefacts/$<CONFIG>/libVORTEX_SharedCode.a
        juce::juce_audio_utils)
    target_compile_definitions(VortexGuiShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
endif()
