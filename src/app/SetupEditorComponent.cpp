#include "SetupEditorComponent.h"

#include "app/ColourWheel.h"
#include "app/MainComponent.h"
#include "render/JsonValues.h"
#include "render/LayerRegistry.h"

namespace glitter
{
namespace
{
using render::ParamSpec;
using render::Rgba;
using render::Theme;

const juce::Colour backgroundColour { 0xff14171f };
const juce::Colour bandColour { 0xff1f2430 };
const juce::Colour headingColour { 0xffe6ecf5 };
const juce::Colour dimTextColour { 0xff8d97a8 };
const juce::Colour errorColour { 0xffff8080 };

constexpr const char* keyboardType = "keyboard";
constexpr int margin = 12, headingHeight = 30, headerHeight = 30;

struct ThemeColour
{
    const char* key;
    const char* label;
    Rgba Theme::* member;
};

const ThemeColour themeColours[] = {
    { "leftHand", "Left hand (hands colouring)", &Theme::leftHand },
    { "rightHand", "Right hand (hands colouring)", &Theme::rightHand },
    { "sustained", "Pedal-held notes (lines)", &Theme::sustained },
    { "hot", "White-hot (trail cores, new sparks)", &Theme::hot },
    { "backgroundTop", "Background top", &Theme::backgroundTop },
    { "backgroundBottom", "Background bottom", &Theme::backgroundBottom },
    { "whiteKeyTop", "White keys, top", &Theme::whiteKeyTop },
    { "whiteKeyBottom", "White keys, bottom", &Theme::whiteKeyBottom },
    { "blackKeyTop", "Black keys, top", &Theme::blackKeyTop },
    { "blackKeyBottom", "Black keys, bottom", &Theme::blackKeyBottom },
    { "keyBed", "Key bed", &Theme::keyBed },
    { "rail", "Rail above the keys", &Theme::rail },
};

// Every colouring mode, by its JSON name (V-009: all of them, drift included).
juce::StringArray getColouringNames()
{
    juce::StringArray names;

    for (auto c : Theme::allColourings)
        names.add (Theme::getColouringName (c));

    return names;
}

/** A section title. */
std::unique_ptr<juce::Label> makeHeading (const juce::String& text)
{
    auto l = std::make_unique<juce::Label> (juce::String(), text);
    l->setFont (juce::FontOptions (16.0f, juce::Font::bold));
    l->setColour (juce::Label::textColourId, headingColour);
    l->setSize (100, headingHeight);
    return l;
}

std::unique_ptr<juce::Label> makeNote (const juce::String& text, int height)
{
    auto l = std::make_unique<juce::Label> (juce::String(), text);
    l->setFont (juce::FontOptions (13.0f));
    l->setColour (juce::Label::textColourId, dimTextColour);
    l->setJustificationType (juce::Justification::topLeft);
    l->setSize (100, height);
    return l;
}

/** The header of one layer: on/off with its name, above-keyboard, move, remove. */
struct LayerHeader final : public juce::Component
{
    LayerHeader (const juce::String& name, bool known)
    {
        enabled.setButtonText (name + (known ? "" : "  (unknown type, kept as it is)"));
        enabled.setTitle ("Layer on: " + name);
        overlay.setTitle ("Draw above the keyboard: " + name);
        overlay.setTooltip ("Drawn sharp on top of the keyboard, without glow");

        for (auto* c : std::initializer_list<juce::Component*> { &enabled, &overlay, &up, &down, &remove })
            addAndMakeVisible (c);

        up.setTooltip ("Move back (drawn earlier)");
        down.setTooltip ("Move forward (drawn later)");
        remove.setTooltip ("Remove this layer");
        setSize (400, headerHeight);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (bandColour);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 3);
        remove.setBounds (r.removeFromRight (28));
        r.removeFromRight (4);
        down.setBounds (r.removeFromRight (28));
        r.removeFromRight (2);
        up.setBounds (r.removeFromRight (28));
        r.removeFromRight (8);
        overlay.setBounds (r.removeFromRight (110));
        enabled.setBounds (r);
    }

