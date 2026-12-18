#include "SettingsComponent.h"

#include "app/MainComponent.h"
#include "app/SetupShortcuts.h"
#include "midi/MidiInputSource.h"
#include "midi/MidiThru.h"

namespace glitter
{
namespace
{
constexpr int margin = 16, rowHeight = 28, rowGap = 8, labelWidth = 120, headingHeight = 26, sectionGap = 18;

const juce::Colour backgroundColour { 0xff14171f };
const juce::Colour sectionColour { 0xff1b1f29 };
const juce::Colour headingColour { 0xffe6ecf5 };
const juce::Colour dimTextColour { 0xff8d97a8 };

void styleNote (juce::Label& label)
{
    label.setColour (juce::Label::textColourId, dimTextColour);
    label.setFont (juce::FontOptions (13.0f));
    label.setJustificationType (juce::Justification::topLeft);
    label.setMinimumHorizontalScale (1.0f);
}
} // namespace

SettingsComponent::SettingsComponent (MainComponent& o,
                                      std::unique_ptr<juce::Component> audio,
                                      std::unique_ptr<juce::Component> visuals)
    : owner (o), audioContent (std::move (audio)), visualsContent (std::move (visuals))
{
    const std::pair<Section*, const char*> sections[] = {
        { &midiSection, "MIDI input" }, { &audioSection, "Audio" },
        { &visualsSection, "Visuals" }, { &displaySection, "Display" }
    };

    for (auto [section, name] : sections)
    {
        section->heading.setText (name, juce::dontSendNotification);
        section->heading.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        section->heading.setColour (juce::Label::textColourId, headingColour);
        addAndMakeVisible (section->heading);
    }

    // MIDI
    addAndMakeVisible (midiInputLabel);
    addAndMakeVisible (midiInputBox);
    midiInputBox.setTitle ("MIDI input device");
    midiInputBox.onChange = [this] { midiInputChosen(); };
    styleNote (midiStatus);
    addAndMakeVisible (midiStatus);

    addAndMakeVisible (thruToggle);
    thruToggle.onClick = [this] { thruChanged(); };
    addAndMakeVisible (thruOutputBox);
    thruOutputBox.setTitle ("MIDI thru output");
    thruOutputBox.setTextWhenNothingSelected ("Choose an output port");
    thruOutputBox.onChange = [this] { thruChanged(); };
    styleNote (thruStatus);
    addAndMakeVisible (thruStatus);

    // Audio / Visuals
    audioPlaceholder.setText ("Audio device (ASIO / WASAPI) and the instrument plugin are set here "
                              "once the audio engine is in (Lane A).", juce::dontSendNotification);
    visualsPlaceholder.setText ("Theme, colours and VSync are set here once the renderer exposes "
                                "its settings (Lane B).", juce::dontSendNotification);

    for (auto [content, placeholder] : { std::pair { audioContent.get(), &audioPlaceholder },
                                         std::pair { visualsContent.get(), &visualsPlaceholder } })
    {
        if (content != nullptr)
            addAndMakeVisible (content);
        else
        {
            styleNote (*placeholder);
            addAndMakeVisible (*placeholder);
        }
    }

    // Display
    addAndMakeVisible (keyRangeLabel);
    addAndMakeVisible (keyRangeBox);
    keyRangeBox.setTitle ("Key range");

    for (auto keys : KeyRange::supportedNumKeys)
        keyRangeBox.addItem (KeyRange::fromNumKeys (keys).getDescription(), keys);

    keyRangeBox.onChange = [this] { owner.setKeyRange (KeyRange::fromNumKeys (keyRangeBox.getSelectedId())); };

    addAndMakeVisible (fullscreenToggle);
    fullscreenToggle.onClick = [this] { owner.setFullscreen (fullscreenToggle.getToggleState()); };
    addAndMakeVisible (fpsToggle);
    fpsToggle.onClick = [this] { owner.setShowFps (fpsToggle.getToggleState()); };

    styleNote (keyRangeNote);
    keyRangeNote.setText ("The keyboard and notes are redrawn for the chosen range.", juce::dontSendNotification);
    addAndMakeVisible (keyRangeNote);

    styleNote (shortcuts);
    shortcuts.setText ("Shortcuts: F11 fullscreen; Esc leaves fullscreen; F3 FPS; Ctrl+Comma settings; "
                       + juce::String (SetupShortcuts::next().text) + " / " + SetupShortcuts::previous().text   // V-020
                       + " next / previous setup in the group; " + SetupShortcuts::nextGroup().text
                       + " next group; F5 reload setups. "
                       "Right-click the view for a menu.", juce::dontSendNotification);
    addAndMakeVisible (shortcuts);

    styleNote (fileLocation);
    fileLocation.setText ("Saved to " + owner.getSettings().getFileLocation().getFullPathName(),
                          juce::dontSendNotification);
    addAndMakeVisible (fileLocation);

    refreshMidi();
    refreshThru();
    refreshDisplay();
    setSize (560, 10);
    setSize (560, getIdealHeight());
    startTimer (1000);
}

SettingsComponent::~SettingsComponent()
{
    stopTimer();
}

//==============================================================================
void SettingsComponent::timerCallback()
{
    refreshMidi();
    refreshThru();
    refreshDisplay();
}

void SettingsComponent::refreshMidi()
{
    const auto devices = midi::MidiInputSource::getAvailableDevices();
    const auto chosen = owner.getChosenMidiInput();
    const auto chosenIndex = midi::MidiDevicePicker::findPreferred (devices, chosen.identifier, chosen.name);
    const auto isAuto = chosen.identifier.isEmpty() && chosen.name.isEmpty();
    const auto missing = (! isAuto && chosenIndex < 0) ? chosen : midi::MidiDeviceEntry {};

    if (devices != listedInputs || ! (missing == missingChoice) || midiInputBox.getNumItems() == 0)
    {
        listedInputs = devices;
        missingChoice = missing;

        midiInputBox.clear (juce::dontSendNotification);
        midiInputBox.addItem ("Auto (first device that is not virtual)", autoItemId);

        if (missingChoice.name.isNotEmpty() || missingChoice.identifier.isNotEmpty())
            midiInputBox.addItem (missingChoice.name + " (not connected)", missingItemId);

        for (int i = 0; i < listedInputs.size(); ++i)
            midiInputBox.addItem (listedInputs.getReference (i).name, firstDeviceId + i);
    }

    const auto selectedId = isAuto ? autoItemId : (chosenIndex >= 0 ? firstDeviceId + chosenIndex : missingItemId);
    midiInputBox.setSelectedId (selectedId, juce::dontSendNotification);

    juce::String status;

    if (owner.isDemoMode())
        status = "Demo mode (--demo): MIDI input is off; the choice is saved for next time.";
    else if (auto* input = owner.getMidiInput(); input != nullptr && input->isConnected())
        status = "Connected: " + input->getCurrentDevice().name
               + "   (" + juce::String (input->getNumMessagesReceived()) + " messages received)";
    else if (listedInputs.isEmpty())
        status = "No MIDI input found. Plug in the piano; it is picked up automatically.";
    else
        status = "Waiting for the device. It is opened automatically when it appears.";

    midiStatus.setText (status, juce::dontSendNotification);
}

void SettingsComponent::midiInputChosen()
{
    const auto id = midiInputBox.getSelectedId();

    if (id == autoItemId)
        owner.setMidiInputDevice ({});
    else if (id >= firstDeviceId && id - firstDeviceId < listedInputs.size())
        owner.setMidiInputDevice (listedInputs.getReference (id - firstDeviceId));
    // missingItemId: keep the current (absent) choice

    refreshMidi();
}

void SettingsComponent::refreshThru()
{
    auto& settings = owner.getSettings();
    const midi::MidiDeviceEntry chosen { settings.getMidiThruName(), settings.getMidiThruIdentifier() };
    const auto outputs = midi::MidiThru::getAvailableOutputs();
    const auto chosenIndex = midi::MidiDevicePicker::findPreferred (outputs, chosen.identifier, chosen.name);
    const auto hasChoice = chosen.identifier.isNotEmpty() || chosen.name.isNotEmpty();
    const auto missing = (hasChoice && chosenIndex < 0) ? chosen : midi::MidiDeviceEntry {};

    if (outputs != listedOutputs || ! (missing == missingThru) || thruOutputBox.getNumItems() == 0)
    {
        listedOutputs = outputs;
        missingThru = missing;
        thruOutputBox.clear (juce::dontSendNotification);

        if (missingThru.name.isNotEmpty() || missingThru.identifier.isNotEmpty())
            thruOutputBox.addItem (missingThru.name + " (not connected)", missingItemId);

        for (int i = 0; i < listedOutputs.size(); ++i)
            thruOutputBox.addItem (listedOutputs.getReference (i).name, firstDeviceId + i);
    }

    thruOutputBox.setSelectedId (! hasChoice ? 0 : (chosenIndex >= 0 ? firstDeviceId + chosenIndex : missingItemId),
                                 juce::dontSendNotification);
    thruToggle.setToggleState (settings.getMidiThruEnabled(), juce::dontSendNotification);

    auto& thru = owner.getMidiThru();
    juce::String status;

    if (! settings.getMidiThruEnabled())
        status = "Off. Forwards the piano to another port, e.g. a virtual port for an app that "
                 "can't share the piano.";
    else if (owner.isDemoMode())
        status = "Demo mode: thru is off (it forwards real MIDI input only).";
    else if (! hasChoice)
        status = "Choose an output port.";
    else if (thru.isOpen())
        status = "Sending to " + thru.getOpenOutput().name
               + "   (" + juce::String (thru.getNumForwarded()) + " messages forwarded)";
    else
        status = "Waiting for the output port to appear.";

    thruStatus.setText (status, juce::dontSendNotification);
}

void SettingsComponent::thruChanged()
{
    const auto id = thruOutputBox.getSelectedId();
    auto& settings = owner.getSettings();
    midi::MidiDeviceEntry output { settings.getMidiThruName(), settings.getMidiThruIdentifier() };

    if (id >= firstDeviceId && id - firstDeviceId < listedOutputs.size())
        output = listedOutputs.getReference (id - firstDeviceId);

    owner.setMidiThru (thruToggle.getToggleState(), output);
    refreshThru();
}

void SettingsComponent::refreshDisplay()
{
    keyRangeBox.setSelectedId (owner.getKeyRange().numKeys, juce::dontSendNotification);
    fullscreenToggle.setToggleState (owner.isFullscreen(), juce::dontSendNotification);
    fpsToggle.setToggleState (owner.isShowingFps(), juce::dontSendNotification);
}

//==============================================================================
int SettingsComponent::getIdealHeight()
{
    return layout (getWidth(), false);
}

void SettingsComponent::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);
    g.setColour (sectionColour);

    for (auto* section : { &midiSection, &audioSection, &visualsSection, &displaySection })
        g.fillRoundedRectangle (section->area.toFloat(), 6.0f);
}

