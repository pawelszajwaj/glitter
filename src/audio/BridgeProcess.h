#pragma once

#include "bridge/BridgeProtocol.h"

#include <juce_core/juce_core.h>

namespace glitter::audio
{
/** One running GlitterBridge32.exe and the memory shared with it (A-007, Windows only).

    Memory and events have no names: the helper inherits their handles, so several Glitters
    can't mix up their helpers. The helper watches Glitter's process and ends with it, also
    when Glitter crashes. The destructor asks it to quit and kills it if it doesn't.

    Not for the audio thread, except getStream() and signalAudio().
*/
class BridgeProcess final
{
public:
    BridgeProcess() = default;
    ~BridgeProcess();

    /** Starts the helper and waits (with a limit) until SQ8L is loaded. Empty = success. */
    juce::String start (const juce::File& dll);

    bool isRunning() const;

    /** True after a command got no answer in time, until the helper answers it after all. */
    bool isStuck() const;

    /** Sends a command and waits for the answer, at most timeoutMs. False if it failed, or at
        once if the helper is gone or still busy with a command that timed out. */
    bool send (bridge::Command command, int timeoutMs,
               const void* payload = nullptr, size_t payloadSize = 0, juce::MemoryBlock* reply = nullptr);
    bool sendPrepare (double sampleRate, int maxFrames, int timeoutMs);

    /** Lets the helper's window come to the front; call just before Command::showEditor. */
    void allowForeground();

    bool isEditorOpen() const;

    bridge::BridgeStream& getStream() const noexcept    { return shared->stream; }

    /** Audio thread: wakes the helper's audio thread. Doesn't wait. */
    void signalAudio() const noexcept;

    static juce::File getHelperFile();

private:
    juce::CriticalSection commandLock;
    bridge::BridgeShared* shared = nullptr;
    void* mapping = nullptr;
    void* process = nullptr;
    void* audioEvent = nullptr;
    void* commandEvent = nullptr;
    void* replyEvent = nullptr;
    unsigned long processId = 0;

    juce::String launch (const juce::File& dll);
    juce::String waitUntilReady (const juce::File& dll);
    bool waitForReply (int timeoutMs);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BridgeProcess)
};
} // namespace glitter::audio