    juce::ToggleButton enabled, overlay { "Above keys" };
    juce::TextButton up { juce::String::fromUTF8 ("\xe2\x96\xb2") }, down { juce::String::fromUTF8 ("\xe2\x96\xbc") },
                     remove { juce::String::fromUTF8 ("\xe2\x9c\x95") };
};

juce::var colourVar (Rgba c)
{
    return render::json::fromColour (c);
}

Rgba toRgba (const juce::var& v, Rgba fallback)
{
    render::json::toColour (v, fallback);
    return fallback;
}

bool isOn (const juce::String& text)
{
    return text.equalsIgnoreCase ("on") || text.equalsIgnoreCase ("true") || text == "1";
}
} // namespace

//==============================================================================
struct SetupEditorComponent::Body final : public juce::Component
{
    struct Item
    {
        std::unique_ptr<juce::Component> component;
        int gapBefore;
        int indent;
    };

    std::vector<Item> items;

    template <typename C>
    C& add (std::unique_ptr<C> c, int gapBefore = 2, int indent = 0)
    {
        auto& ref = *c;
        addAndMakeVisible (ref);
        items.push_back ({ std::move (c), gapBefore, indent });
        return ref;
    }

    int layout (int width, bool apply)
    {
        int y = margin;

        for (auto& item : items)
        {
            y += item.gapBefore;
            const auto h = item.component->getHeight();

            if (apply)
                item.component->setBounds (margin + item.indent, y, width - 2 * margin - item.indent, h);

            y += h;
        }

        return y + margin;
    }

    void resized() override   { layout (getWidth(), true); }
};

//==============================================================================
SetupEditorComponent::SetupEditorComponent (MainComponent& o)
    : owner (o), body (std::make_unique<Body>())
{
    setupLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    addAndMakeVisible (setupLabel);

    setupBox.setTitle ("Setup to edit");
    setupBox.onChange = [this]
    {
        const auto i = setupBox.getSelectedItemIndex();

        if (juce::isPositiveAndBelow (i, listedNames.size()) && listedNames[i] != loadedName)
            chooseSetup (listedNames[i]);
    };
    addAndMakeVisible (setupBox);

    duplicateButton.setTooltip ("Save a copy of this setup (with your changes) under a new name");
    saveButton.setTooltip ("Save your changes; a built-in setup is saved as a new setup of yours");
    renameButton.setTooltip ("Rename this setup (your own setups only)");
    deleteButton.setTooltip ("Delete this setup (your own setups only)");
    revertButton.setTooltip ("Drop your changes since the last save");

    duplicateButton.onClick = [this] { duplicateClicked(); };
    saveButton.onClick = [this] { saveClicked(); };
    renameButton.onClick = [this] { renameClicked(); };
    deleteButton.onClick = [this] { deleteClicked(); };
    revertButton.onClick = [this] { revertClicked(); };

    for (auto* b : { &duplicateButton, &saveButton, &renameButton, &deleteButton, &revertButton })
        addAndMakeVisible (b);

    status.setFont (juce::FontOptions (13.0f));
    status.setColour (juce::Label::textColourId, dimTextColour);
    addAndMakeVisible (status);

    viewport.setViewedComponent (body.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    setSize (580, 780);
    load (owner.getSetupName());
    startTimerHz (30);
}

SetupEditorComponent::~SetupEditorComponent()
{
    stopTimer();
    viewport.setViewedComponent (nullptr, false);
}

void SetupEditorComponent::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);
    g.setColour (bandColour);
    g.fillRect (getLocalBounds().removeFromTop (viewport.getY()));
}

void SetupEditorComponent::resized()
{
    auto r = getLocalBounds().reduced (margin, 0);
    r.removeFromTop (margin);

    auto row = r.removeFromTop (28);
    setupLabel.setBounds (row.removeFromLeft (52));
    setupBox.setBounds (row);
    r.removeFromTop (8);

    row = r.removeFromTop (28);
    const auto w = (row.getWidth() - 4 * 6) / 5;

    for (auto* b : { &duplicateButton, &saveButton, &renameButton, &deleteButton, &revertButton })
    {
        b->setBounds (row.removeFromLeft (w));
        row.removeFromLeft (6);
    }

    r.removeFromTop (4);
    status.setBounds (r.removeFromTop (24));
    r.removeFromTop (6);

    viewport.setBounds (getLocalBounds().withTop (r.getY()));
    const auto width = viewport.getWidth() - viewport.getScrollBarThickness();
    body->setSize (width, body->layout (width, false));
    body->layout (width, true);   // also when the size didn't change (after a rebuild)
}

