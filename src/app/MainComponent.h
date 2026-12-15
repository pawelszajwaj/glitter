#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "app/AppOptions.h"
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
    std::unique_ptr<NoteSource> noteSource;   // MIDI input, or DemoNoteSource with --demo

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace glitter
