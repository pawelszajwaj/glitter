#include "MainComponent.h"

#include "core/DemoNoteSource.h"
#include "midi/MidiInputSource.h"

namespace glitter
{
MainComponent::MainComponent (const AppOptions& options)
{
    setOpaque (true);
    setSize (1280, 720);

    renderer.attachTo (*this);

    noteFanout.add (noteQueue);

    if (options.demo)
        noteSource = std::make_unique<DemoNoteSource>();
    else
        noteSource = std::make_unique<midi::MidiInputSource>();

    noteSource->start (noteFanout);

   #if JUCE_DEBUG
    startTimer (500); // FPS readout in the window title (Debug only; C-003 adds a real one)
   #endif
}

MainComponent::~MainComponent()
{
    stopTimer();

    if (noteSource != nullptr)
        noteSource->stop();

    renderer.detach();
}

void MainComponent::timerCallback()
{
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->setName ("Glitter  [" + juce::String (renderer.getFramesPerSecond(), 1) + " fps]");
}
} // namespace glitter