//==============================================================================
void SetupEditorComponent::load (const juce::String& name)
{
    const auto& library = owner.getSetupLibrary();
    const auto* setup = library.find (name);

    if (setup == nullptr)
        setup = library.getSetups().empty() ? nullptr : &library.getSetups().front();

    if (setup == nullptr)
        return;

    working = *setup;
    loadedName = setup->name;
    dirty = applyPending = false;
    rebuild();
}

void SetupEditorComponent::edited (bool structure)
{
    dirty = true;
    applyPending = true;

    if (structure)
    {
        // Not from inside the clicked control's callback: rebuilding deletes it.
        juce::MessageManager::callAsync ([safeThis = SafePointer<SetupEditorComponent> (this)]
        {
            if (safeThis != nullptr)
                safeThis->rebuild();
        });
    }

    updateButtons();
}

void SetupEditorComponent::timerCallback()
{
    // Keep the setup list current (saves, deletes, F5).
    const auto names = owner.getSetupLibrary().getNames();

    if (names != listedNames)
    {
        listedNames = names;
        setupBox.clear (juce::dontSendNotification);
        setupBox.addItemList (names, 1);
        updateButtons();
    }

    if (applyPending)
    {
        applyPending = false;
        owner.previewSetup (working);
        return;
    }

    // Another setup was picked elsewhere (F6, menu, settings): follow it.
    const auto showing = owner.getSetupName();

    if (showing != loadedName && owner.getSetupLibrary().find (showing) != nullptr)
    {
        if (dirty)
            juce::Logger::writeToLog ("Setup editor: unsaved changes to '" + loadedName + "' dropped (switched to '" + showing + "')");

        load (showing);
    }
}

void SetupEditorComponent::updateButtons()
{
    const auto& library = owner.getSetupLibrary();
    const bool builtIn = library.isBuiltIn (loadedName);

    renameButton.setEnabled (! builtIn);
    deleteButton.setEnabled (! builtIn);
    revertButton.setEnabled (dirty);
    saveButton.setEnabled (dirty || builtIn);
    saveButton.setButtonText (builtIn ? "Save as..." : "Save");

    auto text = builtIn ? juce::String ("Built-in setup: Save keeps your changes as a new setup.")
                        : "Your setup: " + library.getFile (loadedName).getFileName();

    if (dirty)
        text << "  -  unsaved changes";

    status.setColour (juce::Label::textColourId, dirty ? juce::Colour (0xffffd27a) : dimTextColour);
    status.setText (text, juce::dontSendNotification);

    if (listedNames.indexOf (loadedName) != setupBox.getSelectedItemIndex())
        setupBox.setSelectedItemIndex (listedNames.indexOf (loadedName), juce::dontSendNotification);
}

render::SetupLayer& SetupEditorComponent::keyboardEntry()
{
    for (auto& layer : working.layers)
        if (layer.type == keyboardType)
            return layer;

    working.layers.push_back ({ keyboardType, true, false, {} });
    return working.layers.back();
}

