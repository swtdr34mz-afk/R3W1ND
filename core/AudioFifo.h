#pragma once
// Lock-free single-producer / single-consumer FIFO for interleaved audio frames.
// Producer: the audio driver's thread (never blocks, never allocates).
// Consumer: the tape thread that writes to disk.
// When the disk stalls and the FIFO runs full, the frames that did not fit are counted, and the
// tape thread later writes the same number of silent frames, so the timeline never shifts.

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <vector>

namespace swtd::r3w1nd
{
    class AudioFifo
    {
    public:
        AudioFifo (int numChannels, uint32_t minFrames)
            : channels (std::max (1, numChannels))
        {
            uint32_t cap = 1;
            while (cap < minFrames) cap <<= 1;
            capacity = cap;
            mask = cap - 1;
            data.assign ((size_t) capacity * (size_t) channels, 0.0f);
        }

        int numChannels() const noexcept { return channels; }
        uint32_t capacityFrames() const noexcept { return capacity; }

        // Producer. `in` holds `numIn` channel pointers (may be null = silence); missing channels are silent.
        void push (const float* const* in, int numIn, int frames) noexcept
        {
            const auto w = writePos.load (std::memory_order_relaxed);
            const auto r = readPos.load (std::memory_order_acquire);
            const auto space = (uint32_t) (capacity - (w - r));
            const auto n = (uint32_t) std::min<uint64_t> ((uint64_t) frames, space);

            for (uint32_t f = 0; f < n; ++f)
            {
                float* dst = data.data() + (size_t) ((w + f) & mask) * (size_t) channels;
                for (int c = 0; c < channels; ++c)
                    dst[c] = (c < numIn && in[c] != nullptr) ? in[c][f] : 0.0f;
            }
            writePos.store (w + n, std::memory_order_release);
            if (n < (uint32_t) frames)
                dropped.fetch_add ((uint64_t) frames - n, std::memory_order_relaxed);
        }

        // Consumer. Copies up to `maxFrames` interleaved frames into `out`, returns the frame count.
        uint32_t pop (float* out, uint32_t maxFrames) noexcept
        {
            const auto r = readPos.load (std::memory_order_relaxed);
            const auto w = writePos.load (std::memory_order_acquire);
            const auto n = (uint32_t) std::min<uint64_t> (w - r, maxFrames);
            for (uint32_t f = 0; f < n; ++f)
                std::memcpy (out + (size_t) f * (size_t) channels,
                             data.data() + (size_t) ((r + f) & mask) * (size_t) channels,
                             sizeof (float) * (size_t) channels);
            readPos.store (r + n, std::memory_order_release);
            return n;
        }

        uint32_t available() const noexcept
        {
            return (uint32_t) (writePos.load (std::memory_order_acquire) - readPos.load (std::memory_order_relaxed));
        }

        // Consumer: frames lost since the last call (the FIFO was full).
        uint64_t takeDropped() noexcept { return dropped.exchange (0, std::memory_order_relaxed); }

    private:
        int channels;
        uint32_t capacity = 0, mask = 0;
        std::vector<float> data;
        std::atomic<uint64_t> writePos { 0 }, readPos { 0 }, dropped { 0 };
    };
}
