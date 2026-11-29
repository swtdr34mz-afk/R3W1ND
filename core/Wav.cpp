#include "Wav.h"
#include "Tape.h"   // openFile, seekTo

#include <cstring>

namespace swtd::r3w1nd
{
    namespace
    {
        void put16 (uint8_t* p, uint32_t v) { p[0] = (uint8_t) v; p[1] = (uint8_t) (v >> 8); }
        void put32 (uint8_t* p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t) (v >> (8 * i)); }
        void put64 (uint8_t* p, uint64_t v) { for (int i = 0; i < 8; ++i) p[i] = (uint8_t) (v >> (8 * i)); }

        // RIFF(12) + JUNK or ds64 (8 + 28) + fmt (8 + 16) + data header (8) = 80 bytes.
        void makeHeader (uint8_t* h, int channels, int sampleRate, uint64_t dataBytes)
        {
            const bool rf64 = dataBytes + WavWriter::headerBytes - 8 > 0xFFFFFFFFull;
            std::memset (h, 0, WavWriter::headerBytes);
            std::memcpy (h, rf64 ? "RF64" : "RIFF", 4);
            put32 (h + 4, rf64 ? 0xFFFFFFFFu : (uint32_t) (dataBytes + WavWriter::headerBytes - 8));
            std::memcpy (h + 8, "WAVE", 4);

            std::memcpy (h + 12, rf64 ? "ds64" : "JUNK", 4);
            put32 (h + 16, 28);
            if (rf64)
            {
                put64 (h + 20, dataBytes + WavWriter::headerBytes - 8);   // RIFF size
                put64 (h + 28, dataBytes);                                // data size
                put64 (h + 36, dataBytes / ((uint64_t) channels * 3));    // sample count
            }

            std::memcpy (h + 48, "fmt ", 4);
            put32 (h + 52, 16);
            put16 (h + 56, 1);                                    // PCM
            put16 (h + 58, (uint32_t) channels);
            put32 (h + 60, (uint32_t) sampleRate);
            put32 (h + 64, (uint32_t) (sampleRate * channels * 3));
            put16 (h + 68, (uint32_t) (channels * 3));
            put16 (h + 70, 24);

            std::memcpy (h + 72, "data", 4);
            put32 (h + 76, rf64 ? 0xFFFFFFFFu : (uint32_t) dataBytes);
        }
    }

    WavWriter::~WavWriter() { close(); }

    bool WavWriter::open (const std::string& path, int numChannels, int sr)
    {
        close();
        channels = numChannels;
        dataBytes = 0;
        failed = false;
        file = openFile (path, "wb");
        if (file == nullptr) return false;
        sampleRate = sr;
        uint8_t h[headerBytes];
        makeHeader (h, channels, sampleRate, 0);
        failed = std::fwrite (h, 1, sizeof (h), file) != sizeof (h);
        return ! failed;
    }

    bool WavWriter::write (const uint8_t* bytes, uint32_t n)
    {
        if (file == nullptr || failed) return false;
        const size_t len = (size_t) n * (size_t) channels * 3;
        failed = std::fwrite (bytes, 1, len, file) != len;
        if (! failed) dataBytes += len;
        return ! failed;
    }

    bool WavWriter::close()
    {
        if (file == nullptr) return ! failed;
        if (! failed && (dataBytes & 1) != 0)                  // chunks are padded to an even size
            failed = std::fputc (0, file) == EOF;
        uint8_t h[headerBytes];
        makeHeader (h, channels, sampleRate, dataBytes);
        if (! failed) failed = ! seekTo (file, 0) || std::fwrite (h, 1, sizeof (h), file) != sizeof (h);
        if (std::fclose (file) != 0) failed = true;
        file = nullptr;
        return ! failed;
    }
}