//==============================================================================
void SetupEditorComponent::rebuild()
{
    const auto scroll = viewport.getViewPosition();
    body->items.clear();

    auto addRow = [this] (const ParamSpec& spec, const juce::String& id, const juce::var& value, int indent,
                          std::function<void (const juce::var&)> apply)
    {
        auto& row = body->add (std::make_unique<ParamRow> (spec, id), 2, indent);
        row.setValue (value, juce::dontSendNotification);
        row.onChange = [this, apply = std::move (apply), last = row.getValue()] (const juce::var& v) mutable
        {
            if (v == last)
                return;   // e.g. a text field losing focus unchanged

            last = v;
            apply (v);
            edited();
        };
    };

    // General ----------------------------------------------------------------
    body->add (makeHeading ("General"), 0);
    addRow (ParamSpec::number ("noteSpeed", "Note speed (px/s)", 190.0f, 20.0f, 1000.0f), "look.noteSpeed",
            render::json::fromFloat (working.noteSpeed), 0,
            [this] (const juce::var& v) { working.noteSpeed = (float) v; });
    addRow (ParamSpec::number ("particleAmount", "Spark amount (all layers)", 1.0f, 0.0f, 2.0f), "look.particleAmount",
            render::json::fromFloat (working.particleAmount), 0,
            [this] (const juce::var& v) { working.particleAmount = (float) v; });
    addRow (ParamSpec::toggle ("bloom", "Glow", true), "look.bloom", working.bloom, 0,
            [this] (const juce::var& v) { working.bloom = (bool) v; });
    addRow (ParamSpec::number ("bloomAmount", "Glow amount", 1.0f, 0.0f, 2.0f), "look.bloomAmount",
            render::json::fromFloat (working.bloomAmount), 0,
            [this] (const juce::var& v) { working.bloomAmount = (float) v; });
    addRow (ParamSpec::number ("bloomRadius", "Glow size (1 = wide, less = close to the light)", 1.0f, 0.0f,
                               render::RenderSettings::maxBloomRadius),
            "look.bloomRadius", render::json::fromFloat (working.bloomRadius), 0,
            [this] (const juce::var& v) { working.bloomRadius = (float) v; });
    addRow (ParamSpec::number ("bloomCompression", "Keep colour in bright light (0 = can turn white)", 0.0f, 0.0f, 1.0f),
            "look.bloomCompression", render::json::fromFloat (working.bloomCompression), 0,
            [this] (const juce::var& v) { working.bloomCompression = (float) v; });
    addRow (ParamSpec::number ("bloomReact", "Glow follows the music (0 = steady)", 0.0f, 0.0f, 1.0f),
            "look.bloomReact", render::json::fromFloat (working.bloomReact), 0,
            [this] (const juce::var& v) { working.bloomReact = (float) v; });

    // Colours ----------------------------------------------------------------
    body->add (makeHeading ("Colours"), 14);
    addRow (ParamSpec::choice ("colouring", "Note colouring", getColouringNames(), 1), "theme.colouring",
            Theme::getColouringName (working.theme.colouring), 0,
            [this] (const juce::var& v)
            {
                working.theme.colouring = Theme::colouringFromName (v.toString(), working.theme.colouring);
            });

    const char* const paletteLabels[] = { "Note colour 1 (single; lowest keys; drift stop 1)", "Note colour 2 (drift stop 2)",
                                          "Note colour 3 (drift stop 3)", "Note colour 4 (highest keys; drift stop 4)" };

    for (int i = 0; i < 4; ++i)
        addRow (ParamSpec::colour ("palette" + juce::String (i), paletteLabels[i], {}), "theme.palette" + juce::String (i),
                colourVar (working.theme.palette[(size_t) i]), 0,
                [this, i] (const juce::var& v) { working.theme.palette[(size_t) i] = toRgba (v, working.theme.palette[(size_t) i]); });

    addRow (ParamSpec::number ("splitNote", "Hands split at note", 60.0f, 0.0f, 127.0f), "theme.splitNote",
            working.theme.splitNote, 0,
            [this] (const juce::var& v) { working.theme.splitNote = juce::roundToInt ((double) v); });

    // V-009: drift colouring, and the hue wheel (rainbow, pitch class, drift around the wheel).
    addRow (ParamSpec::number ("driftStops", "Drift: colours used (2-4)", 4.0f, (float) Theme::minDriftStops,
                               (float) Theme::maxDriftStops),
            "theme.driftStops", working.theme.driftStops, 0,
            [this] (const juce::var& v)
            {
                working.theme.driftStops = juce::jlimit (Theme::minDriftStops, Theme::maxDriftStops, juce::roundToInt ((double) v));
            });
    addRow (ParamSpec::toggle ("driftWheel", "Drift: round the hue wheel instead of the colours", false), "theme.driftWheel",
            working.theme.driftWheel, 0,
            [this] (const juce::var& v) { working.theme.driftWheel = (bool) v; });
    addRow (ParamSpec::number ("driftSeconds", "Drift: seconds per step", 60.0f, Theme::minDriftSeconds, Theme::maxDriftSeconds),
            "theme.driftSeconds", render::json::fromFloat (working.theme.driftSeconds), 0,
            [this] (const juce::var& v) { working.theme.driftSeconds = (float) v; });
    addRow (ParamSpec::number ("driftReact", "Drift: faster when playing loud", 0.3f, 0.0f, 1.0f), "theme.driftReact",
            render::json::fromFloat (working.theme.driftReact), 0,
            [this] (const juce::var& v) { working.theme.driftReact = (float) v; });
    addRow (ParamSpec::number ("hueStart", "Hue start (rainbow, pitch class, drift wheel)", 0.0f, -1.0f, 1.0f), "theme.hueStart",
            render::json::fromFloat (working.theme.hueStart), 0,
            [this] (const juce::var& v) { working.theme.hueStart = (float) v; });
    addRow (ParamSpec::number ("hueSpan", "Hue span (rainbow, drift wheel; 1 = whole wheel)", 0.8f, -1.0f, 1.0f), "theme.hueSpan",
            render::json::fromFloat (working.theme.hueSpan), 0,
            [this] (const juce::var& v) { working.theme.hueSpan = (float) v; });
    addRow (ParamSpec::number ("hueSaturation", "Hue saturation", 0.8f, 0.0f, 1.0f), "theme.hueSaturation",
            render::json::fromFloat (working.theme.hueSaturation), 0,
            [this] (const juce::var& v) { working.theme.hueSaturation = (float) v; });
    addRow (ParamSpec::number ("hueBrightness", "Hue brightness", 1.0f, 0.0f, 1.0f), "theme.hueBrightness",
            render::json::fromFloat (working.theme.hueBrightness), 0,
            [this] (const juce::var& v) { working.theme.hueBrightness = (float) v; });

    for (const auto& tc : themeColours)
    {
        const auto member = tc.member;
        addRow (ParamSpec::colour (tc.key, tc.label, {}), juce::String ("theme.") + tc.key, colourVar (working.theme.*member), 0,
                [this, member] (const juce::var& v) { working.theme.*member = toRgba (v, working.theme.*member); });
    }

    addRow (ParamSpec::number ("bloomThreshold", "Glow starts at brightness", 0.45f, 0.0f, 1.0f), "theme.bloomThreshold",
            render::json::fromFloat (working.theme.bloomThreshold), 0,
            [this] (const juce::var& v) { working.theme.bloomThreshold = (float) v; });
    addRow (ParamSpec::number ("bloomIntensity", "Glow strength", 0.9f, 0.0f, 4.0f), "theme.bloomIntensity",
            render::json::fromFloat (working.theme.bloomIntensity), 0,
            [this] (const juce::var& v) { working.theme.bloomIntensity = (float) v; });

    // Keyboard ---------------------------------------------------------------
    auto& registry = render::LayerRegistry::getInstance();
    body->add (makeHeading ("Keyboard"), 14);
    {
        const render::SetupLayer* entry = nullptr;

        for (const auto& layer : working.layers)
            if (layer.type == keyboardType && entry == nullptr)
                entry = &layer;

        addRow (ParamSpec::toggle ("enabled", "Show the keyboard", true), "keyboard.enabled", entry == nullptr || entry->enabled, 0,
                [this] (const juce::var& v) { keyboardEntry().enabled = (bool) v; });

        if (const auto* type = registry.find (keyboardType))
        {
            const auto values = render::LayerParams::resolve (type->params, entry != nullptr ? entry->params : juce::NamedValueSet{})
                                    .toNamedValues();

            for (const auto& spec : type->params)
                addRow (spec, "keyboard." + spec.name, values[juce::Identifier (spec.name)], 0,
                        [this, name = spec.name] (const juce::var& v) { keyboardEntry().params.set (juce::Identifier (name), v); });
        }
    }

    // Layers -----------------------------------------------------------------
    body->add (makeHeading ("Layers (back to front)"), 14);
    body->add (makeNote ("Untick a layer to switch it off. \"Above keys\" draws it sharp over the keyboard.", 20), 0);

    for (size_t li = 0; li < working.layers.size(); ++li)
    {
        const auto& layer = working.layers[li];

        if (layer.type == keyboardType)
            continue;

        const auto* type = registry.find (layer.type);
        const auto idx = (int) li;
        const auto prefix = "layer" + juce::String (idx) + ".";

        auto& header = body->add (std::make_unique<LayerHeader> (type != nullptr ? type->displayName : layer.type, type != nullptr), 10);
        header.setComponentID (prefix + "header");
        header.enabled.setToggleState (layer.enabled, juce::dontSendNotification);
        header.overlay.setToggleState (layer.overlay, juce::dontSendNotification);
        header.up.setEnabled (li > 0);
        header.down.setEnabled (li + 1 < working.layers.size());

        header.enabled.onClick = [this, idx, &header] { working.layers[(size_t) idx].enabled = header.enabled.getToggleState(); edited(); };
        header.overlay.onClick = [this, idx, &header] { working.layers[(size_t) idx].overlay = header.overlay.getToggleState(); edited(); };
        header.up.onClick = [this, idx] { std::swap (working.layers[(size_t) idx], working.layers[(size_t) idx - 1]); edited (true); };
        header.down.onClick = [this, idx] { std::swap (working.layers[(size_t) idx], working.layers[(size_t) idx + 1]); edited (true); };
        header.remove.onClick = [this, idx] { working.layers.erase (working.layers.begin() + idx); edited (true); };

        if (type == nullptr)
            continue;

        const auto values = render::LayerParams::resolve (type->params, layer.params).toNamedValues();

        for (const auto& spec : type->params)
            addRow (spec, prefix + spec.name, values[juce::Identifier (spec.name)], 10,
                    [this, idx, name = spec.name] (const juce::var& v)
                    {
                        working.layers[(size_t) idx].params.set (juce::Identifier (name), v);
                    });
    }

    // Add a layer.
    {
        auto add = std::make_unique<juce::ComboBox>();
        add->setTitle ("Add layer");
        add->setTextWhenNothingSelected ("Add layer...");
        juce::StringArray ids;

        for (const auto& id : registry.getTypeIds())
        {
            if (id == keyboardType)
                continue;

            ids.add (id);
            add->addItem (registry.find (id)->displayName, ids.size());
        }

        add->setComponentID ("addLayer");
        add->setSize (200, 28);
        auto& box = body->add (std::move (add), 14);
        box.onChange = [this, ids, &box]
        {
            const auto i = box.getSelectedId() - 1;

            if (juce::isPositiveAndBelow (i, ids.size()))
            {
                working.layers.push_back ({ ids[i], true, false, {} });
                edited (true);
            }
        };
    }

    resized();
    viewport.setViewPosition (scroll);
    updateButtons();
}

