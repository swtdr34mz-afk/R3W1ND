#pragma once
// A small picture of the whole tape, kept in memory: the peak of every channel for every block of
// about 40 ms. The lanes draw the waveforms from it, and it tells which inputs stayed silent.
// Two bytes per block and channel (peak and RMS): 30 minutes of 16 inputs is 1.4 MB.
//
// Written by the tape thread, read by the interface. Single bytes are written atomically on every
// platform we build for; a lane may show one block that is a moment old, nothing worse.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace swtd::r3w1nd
{
    class Overview
    {
    public:
        static constexpr float floorDb = -72.0f;

        void reset (int numChannels, uint32_t framesPerBlock, uint64_t capacityFrames)
        {
            channels = std::max (1, numChannels);
            blockFrames = std::max<uint32_t> (1, framesPerBlock);
            capacityBlocks = std::max<uint64_t> (1, capacityFrames / blockFrames + 2);
            peaks.assign ((size_t) (capacityBlocks * (uint64_t) channels), 0);
            rmsBytes.assign ((size_t) (capacityBlocks * (uint64_t) channels), 0);
            current.assign ((size_t) channels, 0.0f);
            sumSq.assign ((size_t) channels, 0.0);
            fill = 0;
            blocks.store (0);
        }

        // Tape thread: interleaved frames, in order.
        void add (const float* interleaved, uint32_t frames)
        {
            for (uint32_t f = 0; f < frames; ++f)
            {
                const float* fr = interleaved + (size_t) f * (size_t) channels;
                for (int c = 0; c < channels; ++c)
                {
                    current[(size_t) c] = std::max (current[(size_t) c], std::abs (fr[c]));
                    sumSq[(size_t) c] += (double) fr[c] * (double) fr[c];
                }
                if (++fill == blockFrames) closeBlock();
            }
        }

        void addSilence (uint64_t frames)
        {
            while (frames-- > 0) if (++fill == blockFrames) closeBlock();
        }

        int numChannels() const { return channels; }
        uint32_t framesPerBlock() const { return blockFrames; }
        uint64_t blocksWritten() const { return blocks.load (std::memory_order_acquire); }

        // Peak of block `b` (absolute block index) as 0..1 on a dB scale (0 = -72 dB or less, 1 = 0 dBFS).
        float level (int channel, uint64_t b) const
        {
            const auto written = blocksWritten();
            if (b >= written || written - b >= capacityBlocks) return 0.0f;
            return peaks[(size_t) ((b % capacityBlocks) * (uint64_t) channels + (uint64_t) channel)] / 255.0f;
        }

        // Average level (RMS) of block `b`, same scale as level(): the body of the waveform, where the peaks are its tips.
        float rms (int channel, uint64_t b) const
        {
            const auto written = blocksWritten();
            if (b >= written || written - b >= capacityBlocks) return 0.0f;
            return rmsBytes[(size_t) ((b % capacityBlocks) * (uint64_t) channels + (uint64_t) channel)] / 255.0f;
        }

        // Loudest peak of a channel between two frames, in dBFS (floorDb when nothing is known).
        float peakDb (int channel, uint64_t firstFrame, uint64_t endFrame) const
        {
            float m = 0.0f;
            for (uint64_t b = firstFrame / blockFrames; b * blockFrames < endFrame; ++b) m = std::max (m, level (channel, b));
            return floorDb + m * -floorDb;
        }

        static uint8_t toByte (float peak)
        {
            if (peak <= 0.0f) return 0;
            const float db = 20.0f * std::log10 (peak);
            const float v = (db - floorDb) / -floorDb;
            return (uint8_t) std::lround (std::clamp (v, 0.0f, 1.0f) * 255.0f);
        }

    private:
        void closeBlock()
        {
            const auto b = blocks.load (std::memory_order_relaxed);
            uint8_t* row = peaks.data() + (size_t) ((b % capacityBlocks) * (uint64_t) channels);
            uint8_t* rrow = rmsBytes.data() + (size_t) ((b % capacityBlocks) * (uint64_t) channels);
            for (int c = 0; c < channels; ++c)
            {
                row[c] = toByte (current[(size_t) c]);
                rrow[c] = toByte ((float) std::sqrt (sumSq[(size_t) c] / (double) blockFrames));
                current[(size_t) c] = 0.0f;
                sumSq[(size_t) c] = 0.0;
            }
            fill = 0;
            blocks.store (b + 1, std::memory_order_release);
        }

        int channels = 1;
        uint32_t blockFrames = 1;
        uint64_t capacityBlocks = 1;
        std::vector<uint8_t> peaks, rmsBytes;
        std::vector<float> current;
        std::vector<double> sumSq;
        uint32_t fill = 0;
        std::atomic<uint64_t> blocks { 0 };
    };
}
