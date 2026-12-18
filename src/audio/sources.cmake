# Lane A — audio device + VST3 hosting. Owned by the Lane A worker.
set(GLITTER_AUDIO_SOURCES
    src/audio/AudioEngine.cpp
    src/audio/AudioSettings.cpp
    src/audio/AudioSettingsComponent.cpp
    src/audio/NoteMidi.cpp
    src/audio/PluginEditorWindow.cpp
    src/audio/PluginPlayer.cpp
    src/audio/StreamCopyBuffer.cpp
    src/audio/StreamCopyOutput.cpp
    src/audio/StreamCopyReader.cpp)

if(WIN32)
    # SQ8L through the 32-bit helper (A-007); the helper itself is src/bridge/CMakeLists.txt.
    list(APPEND GLITTER_AUDIO_SOURCES
        src/audio/BridgeProcess.cpp
        src/audio/Sq8lFormat.cpp
        src/audio/Sq8lPlugin.cpp
        src/bridge/BridgeStreamClient.cpp)
endif()

# Logic-only tests (juce_core / juce_audio_basics): settings file, NoteEvent -> MIDI, flags,
# stream-copy ring buffer and drift handling, the helper's shared-memory stream.
set(GLITTER_AUDIO_TEST_SOURCES
    src/audio/AudioSettings.cpp
    src/audio/NoteMidi.cpp
    src/audio/StreamCopyBuffer.cpp
    src/audio/StreamCopyReader.cpp
    src/bridge/BridgeStreamClient.cpp
    src/bridge/BridgeStreamServer.cpp
    tests/AudioLaneTests.cpp
    tests/BridgeStreamTests.cpp
    tests/StreamCopyTests.cpp)