ParamRow* SetupEditorComponent::findRow (const juce::String& id)
{
    for (auto& item : body->items)
        if (item.component->getComponentID() == id)
            return dynamic_cast<ParamRow*> (item.component.get());

    return nullptr;
}

//==============================================================================
void SetupEditorComponent::chooseSetup (const juce::String& name)
{
    const auto go = [this, name]
    {
        owner.selectSetup (name, true);
        load (name);
    };

    if (! dirty || scripting)
    {
        go();
        return;
    }

    dialog = std::make_unique<juce::AlertWindow> ("Unsaved changes",
                                                  "Drop your changes to '" + loadedName + "' and switch to '" + name + "'?",
                                                  juce::MessageBoxIconType::QuestionIcon, this);
    dialog->addButton ("Switch", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Keep editing", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis = SafePointer (this), go] (int result)
    {
        if (safeThis == nullptr)
            return;

        if (result == 1)
            go();
        else
            safeThis->updateButtons();   // put the dropdown back
    }));
}

void SetupEditorComponent::duplicateClicked()
{
    askForName ("Duplicate setup", suggestName (loadedName), [this] (const juce::String& n) { return saveAs (n); });
}

void SetupEditorComponent::saveClicked (std::function<void()> afterSave)
{
    if (owner.getSetupLibrary().isBuiltIn (loadedName))
    {
        askForName ("Save as a new setup", suggestName (loadedName), [this, afterSave] (const juce::String& n)
        {
            const bool ok = saveAs (n);

            if (ok && afterSave)
                afterSave();

            return ok;
        });
        return;
    }

    if (saveInPlace() && afterSave)
        afterSave();
}

