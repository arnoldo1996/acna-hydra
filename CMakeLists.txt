cmake_minimum_required(VERSION 3.22)

project(ACNA_HYDRA VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(HYDRA
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.hydra"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcHy
    FORMATS VST3 Standalone
    PRODUCT_NAME "ACNA HYDRA"
    DESCRIPTION "Hydrodynamic spectral processor"
    PLUGIN_CATEGORY "Fx"
    VST3_CATEGORIES "Fx"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

juce_generate_juce_header(HYDRA)

target_sources(HYDRA PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/dsp/FluidEngine.cpp
    Source/dsp/SpectralEngine.cpp
    Source/ui/LookAndFeel.cpp
    Source/ui/Controls.cpp
    Source/ui/FluidDisplay.cpp
    Source/ui/BandBank.cpp)

target_include_directories(HYDRA PRIVATE Source)

target_compile_definitions(HYDRA PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

target_link_libraries(HYDRA PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

if (MSVC)
    target_compile_options(HYDRA PRIVATE /MP /bigobj /utf-8)
endif()

# Build-time, headless DSP verification.
juce_add_console_app(HYDRA_SelfTest PRODUCT_NAME "HYDRA Self Test")

target_sources(HYDRA_SelfTest PRIVATE Tests/SelfTest.cpp)

target_compile_definitions(HYDRA_SelfTest PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

target_link_libraries(HYDRA_SelfTest PRIVATE
    HYDRA
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if (MSVC)
    target_compile_options(HYDRA_SelfTest PRIVATE /MP /bigobj /utf-8)
endif()
