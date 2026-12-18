cmake_minimum_required(VERSION 3.25)

project(Glitter VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- JUCE --------------------------------------------------------------------
# JUCE is not committed. Point GLITTER_JUCE_DIR at a local checkout (default:
# external/JUCE). Worktrees pass -DGLITTER_JUCE_DIR=<main checkout>/external/JUCE.
set(GLITTER_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE" CACHE PATH "Path to JUCE")

if(NOT EXISTS "${GLITTER_JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "JUCE not found at '${GLITTER_JUCE_DIR}'.\n"
        "Clone it: git clone --depth 1 --branch 9.0.7 "
        "https://github.com/juce-framework/JUCE.git external/JUCE\n"
        "or pass -DGLITTER_JUCE_DIR=<path>.")
endif()

add_subdirectory("${GLITTER_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

# ---- Sources -----------------------------------------------------------------
# src/core depends on juce_core only, so the test executable can compile it too.
set(GLITTER_CORE_SOURCES
    src/core/DemoNoteSource.cpp
    src/core/KeyboardState.cpp
    src/core/NoteEventQueue.cpp)

# Each lane lists its own files in its own folder, so parallel workers never edit the same
# list. Each file sets GLITTER_<LANE>_SOURCES (paths relative to the repo root) and,
# optionally, GLITTER_<LANE>_TEST_SOURCES for tests/ files that test that lane.
include(src/audio/sources.cmake)    # Lane A
include(src/render/sources.cmake)   # Lane B
include(src/midi/sources.cmake)     # Lane C
include(src/app/sources.cmake)      # Lane C

# ---- App ---------------------------------------------------------------------
juce_add_gui_app(Glitter
    PRODUCT_NAME "Glitter"
    COMPANY_NAME "Glitter")

target_sources(Glitter PRIVATE
    ${GLITTER_CORE_SOURCES}
    ${GLITTER_AUDIO_SOURCES}
    ${GLITTER_RENDER_SOURCES}
    ${GLITTER_MIDI_SOURCES}
    ${GLITTER_APP_SOURCES}
    src/Main.cpp)

target_include_directories(Glitter PRIVATE src)

target_compile_definitions(Glitter PRIVATE
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Glitter,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Glitter,JUCE_VERSION>"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=0)

if(WIN32)
    # JUCE 9 ships the ASIO interface headers; no Steinberg SDK needed.
    target_compile_definitions(Glitter PRIVATE JUCE_ASIO=1 JUCE_WASAPI=1)
else()
    target_compile_definitions(Glitter PRIVATE JUCE_JACK=1 JUCE_ALSA=1)
endif()

target_link_libraries(Glitter
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_devices
        juce::juce_opengl
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- 32-bit helper for SQ8L (A-007, Windows only) -----------------------------
# One build tree has one architecture, so the x86 helper is a project of its own, built along
# with Glitter and put beside Glitter.exe. Without it Glitter works; only SQ8L can't load.
if(WIN32 AND CMAKE_GENERATOR MATCHES "Visual Studio")
    include(ExternalProject)

    ExternalProject_Add(GlitterBridge32
        SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/bridge"
        PREFIX "${CMAKE_BINARY_DIR}/bridge32"
        BINARY_DIR "${CMAKE_BINARY_DIR}/bridge32/build"
        CMAKE_GENERATOR "${CMAKE_GENERATOR}"
        CMAKE_GENERATOR_PLATFORM Win32
        CMAKE_GENERATOR_INSTANCE "${CMAKE_GENERATOR_INSTANCE}"
        BUILD_ALWAYS TRUE
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config $<CONFIG>
        INSTALL_COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Glitter>"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "<BINARY_DIR>/$<CONFIG>/GlitterBridge32.exe" "$<TARGET_FILE_DIR:Glitter>")

    add_dependencies(Glitter GlitterBridge32)
elseif(WIN32)
    message(WARNING "The 32-bit helper for SQ8L is built with the Visual Studio generator only; skipping it")
endif()

# ---- Tests -------------------------------------------------------------------
# GlitterTests runs every juce::UnitTest in tests/. Run it directly, or from the build
# dir with `ctest -C Debug`.
enable_testing()

juce_add_console_app(GlitterTests
    PRODUCT_NAME "GlitterTests")

target_sources(GlitterTests PRIVATE
    ${GLITTER_CORE_SOURCES}
    tests/TestMain.cpp
    tests/NoteEventQueueTests.cpp
    tests/KeyboardStateTests.cpp
    tests/DemoNoteSourceTests.cpp
    tests/NoteFanoutTests.cpp
    # Lane tests: logic only (juce_core / juce_events / juce_audio_basics), no GL, no devices.
    ${GLITTER_AUDIO_TEST_SOURCES}
    ${GLITTER_RENDER_TEST_SOURCES}
    ${GLITTER_MIDI_TEST_SOURCES}
    ${GLITTER_APP_TEST_SOURCES})

target_include_directories(GlitterTests PRIVATE src)

target_compile_definitions(GlitterTests PRIVATE
    JUCE_USE_CURL=0)

target_link_libraries(GlitterTests
    PRIVATE
        juce::juce_core
        juce::juce_events
        juce::juce_audio_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

add_test(NAME GlitterTests COMMAND GlitterTests)