void SetupEditorComponent::renameClicked()
{
    askForName ("Rename setup", loadedName, [this] (const juce::String& n) { return renameTo (n); });
}

void SetupEditorComponent::deleteClicked()
{
    if (owner.getSetupLibrary().isBuiltIn (loadedName))
        return;

    if (scripting)
    {
        deleteCurrent();
        return;
    }

    dialog = std::make_unique<juce::AlertWindow> ("Delete setup",
                                                  "Delete '" + loadedName + "'? Its file goes to the recycle bin.",
                                                  juce::MessageBoxIconType::WarningIcon, this);
    dialog->addButton ("Delete", 1);
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis = SafePointer (this)] (int result)
    {
        if (safeThis != nullptr && result == 1)
            safeThis->deleteCurrent();
    }));
}

void SetupEditorComponent::revertClicked()
{
    owner.selectSetup (loadedName, false);
    load (loadedName);
}

bool SetupEditorComponent::saveAs (const juce::String& newName)
{
    const auto name = newName.trim();

    if (owner.getSetupLibrary().isNameTaken (name))
    {
        showError (name.isEmpty() ? "A setup needs a name." : "There already is a setup called '" + name + "'.");
        return false;
    }

    auto copy = working;
    copy.name = name;
    const auto result = owner.saveUserSetup (copy);

    if (result.failed())
    {
        showError ("Could not save: " + result.getErrorMessage());
        return false;
    }

    load (name);
    return true;
}

