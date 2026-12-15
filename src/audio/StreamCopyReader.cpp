#include "StreamCopyReader.h"

#include <cmath>

namespace glitter::audio
{
double StreamCopyReader::computeTargetFrames (double sourceRate, int sourceBlock, double step, int deviceBlockSize) noexcept
{
    const auto fromTime = targetMs * 0.001 * sourceRate;
    const auto fromBlocks = 2.0 * juce::jmax (0, sourceBlock) + 2.0 * juce::jmax (0, deviceBlockSize) * step;
    return juce::jmax (fromTime, fromBlocks, 8.0);
}

void StreamCopyReader::prepare (double deviceSampleRate, int deviceBlockSize) noexcept
{
    deviceRate = deviceSampleRate > 0.0 ? deviceSampleRate : 48000.0;
    deviceBlock = juce::jmax (1, deviceBlockSize);
    state = State::waiting;
    position = 0.0;
    smoothedFill = 0.0;
    envelope = 0.0;
    envelopeTarget = 0.0;
    jumpPending = false;
    lastOut[0] = lastOut[1] = 0.0f;
    tailGain = 0.0;
    currentGain = gain.load (std::memory_order_relaxed);
    running.store (false, std::memory_order_relaxed);

    // Drop whatever is left from an earlier session (the reader owns the read position).
    if (buffer.isAllocated())
        buffer.advance (buffer.getNumReady());
}

void StreamCopyReader::process (float* const* outputs, int numOutputChannels, int numFrames) noexcept
{
    if (numFrames <= 0)
        return;

    float* left = numOutputChannels > 0 ? outputs[0] : nullptr;
    float* right = numOutputChannels > 1 ? outputs[1] : nullptr;

    for (int ch = 2; ch < numOutputChannels; ++ch)
        if (outputs[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputs[ch], numFrames);

    const auto emit = [&] (int i, float l, float r) noexcept
    {
        if (right != nullptr)
        {
            if (left != nullptr)
                left[i] = l;

            right[i] = r;
        }
        else if (left != nullptr)
        {
            left[i] = 0.5f * (l + r);
        }
    };

    const auto emitTail = [&] (int from) noexcept
    {
        for (int i = from; i < numFrames; ++i)
        {
            const auto t = static_cast<float> (tailGain);
            emit (i, lastOut[0] * t, lastOut[1] * t);
            tailGain = juce::jmax (0.0, tailGain - 1.0 / fadeFrames);
        }

        if (tailGain <= 0.0)
            lastOut[0] = lastOut[1] = 0.0f;
    };

    const auto sourceRate = buffer.getSourceRate();

    if (sourceRate <= 0.0 || ! buffer.isAllocated())
    {
        emitTail (0);
        return;
    }

    const auto baseStep = sourceRate / deviceRate;
    const auto maxTarget = buffer.getCapacity() / 4.0;
    const auto target = juce::jmin (maxTarget, computeTargetFrames (sourceRate, buffer.getSourceBlockSize(), baseStep, numFrames));
    auto available = buffer.getNumReady();

    if (state == State::waiting)
    {
        if (available < target)
        {
            emitTail (0);
            return;
        }

        // Start (or restart after an underrun) exactly at the target fill, fading in.
        const auto excess = available - static_cast<int> (target);
        buffer.advance (excess);
        available -= excess;
        position = 0.0;
        smoothedFill = available;
        envelope = 0.0;
        envelopeTarget = 1.0;
        jumpPending = false;
        state = State::running;
        running.store (true, std::memory_order_relaxed);
    }

    // Drift: steer the (low-passed) fill towards the target with a small speed correction.
    const auto alpha = 1.0 - std::exp (-(numFrames / deviceRate) / fillSmoothingSeconds);
    smoothedFill += alpha * (available - smoothedFill);
    const auto error = (smoothedFill - target) / target;
    const auto correction = juce::jlimit (-maxCorrection, maxCorrection, error * correctionPerUnitError);
    const auto step = baseStep * (1.0 + correction);

    fillMs.store (smoothedFill * 1000.0 / sourceRate, std::memory_order_relaxed);
    correctionOut.store (correction, std::memory_order_relaxed);

    // Far too much buffered (we were stalled, or a burst arrived): fade out, drop, fade in.
    if (! jumpPending && available > 3.0 * target + numFrames * baseStep)
    {
        jumpPending = true;
        envelopeTarget = 0.0;
    }

    const auto targetGain = gain.load (std::memory_order_relaxed);
    const auto gainStep = (targetGain - currentGain) / static_cast<float> (numFrames);
    const auto envStep = 1.0 / fadeFrames;
    float blockPeak = 0.0f;
    int i = 0;

    for (; i < numFrames; ++i)
    {
        const auto index = static_cast<int> (position);

        if (index + 1 >= available)
            break; // underrun

        const auto frac = static_cast<float> (position - index);
        const auto l0 = buffer.getSample (0, index), l1 = buffer.getSample (0, index + 1);
        const auto r0 = buffer.getSample (1, index), r1 = buffer.getSample (1, index + 1);

        if (envelope < envelopeTarget)
            envelope = juce::jmin (envelopeTarget, envelope + envStep);
        else if (envelope > envelopeTarget)
            envelope = juce::jmax (envelopeTarget, envelope - envStep);

        currentGain += gainStep;
        const auto g = currentGain * static_cast<float> (envelope);
        const auto l = (l0 + (l1 - l0) * frac) * g;
        const auto r = (r0 + (r1 - r0) * frac) * g;

        emit (i, l, r);
        lastOut[0] = l;
        lastOut[1] = r;
        blockPeak = juce::jmax (blockPeak, std::abs (l), std::abs (r));

        position += step;

        if (jumpPending && envelope <= 0.0)
        {
            // Silent now: skip ahead so the fill is back at the target.
            const auto excess = (available - static_cast<int> (position)) - static_cast<int> (target);

            if (excess > 0)
                position += excess;

            jumpPending = false;
            envelopeTarget = 1.0;
            resyncs.fetch_add (1, std::memory_order_relaxed);
        }
    }

    currentGain = targetGain;

    const auto consumed = juce::jmin (static_cast<int> (position), available);
    buffer.advance (consumed);
    position -= consumed;

    if (i < numFrames)
    {
        underruns.fetch_add (1, std::memory_order_relaxed);
        state = State::waiting;
        running.store (false, std::memory_order_relaxed);
        position = 0.0;
        tailGain = 1.0;
        emitTail (i);
    }

    auto previous = peak.load (std::memory_order_relaxed);
    while (blockPeak > previous && ! peak.compare_exchange_weak (previous, blockPeak, std::memory_order_relaxed))
    {
    }
}
} // namespace glitter::audio
