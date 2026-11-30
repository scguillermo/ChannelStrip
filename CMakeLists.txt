# =============================================================================
#  Channel Strip — plugin Audio Unit / VST3 / Standalone hecho con JUCE
#
#  Compilar en Mac (ver README.md):
#     cmake -B build -G Xcode
#     cmake --build build --config Release
# =============================================================================
cmake_minimum_required(VERSION 3.22)

# Deben fijarse ANTES de project() para que afecten a todo el proyecto.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Versión mínima de macOS")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Binario universal: Apple Silicon + Intel")

project(ChannelStrip VERSION 3.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# -----------------------------------------------------------------------------
#  JUCE: usa una copia local si se indica -DCS_JUCE_PATH=/ruta/a/JUCE;
#  si no, la descarga automáticamente de GitHub (solo la primera vez).
# -----------------------------------------------------------------------------
set(CS_JUCE_PATH "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")
set(CS_JUCE_TAG "9.0.6" CACHE STRING "Versión de JUCE a descargar")

if(CS_JUCE_PATH)
    add_subdirectory(${CS_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${CS_JUCE_TAG}
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# -----------------------------------------------------------------------------
#  El plugin
# -----------------------------------------------------------------------------
set(CS_FORMATS AU VST3 Standalone CACHE STRING "Formatos a compilar")

juce_add_plugin(ChannelStrip
    PRODUCT_NAME                "Channel Strip"
    VERSION                     ${PROJECT_VERSION}
    COMPANY_NAME                "MiEstudio"            # <- cámbialo por tu nombre o marca
    BUNDLE_ID                   com.miestudio.channelstrip
    PLUGIN_MANUFACTURER_CODE    Mest                   # 4 caracteres, al menos 1 mayúscula — debe ser único para ti
    PLUGIN_CODE                 Chst                   # 4 caracteres, único por plugin
    FORMATS                     ${CS_FORMATS}

    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE

    AU_MAIN_TYPE                kAudioUnitType_Effect
    VST3_CATEGORIES             Fx Dynamics EQ

    # Copia el plugin a ~/Library/Audio/Plug-Ins/{Components,VST3} al compilar
    COPY_PLUGIN_AFTER_BUILD     TRUE)

target_sources(ChannelStrip PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/host/HostedSlot.cpp
    Source/host/AUNames.cpp
    Source/ui/LookAndFeel.cpp
    Source/ui/Widgets.cpp
    Source/ui/Displays.cpp
    Source/ui/HeaderBar.cpp
    Source/ui/InsertSlot.cpp
    Source/ui/ChainBar.cpp
    Source/ui/MacroPanel.cpp
    Source/ui/PresetBrowser.cpp
    Source/ui/SessionPanels.cpp)

target_include_directories(ChannelStrip PRIVATE Source)

target_compile_definitions(ChannelStrip PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    # Alojar plugins de terceros dentro de los inserts
    JUCE_PLUGINHOST_AU=1
    JUCE_PLUGINHOST_VST3=1)

target_link_libraries(ChannelStrip
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# -----------------------------------------------------------------------------
#  Pruebas del núcleo DSP (C++ puro, no necesitan JUCE)
#     cmake -B build -DCS_BUILD_TESTS=ON && cmake --build build --target DspTests
# -----------------------------------------------------------------------------
option(CS_BUILD_TESTS "Compilar las pruebas del DSP" OFF)
if(CS_BUILD_TESTS)
    add_executable(DspTests Tests/DspTests.cpp)
    target_include_directories(DspTests PRIVATE Source)
    enable_testing()
    add_test(NAME DspTests COMMAND DspTests)
endif()
