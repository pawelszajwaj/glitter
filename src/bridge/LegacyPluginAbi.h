#pragma once

#include <cstddef>
#include <cstdint>

/** The small part of the old (2.x) 32-bit plugin binary interface that SQ8L uses.

    Where these facts came from: written by hand for Glitter, in our own words and names, from
    general knowledge of how such plugins and their hosts behave at the binary level (argument
    order, structure offsets, message numbers). It was then checked against SQ8L.dll itself with
    a small test host (A-007, step 1): the marker value, the counts, the plugin ID, the
    version number and the sound all come out at the offsets below. No Steinberg SDK header and
    no third-party replacement header was copied or consulted.

    Only what the bridge needs is here; this is not meant to host other plugins. Everything is
    32-bit x86 and cdecl, so only the Win32 helper may include this file.
*/
namespace glitter::bridge::legacy
{
#if defined(_M_IX86)
 #define GLITTER_LEGACY_CALL __cdecl
#else
 #error "The legacy plugin interface is 32-bit x86 only"
#endif

struct Plugin;

using HostCallback  = std::intptr_t (GLITTER_LEGACY_CALL*) (Plugin*, std::int32_t message, std::int32_t index,
                                                             std::intptr_t value, void* data, float number);
using SendMessageFn = std::intptr_t (GLITTER_LEGACY_CALL*) (Plugin*, std::int32_t message, std::int32_t index,
                                                             std::intptr_t value, void* data, float number);
using RenderFn      = void  (GLITTER_LEGACY_CALL*) (Plugin*, float** inputs, float** outputs, std::int32_t numFrames);
using SetParamFn    = void  (GLITTER_LEGACY_CALL*) (Plugin*, std::int32_t index, float value);
using GetParamFn    = float (GLITTER_LEGACY_CALL*) (Plugin*, std::int32_t index);
using EntryFn       = Plugin* (GLITTER_LEGACY_CALL*) (HostCallback);

constexpr std::int32_t pluginMarker = 0x56737450;   // 'VstP'

/** What the DLL's entry point returns. Owned by the plugin. */
struct Plugin
{
    std::int32_t marker;            // pluginMarker
    SendMessageFn sendMessage;
    RenderFn renderAdding;          // adds to the outputs (old)
    SetParamFn setParameter;
    GetParamFn getParameter;
    std::int32_t numPrograms, numParameters, numInputs, numOutputs;
    std::int32_t flags;
    std::intptr_t hostReserved[2];
    std::int32_t latencyFrames;
    std::int32_t unused[3];
    void* pluginObject;
    void* hostObject;               // free for the host
    std::int32_t uniqueId;
    std::int32_t pluginVersion;
    RenderFn renderReplacing;       // overwrites the outputs
    void* renderDouble;
    char reserved[56];
};

static_assert (offsetof (Plugin, flags) == 36);
static_assert (offsetof (Plugin, latencyFrames) == 48);
static_assert (offsetof (Plugin, pluginObject) == 64);
static_assert (offsetof (Plugin, uniqueId) == 72);
static_assert (offsetof (Plugin, renderReplacing) == 80);
static_assert (sizeof (Plugin) == 144);

enum PluginFlags : std::int32_t
{
    flagHasEditor       = 1 << 0,
    flagCanReplace      = 1 << 4,
    flagStateIsChunk    = 1 << 5,
    flagIsInstrument    = 1 << 8
};

/** Host -> plugin messages. */
enum class ToPlugin : std::int32_t
{
    open = 0, close = 1,
    setSampleRate = 10, setMaxFrames = 11, setRunning = 12,
    editorGetRect = 13, editorOpen = 14, editorClose = 15, editorIdle = 19,
    getChunk = 23, setChunk = 24, midiEvents = 25,
    startProcessing = 71, stopProcessing = 72
};

/** Plugin -> host messages that get an answer. SQ8L was seen to send interfaceVersion,
    "wants MIDI" (6) and "display changed" (42); the last two need none. */
enum class ToHost : std::int32_t
{
    interfaceVersion = 1, getSampleRate = 16, getMaxFrames = 17, getFolder = 41
};

struct EditorRect { std::int16_t top, left, bottom, right; };

struct MidiEvent
{
    std::int32_t kind;              // 1 = short MIDI message
    std::int32_t byteSize;          // of this struct
    std::int32_t frameOffset;
    std::int32_t flags;
    std::int32_t noteLength, noteOffset;
    std::uint8_t bytes[4];
    std::int8_t detune;
    std::uint8_t releaseVelocity;
    std::uint8_t reserved[2];
};

static_assert (sizeof (MidiEvent) == 32);

/** The event list: a count, a reserved word, then `count` pointers. */
template <int capacity>
struct EventList
{
    std::int32_t count;
    std::intptr_t reserved;
    MidiEvent* events[capacity];
};
} // namespace glitter::bridge::legacy
