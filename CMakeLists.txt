cmake_minimum_required(VERSION 3.22)

# --- Ustawienia platformowe (muszą być PRZED project()) -------------------
# macOS: jedna wtyczka działająca na procesorach Apple Silicon i Intel
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# Windows: statyczne CRT, żeby użytkownik nie musiał instalować nic dodatkowego
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(PocketKeys VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- JUCE (pobierany automatycznie z GitHuba) -------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

# --- Próbki ---------------------------------------------------------------
# Wszystkie pliki z folderu Samples/ są wkompilowane w wtyczkę.
set(POCKETKEYS_SAMPLES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Samples"
    CACHE PATH "Folder z próbkami (WAV/FLAC)")

file(GLOB SAMPLE_FILES CONFIGURE_DEPENDS
    "${POCKETKEYS_SAMPLES_DIR}/*.wav"
    "${POCKETKEYS_SAMPLES_DIR}/*.WAV"
    "${POCKETKEYS_SAMPLES_DIR}/*.flac"
    "${POCKETKEYS_SAMPLES_DIR}/*.FLAC")

# Pliki DEMO_* są pomijane, gdy w folderze są też inne (Twoje) próbki,
# więc nie trzeba ich kasować przy podmianie.
set(REAL_SAMPLE_FILES ${SAMPLE_FILES})
list(FILTER REAL_SAMPLE_FILES EXCLUDE REGEX "/DEMO_[^/]*$")
if(REAL_SAMPLE_FILES)
    set(SAMPLE_FILES ${REAL_SAMPLE_FILES})
endif()

if(NOT SAMPLE_FILES)
    message(FATAL_ERROR
        "Brak plików WAV/FLAC w folderze: ${POCKETKEYS_SAMPLES_DIR}\n"
        "Wrzuć tam swoje próbki (patrz README.md).")
endif()

juce_add_binary_data(PocketKeysSamples SOURCES ${SAMPLE_FILES})

# --- Wtyczka --------------------------------------------------------------
set(PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PLUGIN_FORMATS AU)
endif()

juce_add_plugin(PocketKeys
    COMPANY_NAME                "Student Audio"
    PRODUCT_NAME                "Pocket Keys"
    BUNDLE_ID                   com.studentaudio.pocketkeys
    PLUGIN_MANUFACTURER_CODE    StAu
    PLUGIN_CODE                 Pkey
    FORMATS                     ${PLUGIN_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Sampler
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice)

target_sources(PocketKeys PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/NoteParser.h)

target_compile_definitions(PocketKeys PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(PocketKeys
    PRIVATE
        PocketKeysSamples
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