void SettingsComponent::resized()
{
    layout (getWidth(), true);
}

int SettingsComponent::layout (int width, bool apply)
{
    int y = margin;
    const auto inner = width - 2 * margin;

    auto place = [apply] (juce::Component& c, juce::Rectangle<int> r)
    {
        if (apply)
            c.setBounds (r);
    };

    auto beginSection = [&] (Section& s)
    {
        s.area = { margin, y, inner, 0 };
        y += 8;
        place (s.heading, { margin + 8, y, inner - 16, headingHeight });
        y += headingHeight + 4;
    };

    auto endSection = [&] (Section& s)
    {
        y += 6;
        s.area.setBottom (y);
        y += sectionGap;
    };

    const auto contentX = margin + 12, contentW = inner - 24;

    auto row = [&] (juce::Label& label, juce::Component& control)
    {
        place (label, { contentX, y, labelWidth, rowHeight });
        place (control, { contentX + labelWidth, y, contentW - labelWidth, rowHeight });
        y += rowHeight + rowGap;
    };

    auto full = [&] (juce::Component& c, int h)
    {
        place (c, { contentX, y, contentW, h });
        y += h + rowGap;
    };

    beginSection (midiSection);
    row (midiInputLabel, midiInputBox);
    full (midiStatus, 36);
    {
        place (thruToggle, { contentX, y, labelWidth, rowHeight });
        place (thruOutputBox, { contentX + labelWidth, y, contentW - labelWidth, rowHeight });
        y += rowHeight + rowGap;
    }
    full (thruStatus, 36);
    endSection (midiSection);

    beginSection (audioSection);
    full (audioContent != nullptr ? *audioContent : static_cast<juce::Component&> (audioPlaceholder),
          audioContent != nullptr ? audioContent->getHeight() : 36);
    endSection (audioSection);

    beginSection (visualsSection);
    full (visualsContent != nullptr ? *visualsContent : static_cast<juce::Component&> (visualsPlaceholder),
          visualsContent != nullptr ? visualsContent->getHeight() : 36);
    endSection (visualsSection);

    beginSection (displaySection);
    row (keyRangeLabel, keyRangeBox);
    full (keyRangeNote, 36);
    full (fullscreenToggle, rowHeight);
    full (fpsToggle, rowHeight);
    endSection (displaySection);

    full (shortcuts, 50);
    full (fileLocation, 36);

    return y + margin - rowGap;
}
} // namespace glitter
