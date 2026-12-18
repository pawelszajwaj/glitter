#pragma once

#include "bridge/BridgeProtocol.h"

namespace glitter::bridge
{
/** The helper's end of the audio stream: takes the queued requests in order and puts the
    plugin's output into the ring. See BridgeStreamClient for the hand-off.

    reset() and renderNext() must not run at the same time (the helper holds its plugin lock).
*/
class BridgeStreamServer final
{
public:
    /** Renders numFrames into left/right; midi is in time order. */
    class Source
    {
    public:
        virtual ~Source() = default;
        virtual void render (const ShortMidi* midi, std::uint32_t numMidi,
                             float* left, float* right, std::uint32_t numFrames) = 0;
    };

    explicit BridgeStreamServer (BridgeStream& sharedStream) noexcept : stream (sharedStream) {}

    /** Forgets all queued requests and clears the ring. Only while the client is not
        processing (the "prepare" command). */
    void reset() noexcept;

    /** Renders the oldest request. Returns false if there is none. */
    bool renderNext (Source& source) noexcept;

private:
    BridgeStream& stream;
    float scratch[2][maxBlockFrames] {};

    void writeToRing (std::uint32_t position, const float* left, const float* right, std::uint32_t numFrames) noexcept;
};
} // namespace glitter::bridge
