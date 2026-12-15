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

# Logic-only tests (juce_core / juce_audio_basics): settings file, NoteEvent -> MIDI, flags,
# stream-copy ring buffer and drift handling.
set(GLITTER_AUDIO_TEST_SOURCES
    src/audio/AudioSettings.cpp
    src/audio/NoteMidi.cpp
    src/audio/StreamCopyBuffer.cpp
    src/audio/StreamCopyReader.cpp
    tests/AudioLaneTests.cpp
    tests/StreamCopyTests.cpp)
