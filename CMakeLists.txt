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

# --- Brzmienia (próbki) -----------------------------------------------------
# Każdy podfolder w Samples/ to osobne brzmienie (nazwa folderu = nazwa w menu), np.:
#   Samples/Organy/KEYS_036.flac
#   Samples/Pianino/KEYS_036.flac
# Pliki luzem w Samples/ trafiają do brzmienia "Default".
# Wszystko jest wkompilowane w wtyczkę.
set(POCKETKEYS_SAMPLES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Samples"
    CACHE PATH "Folder z brzmieniami (WAV/FLAC)")

file(GLOB_RECURSE FOUND_SAMPLES CONFIGURE_DEPENDS
    RELATIVE "${POCKETKEYS_SAMPLES_DIR}"
    "${POCKETKEYS_SAMPLES_DIR}/*.wav"
    "${POCKETKEYS_SAMPLES_DIR}/*.WAV"
    "${POCKETKEYS_SAMPLES_DIR}/*.flac"
    "${POCKETKEYS_SAMPLES_DIR}/*.FLAC")

# Pliki DEMO_* są pomijane, gdy są też inne (Twoje) próbki.
set(REAL_SAMPLES ${FOUND_SAMPLES})
list(FILTER REAL_SAMPLES EXCLUDE REGEX "(^|/)DEMO_[^/]*$")
if(REAL_SAMPLES)
    set(FOUND_SAMPLES ${REAL_SAMPLES})
endif()

if(NOT FOUND_SAMPLES)
    message(FATAL_ERROR
        "Brak plików WAV/FLAC w folderze: ${POCKETKEYS_SAMPLES_DIR}\n"
        "Wrzuć tam swoje próbki (patrz README.md).")
endif()

# Pliki są kopiowane pod nazwami "<Brzmienie>__<plik>", bo wkompilowane zasoby
# nie mogą mieć powtarzających się nazw (np. 036.wav w kilku brzmieniach).
set(FLAT_DIR "${CMAKE_BINARY_DIR}/pocketkeys_samples")
file(REMOVE_RECURSE "${FLAT_DIR}")
file(MAKE_DIRECTORY "${FLAT_DIR}")

set(SAMPLE_FILES "")
foreach(rel IN LISTS FOUND_SAMPLES)
    get_filename_component(rel_dir  "${rel}" DIRECTORY)
    get_filename_component(rel_name "${rel}" NAME)
    if(rel_dir STREQUAL "")
        set(patch_name "Default")
    else()
        string(REPLACE "/" " - " patch_name "${rel_dir}")
    endif()
    set(flat_file "${FLAT_DIR}/${patch_name}__${rel_name}")
    configure_file("${POCKETKEYS_SAMPLES_DIR}/${rel}" "${flat_file}" COPYONLY)
    list(APPEND SAMPLE_FILES "${flat_file}")
endforeach()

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

# --- Testy dla programistów (domyślnie wyłączone) ---------------------------
option(POCKETKEYS_BUILD_TESTS "Zbuduj testy silnika" OFF)
if(POCKETKEYS_BUILD_TESTS)
    add_executable(PocketKeysTests tests/engine_test.cpp)
    target_include_directories(PocketKeysTests PRIVATE "${juce_SOURCE_DIR}/modules")
    target_link_libraries(PocketKeysTests PRIVATE PocketKeys)
endif()
