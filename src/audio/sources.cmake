# Lane A — audio device + VST3 hosting. Owned by the Lane A worker.
set(GLITTER_AUDIO_SOURCES
    src/audio/AudioEngine.cpp
    src/audio/AudioSettings.cpp
    src/audio/AudioSettingsComponent.cpp
    src/audio/NoteMidi.cpp
    src/audio/PluginEditorWindow.cpp
    src/audio/PluginPlayer.cpp)

# Logic-only tests (juce_core / juce_audio_basics): settings file, NoteEvent -> MIDI, flags.
set(GLITTER_AUDIO_TEST_SOURCES
    src/audio/AudioSettings.cpp
    src/audio/NoteMidi.cpp
    tests/AudioLaneTests.cpp)
