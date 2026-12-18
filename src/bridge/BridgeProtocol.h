#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

/** The memory shared by Glitter (64-bit) and GlitterBridge32 (32-bit). Standard C++ only, no
    JUCE and no Windows types, because both programs and the tests compile it.

    Every field has a fixed width, and the offsets are asserted below, so the two compilers
    can't disagree. Bump protocolVersion whenever anything here changes: the helper refuses to
    start with a Glitter of another version.

    Three independent parts:
      - BridgeHeader:  who is who, start-up result, small status values.
      - BridgeControl: one command at a time, message thread <-> helper main thread.
      - BridgeStream:  audio and notes, lock-free, audio thread <-> helper audio thread.
        Its rules are in BridgeStreamClient.h and BridgeStreamServer.h.
*/
namespace glitter::bridge
{
using Atomic32 = std::atomic<std::uint32_t>;
static_assert (Atomic32::is_always_lock_free && sizeof (Atomic32) == 4);

constexpr std::uint32_t protocolMagic   = 0x42544C47;   // "GLTB"
constexpr std::uint32_t protocolVersion = 1;
constexpr std::uint32_t sq8lPluginId    = 0x5351384C;   // "SQ8L"

enum class HelperState : std::uint32_t { starting = 0, ready = 1, failed = 2 };

/** Why the helper could not start (BridgeHeader::startError). */
enum class StartError : std::uint32_t
{
    none = 0, wrongVersion, cannotLoadFile, noEntryPoint, notAPlugin, wrongPlugin, noSound
};

enum class Command : std::uint32_t
{
    none = 0,
    prepare,        // sampleRate, maxFrames: (re)start processing; the stream is cleared
    release,        // stop processing
    getState,       // reply payload = plugin state
    setState,       // payload = plugin state
    showEditor,
    closeEditor,
    quit            // replies, then exits
};

struct BridgeHeader
{
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t totalSize;                // sizeof (BridgeShared)

    // Handle values that the helper inherits (always fit in 32 bits).
    std::uint32_t parentProcess;
    std::uint32_t audioEvent;               // Glitter -> helper: a request was queued
    std::uint32_t commandEvent;             // Glitter -> helper: control.commandSeq changed
    std::uint32_t replyEvent;               // helper -> Glitter: state or control.replySeq changed

    // Written by the helper.
    Atomic32 state;                         // HelperState
    Atomic32 startError;                    // StartError
    std::uint32_t systemError;              // GetLastError() for cannotLoadFile
    std::uint32_t foundPluginId;
    std::uint32_t numOutputs;
    Atomic32 editorOpen;                    // 1 while the plugin's window is open
    std::uint32_t reserved[3];
};

static_assert (sizeof (BridgeHeader) == 64);

constexpr std::uint32_t maxPayloadBytes = 1u << 20;     // SQ8L's state is 571 bytes

struct BridgeControl
{
    Atomic32 commandSeq;                    // +1 per command, after the fields below are written
    Atomic32 replySeq;                      // = commandSeq once the command is done
    std::uint32_t command;                  // Command
    std::uint32_t maxFrames;
    double sampleRate;
    std::uint32_t payloadSize;              // in the command, then in the reply
    std::uint32_t succeeded;                // reply: 1 = done
    std::uint32_t reserved[8];
    std::uint8_t payload[maxPayloadBytes];  // at start-up: the DLL's path, UTF-16, zero-terminated
};

static_assert (offsetof (BridgeControl, sampleRate) == 16);
static_assert (offsetof (BridgeControl, payload) == 64);

struct ShortMidi
{
    std::uint16_t frame;                    // offset in the block
    std::uint8_t size;                      // 1..3
    std::uint8_t bytes[3];
};

static_assert (sizeof (ShortMidi) == 6);

constexpr std::uint32_t numRequestSlots   = 64;         // power of two
constexpr std::uint32_t maxMidiPerRequest = 520;        // PluginPlayer sends at most 514
constexpr std::uint32_t maxBlockFrames    = 8192;
constexpr std::uint32_t ringFrames        = 32768;      // power of two, >= 3 * maxBlockFrames

struct RenderRequest
{
    std::int64_t submitNanos;               // steady_clock, for the turnaround measurement
    std::uint32_t startFrame;               // stream position, wraps at 2^32
    std::uint32_t numFrames;
    std::uint32_t numMidi;
    std::uint32_t reserved;
    ShortMidi midi[maxMidiPerRequest];
};

static_assert (offsetof (RenderRequest, midi) == 24);
static_assert (sizeof (RenderRequest) == 24 + 6 * maxMidiPerRequest);

/** The padding keeps what each side writes on cache lines of its own. */
struct BridgeStream
{
    Atomic32 requestsWritten;               // client
    Atomic32 submittedFrames;               // client: stream position after the last request
    std::uint32_t padding1[14];

    Atomic32 requestsRead;                  // server
    Atomic32 completedFrames;               // server: output up to here is in the ring
    Atomic32 worstTurnaroundMicros;         // server raises it, the reader of the statistic resets it
    std::uint32_t padding2[13];

    RenderRequest requests[numRequestSlots];
    float ring[2][ringFrames];
};

static_assert (offsetof (BridgeStream, requestsRead) == 64);
static_assert (offsetof (BridgeStream, requests) == 128);

struct BridgeShared
{
    BridgeHeader header;
    BridgeControl control;
    BridgeStream stream;
};

static_assert (offsetof (BridgeShared, control) == 64);
static_assert (offsetof (BridgeShared, stream) == 64 + 64 + maxPayloadBytes);
static_assert (sizeof (BridgeStream) == 128 + sizeof (RenderRequest) * numRequestSlots + sizeof (float) * 2 * ringFrames);

/** Signed distance a - b of two wrapping stream positions. */
constexpr std::int32_t framesBetween (std::uint32_t a, std::uint32_t b) noexcept
{
    return static_cast<std::int32_t> (a - b);
}
} // namespace glitter::bridge
