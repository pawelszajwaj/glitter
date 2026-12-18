#include "bridge/BridgeStreamClient.h"
#include "bridge/BridgeStreamServer.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

namespace glitter
{
namespace
{
using namespace bridge;

/** Stands in for SQ8L: outputs a counter (its frame number, 1, 2, 3...), so every lost,
    repeated or shifted frame shows, and keeps the notes it was given. */
struct CountingSource final : BridgeStreamServer::Source
{
    std::uint32_t next = 1;
    std::vector<ShortMidi> midiSeen;
    std::vector<std::uint32_t> midiFrame;   // frame number of each event

    void render (const ShortMidi* midi, std::uint32_t numMidi, float* left, float* right, std::uint32_t numFrames) override
    {
        for (std::uint32_t i = 0; i < numMidi; ++i)
        {
            midiSeen.push_back (midi[i]);
            midiFrame.push_back (next + midi[i].frame);
        }

        for (std::uint32_t i = 0; i < numFrames; ++i, ++next)
        {
            left[i] = static_cast<float> (next);
            right[i] = -static_cast<float> (next);
        }
    }
};

/** Both ends on one block of "shared" memory, driven step by step. */
struct Rig
{
    std::unique_ptr<BridgeStream> memory = std::make_unique<BridgeStream>();
    BridgeStreamClient client { *memory };
    std::unique_ptr<BridgeStreamServer> server = std::make_unique<BridgeStreamServer> (*memory);
    CountingSource source;
    std::vector<float> left, right;

    void prepare (std::uint32_t blockSize)
    {
        server->reset();
        client.prepare (blockSize, 48000.0);
    }

    bool block (std::uint32_t frames, int note = -1)
    {
        left.assign (frames, 99.0f);
        right.assign (frames, 99.0f);
        client.beginBlock();

        if (note >= 0)
        {
            const std::uint8_t on[] { 0x90, static_cast<std::uint8_t> (note), 100 };
            client.addMidi (0, on, 3);
        }

        const bool queued = client.submit (frames);
        client.readOutput (left.data(), right.data(), frames);
        return queued;
    }

    void serve()    { while (server->renderNext (source)) {} }

    bool isSilent() const
    {
        for (size_t i = 0; i < left.size(); ++i)
            if (left[i] != 0.0f || right[i] != 0.0f)
                return false;

        return true;
    }

    /** The block is first, first + 1, ... (values < 1 stand for the silence before frame 1). */
    bool isCountFrom (std::int64_t first) const
    {
        for (size_t i = 0; i < left.size(); ++i)
        {
            const auto expected = static_cast<float> (juce::jmax<std::int64_t> (0, first + static_cast<std::int64_t> (i)));

            if (left[i] != expected || right[i] != -expected)
                return false;
        }

        return true;
    }
};
} // namespace

class BridgeStreamTests final : public juce::UnitTest
{
public:
    BridgeStreamTests() : juce::UnitTest ("BridgeStream (SQ8L helper)", "Glitter") {}

