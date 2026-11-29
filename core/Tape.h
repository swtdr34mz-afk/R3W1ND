#pragma once
// The tape: a fixed-size ring file on disk that always holds the last N minutes of every input.
//
// Layout: a 128-byte header, then interleaved frames, 24-bit little-endian PCM (the same bytes a WAV
// file uses, so saving is a plain copy). Frame k of the recording lives at slot k % capacity.
// The header keeps the total number of frames ever written and the wall-clock time of frame 0, so a
// tape left behind by a crash (or a forgotten save before quitting) can be read again on the next start.
//
// Plain C++17, no JUCE: tested on its own (tests/CoreTests.cpp).

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace swtd::r3w1nd
{
    struct TapeInfo
    {
        int channels = 0;
        int sampleRate = 0;
        uint64_t capacityFrames = 0;
        uint64_t totalFrames = 0;      // frames ever written; the tape holds the last min(total, capacity)
        int64_t startUnixMs = 0;       // wall clock of frame 0
        bool cleanClose = false;

        uint64_t oldestFrame() const { return totalFrames > capacityFrames ? totalFrames - capacityFrames : 0; }
        uint64_t heldFrames() const  { return totalFrames - oldestFrame(); }
        double heldSeconds() const   { return sampleRate > 0 ? (double) heldFrames() / sampleRate : 0.0; }
        int64_t unixMsOf (uint64_t frame) const
        {
            return startUnixMs + (sampleRate > 0 ? (int64_t) ((double) frame * 1000.0 / sampleRate) : 0);
        }
        uint64_t bytesOnDisk() const { return headerBytes + capacityFrames * (uint64_t) channels * 3; }

        static constexpr uint64_t headerBytes = 128;
    };

    // Opens a file for reading and writing with 64-bit offsets on every platform.
    std::FILE* openFile (const std::string& path, const char* mode);
    bool seekTo (std::FILE*, uint64_t offset);

    // Writer side: one thread only.
    class TapeWriter
    {
    public:
        TapeWriter() = default;
        ~TapeWriter();
        TapeWriter (const TapeWriter&) = delete;
        TapeWriter& operator= (const TapeWriter&) = delete;

        // Creates (or replaces) the tape file. The file is grown to full size right away, so a full disk
        // shows up now and not in the middle of a show.
        bool create (const std::string& path, int channels, int sampleRate, uint64_t capacityFrames,
                     int64_t startUnixMs, std::string& error);
        void close();
        bool isOpen() const { return file != nullptr; }

        // Interleaved float frames, `channels` per frame.
        bool write (const float* interleaved, uint32_t frames);
        bool writeSilence (uint64_t frames);

        // Stores the frame count in the header (call about once a second; also done by close()).
        bool flushHeader (bool clean = false);

        const TapeInfo& info() const { return tape; }   // writer thread only
        uint64_t totalFrames() const { return live.load (std::memory_order_acquire); }   // any thread
        const std::string& path() const { return filePath; }

    private:
        bool writeBytes (const uint8_t* bytes, uint32_t frames);

        std::FILE* file = nullptr;
        std::string filePath;
        TapeInfo tape;
        std::atomic<uint64_t> live { 0 };
        std::vector<uint8_t> scratch;
    };

    // Reader side: any thread, its own file handle.
    class TapeReader
    {
    public:
        ~TapeReader();
        bool open (const std::string& path, std::string& error);
        void close();
        const TapeInfo& info() const { return tape; }

        // Raw 24-bit interleaved bytes of frames [first, first + frames). The frames must still be on the
        // tape (first >= oldestFrame of the *live* total, which the caller checks).
        bool readRaw (uint64_t first, uint32_t frames, std::vector<uint8_t>& out);

        // Overrides the frame count read from the header (the writer is still running and is ahead).
        void setTotalFrames (uint64_t t) { tape.totalFrames = t; }

        static bool readHeader (std::FILE*, TapeInfo&);

    private:
        std::FILE* file = nullptr;
        TapeInfo tape;
    };

    // 24-bit helpers.
    inline int32_t readInt24 (const uint8_t* p)
    {
        int32_t v = (int32_t) p[0] | ((int32_t) p[1] << 8) | ((int32_t) p[2] << 16);
        return (v & 0x800000) ? v - 0x1000000 : v;
    }

    inline void writeInt24 (uint8_t* p, float x)
    {
        const float c = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
        int32_t v = (int32_t) (c * 8388607.0f + (c >= 0 ? 0.5f : -0.5f));
        p[0] = (uint8_t) (v & 0xff);
        p[1] = (uint8_t) ((v >> 8) & 0xff);
        p[2] = (uint8_t) ((v >> 16) & 0xff);
    }
}
