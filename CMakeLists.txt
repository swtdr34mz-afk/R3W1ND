cmake_minimum_required (VERSION 3.22)

# Oldest macOS the app runs on. Must be set before project(), otherwise the build machine's
# own macOS version becomes the minimum.
set (CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project (R3W1ND VERSION 1.0.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Core: plain C++, no JUCE. The tape (ring file), overview, WAV writer, saving.
# ---------------------------------------------------------------------------
add_library (r3w1nd_core STATIC
    core/Tape.cpp
    core/Wav.cpp
    core/Export.cpp)
target_include_directories (r3w1nd_core PUBLIC core)
target_compile_features (r3w1nd_core PUBLIC cxx_std_20)

option (R3W1ND_BUILD_TESTS "Build core tests" ON)
if (R3W1ND_BUILD_TESTS)
    enable_testing()
    find_package (Threads REQUIRED)
    add_executable (CoreTests tests/CoreTests.cpp)
    target_link_libraries (CoreTests PRIVATE r3w1nd_core Threads::Threads)
    add_test (NAME CoreTests COMMAND CoreTests)
endif()

option (R3W1ND_BUILD_APP "Build the JUCE application" ON)
if (NOT R3W1ND_BUILD_APP)
    return()
endif()

# ---------------------------------------------------------------------------
# JUCE: use ./JUCE (git submodule) if present, else download the pinned version.
# ---------------------------------------------------------------------------
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory (JUCE)
elseif (DEFINED SWTD_JUCE_PATH)
    add_subdirectory ("${SWTD_JUCE_PATH}" JUCE)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable (JUCE)
endif()

juce_add_gui_app (R3W1ND
    PRODUCT_NAME "R3W1ND"
    COMPANY_NAME "SWTD AUDIO"
    BUNDLE_ID "com.swtdaudio.r3w1nd"
    VERSION ${PROJECT_VERSION}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "R3W1ND records the inputs of your audio interface (macOS calls every input a microphone)."
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE)

target_sources (R3W1ND PRIVATE
    app/Main.cpp
    app/Lang.cpp
    app/Style.cpp
    app/Engine.cpp
    app/Lanes.cpp
    app/MainComponent.cpp)

target_include_directories (R3W1ND PRIVATE app swtd-core)

target_compile_definitions (R3W1ND PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:R3W1ND,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:R3W1ND,JUCE_VERSION>")

option (R3W1ND_SELFTEST "Test builds only: play synthetic instruments instead of an audio device" OFF)
if (R3W1ND_SELFTEST)
    target_compile_definitions (R3W1ND PRIVATE R3W1ND_SELFTEST=1)
endif()

# Build machines without ALSA/JACK headers (local test builds only; releases always have them).
option (R3W1ND_NO_LINUX_AUDIO "Build without ALSA and JACK" OFF)
if (R3W1ND_NO_LINUX_AUDIO)
    target_compile_definitions (R3W1ND PRIVATE JUCE_ALSA=0 JUCE_JACK=0)
endif()

target_link_libraries (R3W1ND
    PRIVATE
        r3w1nd_core
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_utils
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# The demo film and the README screenshots (tools/film.cpp + tools/edit_film.py). Not part of releases.
# ---------------------------------------------------------------------------
option (R3W1ND_FILM_TOOL "Build the film/screenshot tool" OFF)
if (R3W1ND_FILM_TOOL)
    juce_add_console_app (R3W1NDFilm PRODUCT_NAME "R3W1NDFilm")
    target_sources (R3W1NDFilm PRIVATE
        tools/film.cpp
        app/Lang.cpp
        app/Style.cpp
        app/Engine.cpp
        app/Lanes.cpp
        app/MainComponent.cpp)
    target_include_directories (R3W1NDFilm PRIVATE app swtd-core)
    target_compile_definitions (R3W1NDFilm PRIVATE
        R3W1ND_SELFTEST=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
    if (R3W1ND_NO_LINUX_AUDIO)
        target_compile_definitions (R3W1NDFilm PRIVATE JUCE_ALSA=0 JUCE_JACK=0)
    endif()
    target_link_libraries (R3W1NDFilm PRIVATE r3w1nd_core
        juce::juce_audio_basics juce::juce_audio_devices juce::juce_audio_formats juce::juce_audio_utils
        juce::juce_events juce::juce_graphics juce::juce_gui_basics
        juce::juce_recommended_config_flags)
endif()
