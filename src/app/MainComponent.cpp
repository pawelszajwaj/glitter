#include "MainComponent.h"

#include "core/DemoNoteSource.h"

namespace glitter
{
MainComponent::MainComponent (const AppOptions& options)
{
    setOpaque (true);
    setSize (1280, 720);

    renderer.attachTo (*this);

    noteFanout.add (noteQueue);
    noteFanout.add (audioEngine); // Lane A: before any note source starts
    audioEngine.start (audio::AudioOptions::fromCommandLine (juce::JUCEApplication::getCommandLineParameterArray())); // Lane A

    if (options.demo)
    {
        noteSource = std::make_unique<DemoNoteSource>();
        noteSource->start (noteFanout);
    }

   #if JUCE_DEBUG
    startTimer (500); // FPS readout in the window title (Debug only; C-003 adds a real one)
   #endif
}

MainComponent::~MainComponent()
{
    stopTimer();

    if (noteSource != nullptr)
        noteSource->stop();

    audioEngine.shutdown(); // Lane A

    renderer.detach();
}

void MainComponent::timerCallback()
{
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->setName ("Glitter  [" + juce::String (renderer.getFramesPerSecond(), 1) + " fps]");
}
} // namespace glitter
