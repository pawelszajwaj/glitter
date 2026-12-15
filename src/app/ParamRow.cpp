#include "ParamRow.h"

#include "app/ColourWheel.h"
#include "render/JsonValues.h"

namespace glitter
{
namespace
{
juce::Colour toColour (render::Rgba c)
{
    return juce::Colour::fromFloatRGBA (c.r, c.g, c.b, c.a);
}

render::Rgba toRgba (juce::Colour c)
{
    return { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue(), c.getFloatAlpha() };
}
} // namespace

ParamRow::ParamRow (const render::ParamSpec& s, const juce::String& id)
    : spec (s)
{
    setComponentID (id);

    label.setText (spec.label.isNotEmpty() ? spec.label : spec.name, juce::dontSendNotification);
    label.setFont (juce::FontOptions (14.0f));
    label.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (label);

    using T = render::ParamType;

    switch (spec.type)
    {
        case T::number:
        {
            const auto range = spec.maxValue - spec.minValue;
            const auto step = range >= 200.0f ? 1.0 : range >= 20.0f ? 0.1 : 0.01;
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
            slider.setRange (spec.minValue, spec.maxValue, step);
            slider.setDoubleClickReturnValue (true, spec.defaultValue);
            slider.setTitle (label.getText());
            slider.onValueChange = [this] { notify(); };
            addAndMakeVisible (slider);
            break;
        }

        case T::toggle:
            toggle.setTitle (label.getText());
            toggle.onClick = [this] { notify(); };
            addAndMakeVisible (toggle);
            break;

        case T::choice:
            choice.setTitle (label.getText());
            choice.addItemList (spec.choices, 1);
            choice.onChange = [this] { notify(); };
            addAndMakeVisible (choice);
            break;

        case T::colour:
            swatch.setTitle (label.getText());
            swatch.onChange = [this] (juce::Colour) { notify(); };
            addAndMakeVisible (swatch);
            break;

        case T::file:
            fileEditor.setTitle (label.getText());
            fileEditor.setTextToShowWhenEmpty ("none", juce::Colours::grey);
            fileEditor.onReturnKey = [this] { notify(); };
            fileEditor.onFocusLost = [this] { notify(); };
            browseButton.onClick = [this] { browse(); };
            clearButton.onClick = [this] { fileEditor.setText ({}, false); notify(); };
            addAndMakeVisible (fileEditor);
            addAndMakeVisible (browseButton);
            addAndMakeVisible (clearButton);
            break;
    }

    setSize (400, rowHeight);
}

void ParamRow::resized()
{
    auto r = getLocalBounds().reduced (0, 2);
    label.setBounds (r.removeFromLeft (juce::jmin (190, r.getWidth() / 2)));
    r.removeFromLeft (6);

    using T = render::ParamType;

    switch (spec.type)
    {
        case T::number: slider.setBounds (r); break;
        case T::toggle: toggle.setBounds (r.removeFromLeft (30)); break;
        case T::choice: choice.setBounds (r.removeFromLeft (juce::jmin (r.getWidth(), 200))); break;
        case T::colour: swatch.setBounds (r.removeFromLeft (juce::jmin (r.getWidth(), 150))); break;
        case T::file:
            clearButton.setBounds (r.removeFromRight (50));
            r.removeFromRight (4);
            browseButton.setBounds (r.removeFromRight (74));
            r.removeFromRight (4);
            fileEditor.setBounds (r);
            break;
    }
}

void ParamRow::setValue (const juce::var& v, juce::NotificationType n)
{
    using T = render::ParamType;

    switch (spec.type)
    {
        case T::number:
            slider.setValue (render::json::toFloat (v, spec.defaultValue, spec.minValue, spec.maxValue), n);
            break;

        case T::toggle:
            toggle.setToggleState (render::json::toBool (v, spec.defaultValue != 0.0f), n);
            break;

        case T::choice:
        {
            auto index = v.isString() ? spec.choices.indexOf (v.toString(), true) : (int) spec.defaultValue;

            if (index < 0)
                index = (int) spec.defaultValue;

            choice.setSelectedItemIndex (index, n);
            break;
        }

        case T::colour:
        {
            auto c = spec.defaultColour;
            render::json::toColour (v, c);
            swatch.setColour (toColour (c), n);
            break;
        }

        case T::file:
            fileEditor.setText (v.toString(), false);

            if (n != juce::dontSendNotification)
                notify();

            break;
    }
}

juce::var ParamRow::getValue() const
{
    using T = render::ParamType;

    switch (spec.type)
    {
        case T::number: return render::json::fromFloat ((float) slider.getValue());
        case T::toggle: return toggle.getToggleState();
        case T::choice: return spec.choices[juce::jmax (0, choice.getSelectedItemIndex())];
        case T::colour: return render::json::fromColour (toRgba (swatch.getColour()));
        case T::file:   return fileEditor.getText().trim().unquoted();
    }

    return {};
}

bool ParamRow::setFromText (const juce::String& text)
{
    const auto t = text.trim();
    using T = render::ParamType;

    switch (spec.type)
    {
        case T::number:
            if (! t.containsOnly ("0123456789.-+eE") || t.isEmpty())
                return false;

            setValue (t.getDoubleValue(), juce::sendNotificationSync);
            return true;

        case T::toggle:
        {
            const bool on = t.equalsIgnoreCase ("on") || t.equalsIgnoreCase ("true") || t == "1";
            const bool off = t.equalsIgnoreCase ("off") || t.equalsIgnoreCase ("false") || t == "0";

            if (! on && ! off)
                return false;

            setValue (on, juce::sendNotificationSync);
            return true;
        }

        case T::choice:
            if (! spec.choices.contains (t, true))
                return false;

            setValue (t, juce::sendNotificationSync);
            return true;

        case T::colour:
        {
            juce::Colour c;

            if (! ColourWheel::parseHex (t, c))
                return false;

            swatch.setColour (c, juce::sendNotificationSync);
            return true;
        }

        case T::file:
            setValue (t.unquoted(), juce::sendNotificationSync);
            return true;
    }

    return false;
}

void ParamRow::notify()
{
    if (onChange)
        onChange (getValue());
}

void ParamRow::browse()
{
    const auto current = juce::File::isAbsolutePath (fileEditor.getText().trim()) ? juce::File (fileEditor.getText().trim())
                                                                                  : juce::File();
    chooser = std::make_unique<juce::FileChooser> ("Choose " + label.getText().toLowerCase(),
                                                   current.existsAsFile() ? current : juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                   spec.fileFilter.isNotEmpty() ? spec.fileFilter : "*");

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safeThis = SafePointer<ParamRow> (this)] (const juce::FileChooser& fc)
    {
        if (safeThis == nullptr || fc.getResult() == juce::File())
            return;

        safeThis->fileEditor.setText (fc.getResult().getFullPathName(), false);
        safeThis->notify();
    });
}
} // namespace glitter
