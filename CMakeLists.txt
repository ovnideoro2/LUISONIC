cmake_minimum_required(VERSION 3.22)

# Runtime de C++ enlazado estaticamente: el .vst3 no pide instalar nada extra (VC++ Redistributable).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(LuisonicFM VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.12
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------- Luisonic FM (solo salida estereo)
juce_add_plugin(LuisonicFM
    COMPANY_NAME            "Luisonic"
    PLUGIN_MANUFACTURER_CODE Lsnc
    PLUGIN_CODE             Lfm1
    FORMATS                 VST3
    PRODUCT_NAME            "Luisonic FM"
    IS_SYNTH                TRUE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES         Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

# ---------------------------------------------------------------- Luisonic FM Multi (estereo + 6 salidas individuales)
juce_add_plugin(LuisonicFMMulti
    COMPANY_NAME            "Luisonic"
    PLUGIN_MANUFACTURER_CODE Lsnc
    PLUGIN_CODE             Lfm2
    FORMATS                 VST3
    PRODUCT_NAME            "Luisonic FM Multi"
    IS_SYNTH                TRUE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES         Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Configuracion comun a los dos plugins (mismo codigo fuente)
foreach(lf_target LuisonicFM LuisonicFMMulti)
    target_sources(${lf_target} PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

    target_compile_definitions(${lf_target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)   # sin los 2080 parametros MIDI CC fantasma (Live los enumera en cada cambio de ruteo)

    target_link_libraries(${lf_target}
        PRIVATE
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags)
endforeach()

# Solo la version Multi declara las 6 salidas individuales
target_compile_definitions(LuisonicFMMulti PUBLIC LF_MULTI_OUT=1)
