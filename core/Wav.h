#pragma once
// Streaming WAV writer: 24-bit PCM, mono or stereo. Files that grow past 4 GB switch to RF64
// on close (a 'JUNK' chunk reserves the room for the 'ds64' chunk), so long takes never break.

#include <cstdint>
#include <cstdio>
#include <string>

namespace swtd::r3w1nd
{
    class WavWriter
    {
    public:
        ~WavWriter();
        bool open (const std::string& path, int channels, int sampleRate);
        bool write (const uint8_t* int24Interleaved, uint32_t frames);   // `channels` × 3 bytes per frame
        bool close();                                                    // patches the sizes
        uint64_t frames() const { return dataBytes / ((uint64_t) channels * 3); }

        static constexpr uint64_t headerBytes = 12 + 36 + 24 + 8;   // RIFF, JUNK/ds64, fmt, data header

    private:
        std::FILE* file = nullptr;
        int channels = 1, sampleRate = 48000;
        uint64_t dataBytes = 0;
        bool failed = false;
    };
}