bool SetupEditorComponent::saveInPlace()
{
    working.name = loadedName;
    const auto result = owner.saveUserSetup (working);

    if (result.failed())
    {
        showError ("Could not save: " + result.getErrorMessage());
        return false;
    }

    load (loadedName);
    return true;
}

bool SetupEditorComponent::renameTo (const juce::String& newName)
{
    const auto name = newName.trim();

    if (name == loadedName)
        return true;

    const auto result = owner.renameUserSetup (loadedName, name);

    if (result.failed())
    {
        showError ("Could not rename: " + result.getErrorMessage());
        return false;
    }

    // Keep unsaved edits: they now belong to the renamed setup.
    const bool keepEdits = dirty;
    auto edits = working;
    load (name);

    if (keepEdits)
    {
        working = edits;
        working.name = name;
        rebuild();
        edited();
    }

    return true;
}

void SetupEditorComponent::deleteCurrent()
{
    const auto result = owner.deleteUserSetup (loadedName);

    if (result.failed())
        showError ("Could not delete: " + result.getErrorMessage());

    load (owner.getSetupName());
}

void SetupEditorComponent::askToClose (std::function<void()> close)
{
    if (! dirty || scripting)
    {
        close();
        return;
    }

    dialog = std::make_unique<juce::AlertWindow> ("Unsaved changes", "Save your changes to '" + loadedName + "'?",
                                                  juce::MessageBoxIconType::QuestionIcon, this);
    dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Discard", 2);
    dialog->addButton ("Keep editing", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis = SafePointer (this), close] (int result)
    {
        if (safeThis == nullptr)
            return;

        if (result == 1)
        {
            safeThis->saveClicked (close);
        }
        else if (result == 2)
        {
            safeThis->revertClicked();   // show the saved version again
            close();
        }
    }));
}

void SetupEditorComponent::askForName (const juce::String& title, const juce::String& suggestion,
                                       std::function<bool (const juce::String&)> use)
{
    dialog = std::make_unique<juce::AlertWindow> (title, "Name:", juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", suggestion);
    dialog->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis = SafePointer (this), use] (int result)
    {
        if (safeThis == nullptr || result != 1 || safeThis->dialog == nullptr)
            return;

        const auto name = safeThis->dialog->getTextEditorContents ("name").trim();
        use (name);
    }));
}

juce::String SetupEditorComponent::suggestName (const juce::String& base) const
{
    const auto& library = owner.getSetupLibrary();
    auto name = base + " copy";

    for (int n = 2; library.isNameTaken (name); ++n)
        name = base + " copy " + juce::String (n);

    return name;
}

void SetupEditorComponent::showError (const juce::String& message)
{
    juce::Logger::writeToLog ("Setup editor: " + message);
    status.setColour (juce::Label::textColourId, errorColour);
    status.setText (message, juce::dontSendNotification);

    if (! scripting)
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Setup", message, {}, this);
}

