#include "audio/StreamCopyBuffer.h"
#include "audio/StreamCopyReader.h"

#include <cmath>
#include <vector>

namespace glitter
{
namespace
{
using audio::StreamCopyBuffer;
using audio::StreamCopyReader;

/** Simulates the two devices: a writer producing writerBlock frames at writerRate (with its
    clock off by writerDrift, e.g. 0.002 = 0.2 % fast) and a reader pulling readerBlock frames
    at readerRate, interleaved in real time order. The writer writes a sine. */
struct DriftSimulation
{
    double writerRate = 48000.0, readerRate = 48000.0, writerDrift = 0.0;
    int writerBlock = 128, readerBlock = 480;
    double sineHz = 440.0;
    float amplitude = 0.5f;

    // Writer stops producing between these times (seconds), to test underruns.
    double gapStart = -1.0, gapEnd = -1.0;
    // Reader stalls between these times, to test resync.
    double stallStart = -1.0, stallEnd = -1.0;

    StreamCopyBuffer buffer;
    StreamCopyReader reader { buffer };

    std::vector<float> outLeft, outRight;    // everything the reader produced
    std::vector<double> outTime;             // time of each reader block start
    std::vector<int> underrunsAtBlock;

    void run (double seconds)
    {
        buffer.allocate (1 << 17);
        buffer.setSourceFormat (writerRate, writerBlock);
        reader.prepare (readerRate, readerBlock);

        std::vector<float> wl ((size_t) writerBlock), wr ((size_t) writerBlock);
        std::vector<float> rl ((size_t) readerBlock), rr ((size_t) readerBlock);
        float* outs[] = { rl.data(), rr.data() };

        const auto writerPeriod = writerBlock / (writerRate * (1.0 + writerDrift));
        const auto readerPeriod = readerBlock / readerRate;
        double nextWrite = 0.0, nextRead = 0.0;
        long long writtenFrames = 0;
        const auto twoPi = juce::MathConstants<double>::twoPi;

        while (nextWrite < seconds || nextRead < seconds)
        {
            if (nextWrite <= nextRead)
            {
                const bool inGap = nextWrite >= gapStart && nextWrite < gapEnd;

                if (! inGap)
                {
                    for (int i = 0; i < writerBlock; ++i)
                    {
                        const auto v = amplitude * (float) std::sin (twoPi * sineHz * (double) (writtenFrames + i) / writerRate);
                        wl[(size_t) i] = v;
                        wr[(size_t) i] = -v;
                    }

                    buffer.write (wl.data(), wr.data(), writerBlock);
                    writtenFrames += writerBlock;
                }

                nextWrite += writerPeriod;
            }
            else
            {
                const bool stalled = nextRead >= stallStart && nextRead < stallEnd;

                if (! stalled)
                {
                    reader.process (outs, 2, readerBlock);
                    outLeft.insert (outLeft.end(), rl.begin(), rl.end());
                    outRight.insert (outRight.end(), rr.begin(), rr.end());
                    outTime.push_back (nextRead);
                    underrunsAtBlock.push_back (reader.getAndResetUnderruns());
                }

                nextRead += readerPeriod;
            }
        }
    }

    /** Largest sample-to-sample jump in [fromSecond, toSecond) of the reader output. */
    float maxStep (double fromSecond, double toSecond) const
    {
        float result = 0.0f;
        const auto from = (size_t) juce::jmax (1.0, fromSecond * readerRate);
        const auto to = (size_t) juce::jmin ((double) outLeft.size(), toSecond * readerRate);

        for (auto i = from; i < to; ++i)
            result = juce::jmax (result, std::abs (outLeft[i] - outLeft[i - 1]), std::abs (outRight[i] - outRight[i - 1]));

        return result;
    }

    int underrunsBetween (double fromSecond, double toSecond) const
    {
        int count = 0;

        for (size_t b = 0; b < outTime.size(); ++b)
            if (outTime[b] >= fromSecond && outTime[b] < toSecond)
                count += underrunsAtBlock[b];

        return count;
    }

