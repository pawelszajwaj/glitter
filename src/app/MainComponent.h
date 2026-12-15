#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "app/AppOptions.h"
#include "audio/AudioEngine.h" // Lane A
#include "core/NoteEventQueue.h"
#include "core/NoteSource.h"
#include "render/Renderer.h"

namespace glitter
{
// Root component of the main window: owns the note queue, the active note source and the
// OpenGL renderer that draws into this component.
class MainComponent final : public juce::Component,
                            private juce::Timer
{
public:
    explicit MainComponent (const AppOptions& options);
    ~MainComponent() override;

private:
    void timerCallback() override;

    NoteEventQueue noteQueue;      // -> renderer (GL thread is the consumer)
    NoteFanout noteFanout;         // what the note source pushes into; feeds noteQueue (+ audio, A-002)
    render::Renderer renderer { noteQueue };
    audio::AudioEngine audioEngine;           // Lane A: host mode (device + plugin), a note sink
    std::unique_ptr<NoteSource> noteSource;   // demo for now; MIDI input in C-001

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace glitter
