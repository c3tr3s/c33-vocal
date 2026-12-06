cmake_minimum_required(VERSION 3.22)

project(C33_VOCAL VERSION 0.5.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: usa una copia local si existe (JUCE_DIR), si no la descarga
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(C33Vocal
    COMPANY_NAME "C33"
    PLUGIN_MANUFACTURER_CODE Cetr
    PLUGIN_CODE Cvoc
    FORMATS VST3
    PRODUCT_NAME "C33 Vocal"
    VST3_CATEGORIES Fx Dynamics EQ Reverb
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

set(C33_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/ui/Components.cpp
    src/ui/Visuals.cpp
    src/ui/Studio.cpp
    src/PresetManager.cpp)

target_sources(C33Vocal PRIVATE ${C33_SOURCES})

target_include_directories(C33Vocal PRIVATE src)

target_compile_definitions(C33Vocal PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(C33Vocal
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Pruebas del DSP (sin JUCE)
option(C33_BUILD_TESTS "Compilar pruebas del DSP" OFF)
if(C33_BUILD_TESTS)
    add_executable(test_chain tests/test_chain.cpp)
endif()

# Prueba del plugin completo sin DAW (procesador, estado, bypass y captura de la interfaz)
option(C33_BUILD_HOST_TEST "Compilar la prueba de host" OFF)
if(C33_BUILD_HOST_TEST)
    juce_add_console_app(c33_host_test)
    target_sources(c33_host_test PRIVATE tests/host_test.cpp ${C33_SOURCES})
    target_include_directories(c33_host_test PRIVATE src)
    target_compile_definitions(c33_host_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(c33_host_test PRIVATE juce::juce_audio_processors juce::juce_gui_basics
                          juce::juce_recommended_config_flags)
endif()
