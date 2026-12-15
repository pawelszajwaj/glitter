#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "app/AppOptions.h"
#include "core/NoteEventQueue.h"
#include "core/NoteSource.h"

namespace glitter
{
// Root component of the main window: owns the note queue and the active note source.
class MainComponent final : public juce::Component
{
public:
    explicit MainComponent (const AppOptions& options);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    NoteEventQueue noteQueue;
    std::unique_ptr<NoteSource> noteSource;   // demo for now; MIDI input in C-001

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace glitter