    /** A sine of sineHz at amplitude A changes by at most 2 pi f A / fs per sample. */
    float cleanStepLimit() const
    {
        return (float) (juce::MathConstants<double>::twoPi * sineHz * amplitude / readerRate) * 1.2f + 1.0e-4f;
    }
};
} // namespace

class StreamCopyTests final : public juce::UnitTest
{
public:
    StreamCopyTests() : juce::UnitTest ("Stream copy (ring buffer, drift)", "Glitter") {}

    void runTest() override
    {
        beginTest ("Ring buffer: FIFO order, wrap-around, overflow drops whole blocks");
        {
            StreamCopyBuffer buffer;
            buffer.allocate (100);
            expectEquals (buffer.getCapacity(), 128);
            expectEquals (buffer.getNumReady(), 0);

            std::vector<float> l (50), r (50);
            int nextValue = 0, nextExpected = 0;

            for (int round = 0; round < 40; ++round) // wraps many times
            {
                for (int i = 0; i < 50; ++i)
                {
                    l[(size_t) i] = (float) nextValue;
                    r[(size_t) i] = (float) -nextValue;
                    ++nextValue;
                }

                expect (buffer.write (l.data(), r.data(), 50));
                expectEquals (buffer.getNumReady(), 50);

                bool inOrder = true;

                for (int i = 0; i < 50; ++i)
                {
                    inOrder = inOrder && buffer.getSample (0, i) == (float) (nextExpected + i)
                                      && buffer.getSample (1, i) == (float) -(nextExpected + i);
                }

                expect (inOrder);
                buffer.advance (50);
                nextExpected += 50;
            }

            // Fill: 2 x 50 fits, a third block doesn't and is dropped entirely.
            expect (buffer.write (l.data(), r.data(), 50));
            expect (buffer.write (l.data(), r.data(), 50));
            expect (! buffer.write (l.data(), r.data(), 50));
            expectEquals (buffer.getNumReady(), 100);
            expectEquals ((int) buffer.getNumDroppedFrames(), 50);

            buffer.advance (100);
            expect (buffer.writeSilence (20));
            expectEquals (buffer.getSample (0, 0), 0.0f);
            expectEquals (buffer.getSample (1, 19), 0.0f);

            // Mono writer: right = left.
            buffer.advance (20);
            expect (buffer.write (l.data(), nullptr, 10));
            expectEquals (buffer.getSample (1, 3), l[3]);
        }

        beginTest ("Reader: silence before data, never garbage");
        {
            StreamCopyBuffer buffer;
            StreamCopyReader reader (buffer);
            float l[256], r[256];
            float* outs[] = { l, r };
            juce::FloatVectorOperations::fill (l, 123.0f, 256);
            juce::FloatVectorOperations::fill (r, 123.0f, 256);

            reader.process (outs, 2, 256); // not allocated, no source format
            expect (juce::FloatVectorOperations::findMinAndMax (l, 256) == juce::Range<float> (0.0f, 0.0f));

            buffer.allocate (4096);
            buffer.setSourceFormat (48000.0, 128);
            reader.prepare (48000.0, 256);
            std::vector<float> ones (128, 1.0f);
            buffer.write (ones.data(), ones.data(), 128); // below target: still silence
            reader.process (outs, 2, 256);
            expect (juce::FloatVectorOperations::findMinAndMax (r, 256) == juce::Range<float> (0.0f, 0.0f));
            expect (! reader.isRunning());
        }

        const auto checkSteady = [this] (DriftSimulation& sim, const juce::String& label)
        {
            sim.run (60.0);
            const auto steps = sim.maxStep (1.0, 60.0);
            logMessage (label + ": max step " + juce::String (steps, 5) + " (limit " + juce::String (sim.cleanStepLimit(), 5)
                        + "), fill " + juce::String (sim.reader.getFillMs(), 1) + " ms, correction "
                        + juce::String (sim.reader.getCorrection() * 1.0e6, 0) + " ppm, dropped "
                        + juce::String ((int) sim.buffer.getNumDroppedFrames()));
            expectEquals (sim.underrunsBetween (1.0, 60.0), 0, label + ": underruns after warm-up");
            expectEquals ((int) sim.buffer.getNumDroppedFrames(), 0, label + ": overflow drops");
            expectEquals (sim.reader.getAndResetResyncs(), 0, label + ": resyncs");
            expect (steps < sim.cleanStepLimit(), label + ": no clicks (sample steps stay within a clean sine's)");
            expect (sim.reader.getFillMs() > 15.0 && sim.reader.getFillMs() < 60.0, label + ": fill stays near the target");
            expect (sim.reader.getAndResetPeak() > 0.4f, label + ": signal comes through");
        };

        beginTest ("Drift: same rates, clocks 0.2 % apart either way, no clicks or underruns");
        {
            DriftSimulation same;
            checkSteady (same, "same clock");

            DriftSimulation fast;
            fast.writerDrift = 0.002;
            checkSteady (fast, "writer 0.2 % fast");

            DriftSimulation slow;
            slow.writerDrift = -0.002;
            checkSteady (slow, "writer 0.2 % slow");
        }

        beginTest ("Different rates and block sizes (ASIO 44.1 k / 64 -> WASAPI 48 k / 441)");
        {
            DriftSimulation sim;
            sim.writerRate = 44100.0;
            sim.writerBlock = 64;
            sim.readerRate = 48000.0;
            sim.readerBlock = 441;
            sim.writerDrift = 0.0005;
            checkSteady (sim, "44.1k -> 48k");

            // Pitch preserved: count zero crossings of the output over 10 s.
            int crossings = 0;
            const auto from = (size_t) (20.0 * sim.readerRate), to = (size_t) (30.0 * sim.readerRate);

            for (auto i = from + 1; i < to; ++i)
                if ((sim.outLeft[i - 1] < 0.0f) != (sim.outLeft[i] < 0.0f))
                    ++crossings;

            const auto measuredHz = crossings / 2.0 / 10.0;
            logMessage ("44.1k -> 48k: output " + juce::String (measuredHz, 2) + " Hz for a 440 Hz input");
            expectWithinAbsoluteError (measuredHz, 440.0, 440.0 * 0.006);
        }

        beginTest ("Underrun: fades to exact silence, then recovers with a fade-in");
        {
            DriftSimulation sim;
            sim.gapStart = 5.0;
            sim.gapEnd = 6.0;
            sim.run (10.0);

            expect (sim.underrunsBetween (4.9, 6.2) >= 1, "underrun reported");
            expectEquals (sim.underrunsBetween (7.0, 10.0), 0, "no underruns after recovery");

            // Well inside the gap the output is exactly zero.
            bool silent = true;
            for (auto i = (size_t) (5.3 * 48000.0); i < (size_t) (5.9 * 48000.0); ++i)
                silent = silent && sim.outLeft[i] == 0.0f && sim.outRight[i] == 0.0f;

            expect (silent, "silence during the gap");
            expect (sim.maxStep (1.0, 10.0) < sim.cleanStepLimit() * 2.5f, "no hard click at the gap edges");

            bool finite = true;
            for (auto v : sim.outLeft)
                finite = finite && std::isfinite (v) && std::abs (v) <= 0.5001f;

            expect (finite, "never garbage");
        }

        beginTest ("Reader stalled: resync brings the fill back to target");
        {
            DriftSimulation sim;
            sim.stallStart = 3.0;
            sim.stallEnd = 4.0; // writer keeps going: ~1 s piles up
            sim.run (10.0);

            expect (sim.reader.getAndResetResyncs() >= 1, "resync happened");
            expectEquals (sim.underrunsBetween (4.5, 10.0), 0);
            expect (sim.reader.getFillMs() < 60.0, "fill back near target, latency not stuck at 1 s");
            expect (sim.maxStep (5.0, 10.0) < sim.cleanStepLimit(), "clean after resync");
        }

        beginTest ("Gain: 0.5 halves the copy");
        {
            DriftSimulation sim;
            sim.reader.setGain (0.5f);
            sim.run (3.0);
            sim.reader.getAndResetPeak();

            float peak = 0.0f;
            for (auto i = (size_t) (2.0 * 48000.0); i < sim.outLeft.size(); ++i)
                peak = juce::jmax (peak, std::abs (sim.outLeft[i]));

            expectWithinAbsoluteError (peak, 0.25f, 0.01f);
        }
    }
};

static StreamCopyTests streamCopyTests;
} // namespace glitter
