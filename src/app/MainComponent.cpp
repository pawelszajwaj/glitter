#include "MainComponent.h"

namespace glitter
{
MainComponent::MainComponent()
{
    setSize (1280, 720);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0d12));

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::FontOptions (28.0f));
    g.drawText ("Glitter", getLocalBounds(), juce::Justification::centred);
}

void MainComponent::resized()
{
}
} // namespace glitter