    void runTest() override
    {
        beginTest ("output is the input delayed by exactly one prepared block");
        {
            Rig rig;
            rig.prepare (128);
            expectEquals (static_cast<int> (rig.client.getLatencyFrames()), 128);

            for (int i = 0; i < 1000; ++i) // also runs round the ring several times
            {
                expect (rig.block (128));
                expect (rig.isCountFrom ((i - 1) * 128 + 1));
                rig.serve();
            }

            expectEquals (static_cast<int> (rig.client.getLateBlocks()), 0);
            expectEquals (static_cast<int> (rig.client.getBlocks()), 1000);
        }

        beginTest ("blocks of changing size keep the same latency");
        {
            Rig rig;
            rig.prepare (480);
            juce::Random random (7);
            std::int64_t position = 0;

            for (int i = 0; i < 2000; ++i)
            {
                const auto frames = static_cast<std::uint32_t> (random.nextInt ({ 1, 481 }));
                rig.block (frames);
                expect (rig.isCountFrom (position - 480 + 1));
                rig.serve();
                position += frames;
            }

            expectEquals (static_cast<int> (rig.client.getLateBlocks()), 0);
        }

        beginTest ("the stream position may wrap round");
        {
            Rig rig;
            const std::uint32_t start = 0u - 1000u;
            rig.memory->submittedFrames = start;
            rig.prepare (128);

            for (int i = 0; i < 50; ++i)
            {
                rig.block (128);
                expect (rig.isCountFrom ((i - 1) * 128 + 1));
                rig.serve();
            }

            expectEquals (static_cast<int> (rig.client.getLateBlocks()), 0);
        }

        beginTest ("a late helper gives silence, then the stream is back in step");
        {
            Rig rig;
            rig.prepare (128);

            for (int i = 0; i < 4; ++i)
            {
                rig.block (128);
                rig.serve();
            }

            rig.block (128);            // block 4 is played from block 3: in time
            expect (rig.isCountFrom (3 * 128 + 1));
            rig.block (128);            // block 4 was not rendered
            expect (rig.isSilent());
            rig.block (128, 60);
            expect (rig.isSilent());
            expectEquals (static_cast<int> (rig.client.getLateBlocks()), 2);

            rig.serve();                // catches up, in order, with the note
            expectEquals (static_cast<int> (rig.source.midiSeen.size()), 1);
            rig.block (128);
            expect (rig.isCountFrom (6 * 128 + 1));
            expectEquals (static_cast<int> (rig.client.getLateBlocks()), 2);
        }

        beginTest ("a dead helper: endless silence, no blocking, bounded queue; afterwards no hanging notes");
        {
            Rig rig;
            rig.prepare (64);
            int queued = 0;

            for (int i = 0; i < 2000; ++i)
                queued += rig.block (64, i == 500 ? 61 : -1) ? 1 : 0;

            expect (rig.isSilent());
            expectEquals (queued, static_cast<int> (numRequestSlots));
            expectEquals (static_cast<int> (rig.client.getDroppedRequests()), 2000 - static_cast<int> (numRequestSlots));

            rig.serve();
            expectEquals (static_cast<int> (rig.source.midiSeen.size()), 0); // note 61 was lost with its block
            rig.block (64, 62);
            rig.serve();

            expectEquals (static_cast<int> (rig.source.midiSeen.size()), 3);
            expectEquals (static_cast<int> (rig.source.midiSeen[0].bytes[1]), 123); // all notes off
            expectEquals (static_cast<int> (rig.source.midiSeen[1].bytes[1]), 64);  // pedal up
            expectEquals (static_cast<int> (rig.source.midiSeen[2].bytes[1]), 62);

            rig.block (64);
            expect (rig.isCountFrom (static_cast<std::int64_t> (numRequestSlots) * 64 + 1));
        }

        beginTest ("the gap left by dropped blocks is silent, never old audio");
        {
            Rig rig;
            rig.prepare (64);

            for (int i = 0; i < 600; ++i)   // fill the whole ring with sound
            {
                rig.block (64);
                rig.serve();
            }

            for (int i = 0; i < 100; ++i)
                rig.block (64);

            rig.serve();                    // only the first 64 of those were queued
            rig.block (64);                 // plays the last dropped block; the helper hasn't got that far
            expect (rig.isSilent());
            rig.serve();

            for (std::uint32_t i = 0; i < 64; ++i)
                expectEquals (rig.memory->ring[0][((700 - 1) * 64 + i) % ringFrames], 0.0f);
        }

        beginTest ("MIDI arrives complete and in order, oversized input is refused safely");
        {
            Rig rig;
            rig.prepare (128);
            rig.client.beginBlock();

            for (std::uint32_t i = 0; i < maxMidiPerRequest + 50; ++i)
            {
                const std::uint8_t bytes[] { 0x90, static_cast<std::uint8_t> (i % 128), static_cast<std::uint8_t> (i / 128) };
                rig.client.addMidi (i / 8, bytes, 3);
            }

            const std::uint8_t sysEx[] { 0xF0, 1, 2, 3, 0xF7 };
            rig.client.addMidi (0, sysEx, 5);
            std::vector<float> l (128), r (128);
            rig.client.submit (128);
            rig.client.readOutput (l.data(), r.data(), 128);
            rig.serve();

            expectEquals (static_cast<int> (rig.source.midiSeen.size()), static_cast<int> (maxMidiPerRequest));

            for (size_t i = 0; i < rig.source.midiSeen.size(); ++i)
            {
                expectEquals (static_cast<int> (rig.source.midiSeen[i].bytes[1] + 128 * rig.source.midiSeen[i].bytes[2]), static_cast<int> (i));
                expectEquals (static_cast<int> (rig.source.midiSeen[i].frame), static_cast<int> (i / 8));
            }

            rig.block (128);    // the overflow could have been a note-off: start clean
            rig.serve();
            expectEquals (static_cast<int> (rig.source.midiSeen[maxMidiPerRequest].bytes[1]), 123);
        }

        beginTest ("preparing again clears queued blocks and old sound, also with another block size");
        {
            Rig rig;
            rig.prepare (128);

            for (int i = 0; i < 20; ++i)
            {
                rig.block (128, 60);

                if (i < 10)
                    rig.serve();
            }

            rig.prepare (256);
            rig.source.midiSeen.clear();
            const auto first = static_cast<std::int64_t> (rig.source.next);

            rig.block (256);
            expect (rig.isSilent());
            rig.serve();
            rig.block (256);
            expect (rig.isCountFrom (first));
            expect (rig.source.midiSeen.empty());
            expectEquals (static_cast<int> (rig.client.getLateBlocks()), 0);
        }

        beginTest ("two blocks back to back: a short wait instead of a gap; a hung helper costs one wait only");
        {
            Rig rig;
            rig.prepare (480);
            rig.block (480);

            std::thread helper ([&] { rig.serve(); });      // answers only once the next block is being asked for
            rig.block (480);
            helper.join();
            rig.serve();

            if (rig.client.getLateBlocks() == 0)            // (a loaded machine may start the thread too late)
                expect (rig.isCountFrom (1));

            const auto waitedBefore = rig.client.getWaitedBlocks();
            const auto start = juce::Time::getMillisecondCounterHiRes();

            for (int i = 0; i < 1000; ++i)                  // nobody answers
                rig.block (480);

            expectEquals (static_cast<int> (rig.client.getWaitedBlocks() - waitedBefore), 1);
            expect (juce::Time::getMillisecondCounterHiRes() - start < 500.0);
        }

        beginTest ("two real threads: whatever is not late is exact");
        {
            Rig rig;
            rig.prepare (64);
            std::atomic<bool> stop { false };
            std::thread helper ([&]
            {
                while (! stop)
                    if (! rig.server->renderNext (rig.source))
                        std::this_thread::yield();
            });

            int wrong = 0, good = 0;

            for (int i = 0; i < 20000; ++i)
            {
                // Like a device: the next block comes only when the last one has been worked on,
                // except now and then, which makes real late blocks.
                if (i % 97 != 0)
                    while (rig.memory->requestsRead.load() != rig.memory->requestsWritten.load())
                        std::this_thread::yield();

                const auto lateBefore = rig.client.getLateBlocks();
                rig.block (64);

                if (rig.client.getLateBlocks() == lateBefore)
                    (rig.isCountFrom ((static_cast<std::int64_t> (i) - 1) * 64 + 1) ? good : wrong)++;
                else if (! rig.isSilent())
                    ++wrong;
            }

            stop = true;
            helper.join();
            expectEquals (wrong, 0);
            expect (good > 19000);
            expectEquals (static_cast<int> (rig.client.getDroppedRequests()), 0);
        }
    }
};

static BridgeStreamTests bridgeStreamTests;
} // namespace glitter
