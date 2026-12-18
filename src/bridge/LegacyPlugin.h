#pragma once

#include "bridge/BridgeProtocol.h"
#include "bridge/BridgeStreamServer.h"
#include "bridge/LegacyPluginAbi.h"

#include <windows.h>

#include <string>

namespace glitter::bridge
{
/** SQ8L.dll, loaded into this (32-bit) process. Checks the plugin ID and refuses any other
    plugin. Everything is for the main thread except render(), which belongs to the audio
    thread; HelperApp's lock keeps start(), stop() and setState() away from it. */
class LegacyPlugin final : public BridgeStreamServer::Source
{
public:
    LegacyPlugin() = default;
    ~LegacyPlugin() override;

    LegacyPlugin (const LegacyPlugin&) = delete;
    LegacyPlugin& operator= (const LegacyPlugin&) = delete;

    /** Fills in foundPluginId, numOutputs and systemError. */
    StartError load (const std::wstring& dllPath, BridgeHeader& header);
    void unload();

    void start (double sampleRate, std::uint32_t maxFrames);
    void stop();

    /** Returns the size, 0 if there is no state; data stays valid until the next call. */
    std::uint32_t getState (const void*& data);
    void setState (const void* data, std::uint32_t size);

    bool getEditorSize (int& width, int& height);
    bool openEditor (HWND parent);
    void closeEditor();
    void idleEditor();

    /** Audio thread. Silence while stopped. */
    void render (const ShortMidi* midi, std::uint32_t numMidi,
                 float* left, float* right, std::uint32_t numFrames) override;

private:
    HMODULE module = nullptr;
    legacy::Plugin* plugin = nullptr;
    bool running = false;

    legacy::MidiEvent events[maxMidiPerRequest] {};
    legacy::EventList<static_cast<int> (maxMidiPerRequest)> eventList {};

    std::intptr_t send (legacy::ToPlugin message, std::int32_t index = 0, std::intptr_t value = 0,
                        void* data = nullptr, float number = 0.0f);
    static std::intptr_t GLITTER_LEGACY_CALL hostCallback (legacy::Plugin*, std::int32_t, std::int32_t,
                                                            std::intptr_t, void*, float);
};
} // namespace glitter::bridge
