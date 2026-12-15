# Lane C — MIDI input. Owned by the Lane C worker.
set(GLITTER_MIDI_SOURCES
    src/midi/MidiDevicePicker.cpp
    src/midi/MidiInputSource.cpp
    src/midi/MidiNoteConverter.cpp
    src/midi/MidiThru.cpp)

# Logic only (juce_core / juce_audio_basics): no devices in the test executable.
set(GLITTER_MIDI_TEST_SOURCES
    src/midi/MidiDevicePicker.cpp
    src/midi/MidiNoteConverter.cpp
    tests/MidiDevicePickerTests.cpp
    tests/MidiNoteConverterTests.cpp)
