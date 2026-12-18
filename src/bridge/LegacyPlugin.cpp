#include "bridge/LegacyPlugin.h"

#include <algorithm>
#include <float.h>

namespace glitter::bridge
{
namespace
{
// For the host callback, which the plugin may already use before it has returned its pointer.
double hostSampleRate = 44100.0;
std::uint32_t hostMaxFrames = 512;
std::string hostFolder;
} // namespace

std::intptr_t GLITTER_LEGACY_CALL LegacyPlugin::hostCallback (legacy::Plugin*, std::int32_t message, std::int32_t,
                                                               std::intptr_t, void*, float)
{
    switch (static_cast<legacy::ToHost> (message))
    {
        case legacy::ToHost::interfaceVersion:  return 2400;
        case legacy::ToHost::getSampleRate:     return static_cast<std::intptr_t> (hostSampleRate);
        case legacy::ToHost::getMaxFrames:      return static_cast<std::intptr_t> (hostMaxFrames);
        case legacy::ToHost::getFolder:         return reinterpret_cast<std::intptr_t> (hostFolder.c_str());
    }

    return 0;
}

LegacyPlugin::~LegacyPlugin()
{
    unload();
}

std::intptr_t LegacyPlugin::send (legacy::ToPlugin message, std::int32_t index, std::intptr_t value, void* data, float number)
{
    return plugin->sendMessage (plugin, static_cast<std::int32_t> (message), index, value, data, number);
}

StartError LegacyPlugin::load (const std::wstring& dllPath, BridgeHeader& header)
{
    const auto folder = dllPath.substr (0, dllPath.find_last_of (L"\\/"));
    char ansi[MAX_PATH * 2] {};
    WideCharToMultiByte (CP_ACP, 0, folder.c_str(), -1, ansi, sizeof (ansi) - 1, nullptr, nullptr);
    hostFolder = ansi;

    module = LoadLibraryExW (dllPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);

    if (module == nullptr)
    {
        header.systemError = GetLastError();
        return StartError::cannotLoadFile;
    }

    // SQ8L exports only the old entry point name.
    const auto entry = reinterpret_cast<legacy::EntryFn> (reinterpret_cast<void*> (GetProcAddress (module, "main")));

    if (entry == nullptr)
        return StartError::noEntryPoint;

    plugin = entry (&hostCallback);

    // The Delphi runtime in SQ8L switches floating-point exceptions on for this thread; our own
    // and Windows' code expect them off.
    _fpreset();

    if (plugin == nullptr || plugin->marker != legacy::pluginMarker || plugin->sendMessage == nullptr)
    {
        plugin = nullptr;
        return StartError::notAPlugin;
    }

    header.foundPluginId = static_cast<std::uint32_t> (plugin->uniqueId);
    header.numOutputs = static_cast<std::uint32_t> (plugin->numOutputs);

    if (header.foundPluginId != sq8lPluginId)
        return StartError::wrongPlugin;

    if (plugin->numOutputs != 2 || (plugin->flags & legacy::flagCanReplace) == 0 || plugin->renderReplacing == nullptr)
        return StartError::noSound;

    for (std::uint32_t i = 0; i < maxMidiPerRequest; ++i)
        eventList.events[i] = &events[i];

    send (legacy::ToPlugin::open);
    return StartError::none;
}

void LegacyPlugin::unload()
{
    if (plugin != nullptr)
    {
        stop();
        send (legacy::ToPlugin::close); // SQ8L writes its sound banks here
        plugin = nullptr;
    }

    if (module != nullptr)
    {
        FreeLibrary (module);
        module = nullptr;
    }
}

void LegacyPlugin::start (double sampleRate, std::uint32_t maxFrames)
{
    stop();
    hostSampleRate = sampleRate;
    hostMaxFrames = maxFrames;
    send (legacy::ToPlugin::setSampleRate, 0, 0, nullptr, static_cast<float> (sampleRate));
    send (legacy::ToPlugin::setMaxFrames, 0, static_cast<std::intptr_t> (maxFrames));
    send (legacy::ToPlugin::setRunning, 0, 1);
    send (legacy::ToPlugin::startProcessing);
    running = true;
}

void LegacyPlugin::stop()
{
    if (! running)
        return;

    running = false;
    send (legacy::ToPlugin::stopProcessing);
    send (legacy::ToPlugin::setRunning, 0, 0);
}

std::uint32_t LegacyPlugin::getState (const void*& data)
{
    void* chunk = nullptr;
    const auto size = send (legacy::ToPlugin::getChunk, 0, 0, &chunk);
    data = chunk;
    return chunk != nullptr && size > 0 ? static_cast<std::uint32_t> (size) : 0;
}

void LegacyPlugin::setState (const void* data, std::uint32_t size)
{
    // SQ8L answers 0 even when it has taken the state, so there is nothing to return.
    send (legacy::ToPlugin::setChunk, 0, static_cast<std::intptr_t> (size), const_cast<void*> (data));
}

bool LegacyPlugin::getEditorSize (int& width, int& height)
{
    legacy::EditorRect* rect = nullptr;
    send (legacy::ToPlugin::editorGetRect, 0, 0, &rect);

    if ((plugin->flags & legacy::flagHasEditor) == 0 || rect == nullptr)
        return false;

    width = rect->right - rect->left;
    height = rect->bottom - rect->top;
    return width > 0 && height > 0;
}

bool LegacyPlugin::openEditor (HWND parent)
{
    return send (legacy::ToPlugin::editorOpen, 0, 0, parent) != 0;
}

void LegacyPlugin::closeEditor()
{
    send (legacy::ToPlugin::editorClose);
}

void LegacyPlugin::idleEditor()
{
    send (legacy::ToPlugin::editorIdle);
}

void LegacyPlugin::render (const ShortMidi* midi, std::uint32_t numMidi, float* left, float* right, std::uint32_t numFrames)
{
    std::fill_n (left, numFrames, 0.0f);
    std::fill_n (right, numFrames, 0.0f);

    if (! running || numFrames == 0)
        return;

    for (std::uint32_t i = 0; i < numMidi; ++i)
    {
        auto& e = events[i];
        e = {};
        e.kind = 1;
        e.byteSize = sizeof (legacy::MidiEvent);
        e.frameOffset = static_cast<std::int32_t> (std::min<std::uint32_t> (midi[i].frame, numFrames - 1));
        std::copy_n (midi[i].bytes, 3, e.bytes);
    }

    if (numMidi > 0)
    {
        eventList.count = static_cast<std::int32_t> (numMidi);
        send (legacy::ToPlugin::midiEvents, 0, 0, &eventList);
    }

    float* outputs[] { left, right };
    float* noInputs[] { nullptr, nullptr };
    plugin->renderReplacing (plugin, noInputs, outputs, static_cast<std::int32_t> (numFrames));
}
} // namespace glitter::bridge