//==============================================================================
juce::String SetupEditorComponent::runCommand (const juce::String& line)
{
    const juce::ScopedValueSetter<bool> noDialogs (scripting, true);
    const auto command = line.upToFirstOccurrenceOf (" ", false, false).trim().toLowerCase();
    const auto rest = line.fromFirstOccurrenceOf (" ", false, false).trim();

    if (command == "select")
    {
        const auto* setup = owner.getSetupLibrary().find (rest);

        if (setup == nullptr)
            return "no setup named '" + rest + "'";

        chooseSetup (setup->name);
        return {};
    }

    if (command == "duplicate")
        return saveAs (rest.isNotEmpty() ? rest : suggestName (loadedName)) ? juce::String() : status.getText();

    if (command == "rename")
        return renameTo (rest) ? juce::String() : status.getText();

    if (command == "wheel")
    {
        auto* row = findRow (rest);

        if (row == nullptr)
            return "no control '" + rest + "'";

        viewport.setViewPosition (0, row->getY() - 80);
        row->openColourWheel();

        // The call-out closes while Glitter is in the background (as under a test script),
        // so also draw a wheel for that colour into a picture next to the debug log.
        juce::Colour c;
        render::Rgba rgba;

        if (render::json::toColour (row->getValue(), rgba))
            c = juce::Colour::fromFloatRGBA (rgba.r, rgba.g, rgba.b, rgba.a);

        ColourWheel wheel (c);
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Glitter").getChildFile ("colour-wheel.png");
        juce::FileOutputStream out (file);

        if (out.openedOk())
        {
            out.setPosition (0);
            out.truncate();
            juce::PNGImageFormat().writeImageToStream (wheel.createComponentSnapshot (wheel.getLocalBounds()), out);
            juce::Logger::writeToLog ("Setup editor: colour wheel drawn to " + file.getFullPathName());
        }

        return {};
    }

    if (command == "scroll")
    {
        viewport.setViewPosition (0, rest.getIntValue());
        return {};
    }

    if (command == "revert")
    {
        revertClicked();
        return {};
    }

    if (command == "delete")
    {
        deleteClicked();
        return {};
    }

    if (command == "save")
    {
        if (owner.getSetupLibrary().isBuiltIn (loadedName))
            return saveAs (rest.isNotEmpty() ? rest : suggestName (loadedName)) ? juce::String() : status.getText();

        return saveInPlace() ? juce::String() : status.getText();
    }

    if (command == "add")
    {
        if (render::LayerRegistry::getInstance().find (rest) == nullptr || rest == keyboardType)
            return "no layer type '" + rest + "'";

        working.layers.push_back ({ rest, true, false, {} });
        edited();
        rebuild();
        return {};
    }

    if (command == "set")
    {
        // set <id> <value>; <id> is a row ID ("look.noteSpeed", "theme.hot", "keyboard.glow",
        // "layer2.bursts", "layer2.enabled") or "<layer type>.<param>" for the first layer
        // of that type ("particles.burstsOn").
        auto id = rest.upToFirstOccurrenceOf (" ", false, false);
        const auto value = rest.fromFirstOccurrenceOf (" ", false, false).trim();
        auto prefix = id.upToFirstOccurrenceOf (".", false, false);
        const auto param = id.fromFirstOccurrenceOf (".", false, false);

        if (prefix != "look" && prefix != "theme" && prefix != keyboardType && ! prefix.startsWith ("layer"))
        {
            for (size_t i = 0; i < working.layers.size(); ++i)
            {
                if (working.layers[i].type == prefix)
                {
                    prefix = "layer" + juce::String ((int) i);
                    break;
                }
            }

            id = prefix + "." + param;
        }

        if (prefix.startsWith ("layer") && (param == "enabled" || param == "overlay"))
        {
            for (auto& item : body->items)
            {
                if (item.component->getComponentID() == prefix + ".header")
                {
                    auto& header = dynamic_cast<LayerHeader&> (*item.component);
                    auto& button = param == "enabled" ? header.enabled : header.overlay;

                    if (button.getToggleState() != isOn (value))
                        button.triggerClick();   // async click, like the mouse

                    return {};
                }
            }

            return "no layer '" + prefix + "'";
        }

        if (auto* row = findRow (id))
            return row->setFromText (value) ? juce::String() : "bad value '" + value + "' for " + id;

        return "no control '" + id + "'";
    }

    return "unknown command '" + command + "'";
}
} // namespace glitter
