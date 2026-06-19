cmake_minimum_required(VERSION 3.22)
project(Cogg VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)

# ── JUCE path — override with -DJUCE_PATH=/path/to/JUCE ─────────────────────
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    # Fallback: FetchContent if no path provided
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.13
    )
    FetchContent_MakeAvailable(JUCE)
endif()

message(STATUS ">>> BEFORE juce_add_plugin call <<<")

if(APPLE)
    set(COGG_FORMATS AU VST3 Standalone)
else()
    set(COGG_FORMATS VST3 Standalone)
endif()

message(STATUS ">>> COGG_FORMATS = ${COGG_FORMATS} <<<")

juce_add_plugin(Cogg
    COMPANY_NAME            "plasmatic"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Manu
    PLUGIN_CODE             Gfv4
    FORMATS                 ${COGG_FORMATS}
    PRODUCT_NAME            "Cogg"
)

message(STATUS ">>> AFTER juce_add_plugin call - target Cogg should now exist <<<")

if(TARGET Cogg)
    message(STATUS ">>> CONFIRMED: Cogg target exists <<<")
else()
    message(STATUS ">>> ERROR: Cogg target does NOT exist <<<")
endif()

target_sources(Cogg
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_compile_definitions(Cogg
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISABLE_CAUTIOUS_PARAMETER_ID_CHECKING=1
)

target_link_libraries(Cogg
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
