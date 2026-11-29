#include "Tape.h"

#include <algorithm>
#include <cstring>

#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <io.h>
 #include <windows.h>
#else
 #include <sys/types.h>
 #include <unistd.h>
#endif

namespace swtd::r3w1nd
{
    namespace
    {
        constexpr char magic[8] = { 'R', '3', 'W', '1', 'N', 'D', 'T', '1' };

        void put32 (uint8_t* p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t) (v >> (8 * i)); }
        void put64 (uint8_t* p, uint64_t v) { for (int i = 0; i < 8; ++i) p[i] = (uint8_t) (v >> (8 * i)); }
        uint32_t get32 (const uint8_t* p) { uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= (uint32_t) p[i] << (8 * i); return v; }
        uint64_t get64 (const uint8_t* p) { uint64_t v = 0; for (int i = 0; i < 8; ++i) v |= (uint64_t) p[i] << (8 * i); return v; }

        bool writeHeader (std::FILE* f, const TapeInfo& t, bool clean)
        {
            uint8_t h[TapeInfo::headerBytes] {};
            std::memcpy (h, magic, 8);
            put32 (h + 8, 1);                              // version
            put32 (h + 12, (uint32_t) t.channels);
            put32 (h + 16, (uint32_t) t.sampleRate);
            put32 (h + 20, 3);                             // bytes per sample
            put64 (h + 24, t.capacityFrames);
            put64 (h + 32, t.totalFrames);
            put64 (h + 40, (uint64_t) t.startUnixMs);
            put32 (h + 48, clean ? 1u : 0u);
            if (! seekTo (f, 0)) return false;
            if (std::fwrite (h, 1, sizeof (h), f) != sizeof (h)) return false;
            return std::fflush (f) == 0;
        }

        bool growTo (std::FILE* f, uint64_t size)
        {
            std::fflush (f);
           #if defined (_WIN32)
            return _chsize_s (_fileno (f), (long long) size) == 0;
           #else
            return ftruncate (fileno (f), (off_t) size) == 0;
           #endif
        }
    }

    std::FILE* openFile (const std::string& path, const char* mode)
    {
       #if defined (_WIN32)
        // UTF-8 path → wide path, so folders with umlauts or Cyrillic work.
        auto widen = [] (const std::string& s)
        {
            const int n = MultiByteToWideChar (CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
            std::wstring w ((size_t) std::max (0, n), L'\0');
            if (n > 0) MultiByteToWideChar (CP_UTF8, 0, s.c_str(), -1, w.data(), n);
            if (! w.empty() && w.back() == L'\0') w.pop_back();
            return w;
        };
        return _wfopen (widen (path).c_str(), widen (mode).c_str());
       #else
        return std::fopen (path.c_str(), mode);
       #endif
    }

    bool seekTo (std::FILE* f, uint64_t offset)
    {
       #if defined (_WIN32)
        return _fseeki64 (f, (long long) offset, SEEK_SET) == 0;
       #else
        return fseeko (f, (off_t) offset, SEEK_SET) == 0;
       #endif
    }

    // ---------------------------------------------------------------------------------------

    TapeWriter::~TapeWriter() { close(); }

    bool TapeWriter::create (const std::string& path, int channels, int sampleRate, uint64_t capacityFrames,
                             int64_t startUnixMs, std::string& error)
    {
        close();
        if (channels < 1 || sampleRate < 1 || capacityFrames < 1) { error = "invalid tape format"; return false; }

        file = openFile (path, "w+b");
        if (file == nullptr) { error = "cannot create " + path; return false; }

        filePath = path;
        tape = {};
        tape.channels = channels;
        tape.sampleRate = sampleRate;
        tape.capacityFrames = capacityFrames;
        tape.startUnixMs = startUnixMs;
        live.store (0);

        if (! writeHeader (file, tape, false) || ! growTo (file, tape.bytesOnDisk()))
        {
            error = "not enough space for the tape (" + std::to_string (tape.bytesOnDisk() / (1024 * 1024)) + " MB)";
            close();
            std::remove (path.c_str());
            return false;
        }
        return true;
    }

    void TapeWriter::close()
    {
        if (file == nullptr) return;
        flushHeader (true);
        std::fclose (file);
        file = nullptr;
    }

    bool TapeWriter::writeBytes (const uint8_t* bytes, uint32_t frames)
    {
        const uint64_t frameBytes = (uint64_t) tape.channels * 3;
        while (frames > 0)
        {
            const uint64_t slot = tape.totalFrames % tape.capacityFrames;
            const uint32_t run = (uint32_t) std::min<uint64_t> (frames, tape.capacityFrames - slot);
            if (! seekTo (file, TapeInfo::headerBytes + slot * frameBytes)) return false;
            if (std::fwrite (bytes, 1, (size_t) (run * frameBytes), file) != (size_t) (run * frameBytes)) return false;
            bytes += run * frameBytes;
            frames -= run;
            tape.totalFrames += run;
        }
        const bool ok = std::fflush (file) == 0;   // the reader uses its own handle: nothing may stay in our buffer
        live.store (tape.totalFrames, std::memory_order_release);
        return ok;
    }

    bool TapeWriter::write (const float* interleaved, uint32_t frames)
    {
        if (file == nullptr) return false;
        const size_t samples = (size_t) frames * (size_t) tape.channels;
        scratch.resize (samples * 3);
        for (size_t i = 0; i < samples; ++i) writeInt24 (scratch.data() + i * 3, interleaved[i]);
        return writeBytes (scratch.data(), frames);
    }

    bool TapeWriter::writeSilence (uint64_t frames)
    {
        if (file == nullptr) return false;
        const uint32_t chunk = 4096;
        scratch.assign ((size_t) chunk * (size_t) tape.channels * 3, 0);
        while (frames > 0)
        {
            const auto n = (uint32_t) std::min<uint64_t> (frames, chunk);
            if (! writeBytes (scratch.data(), n)) return false;
            frames -= n;
        }
        return true;
    }

    bool TapeWriter::flushHeader (bool clean)
    {
        if (file == nullptr) return false;
        tape.cleanClose = clean;
        return writeHeader (file, tape, clean);
    }

    // ---------------------------------------------------------------------------------------

    TapeReader::~TapeReader() { close(); }

    void TapeReader::close()
    {
        if (file != nullptr) std::fclose (file);
        file = nullptr;
    }

    bool TapeReader::readHeader (std::FILE* f, TapeInfo& t)
    {
        uint8_t h[TapeInfo::headerBytes] {};
        if (! seekTo (f, 0) || std::fread (h, 1, sizeof (h), f) != sizeof (h)) return false;
        if (std::memcmp (h, magic, 8) != 0 || get32 (h + 8) != 1 || get32 (h + 20) != 3) return false;
        t.channels = (int) get32 (h + 12);
        t.sampleRate = (int) get32 (h + 16);
        t.capacityFrames = get64 (h + 24);
        t.totalFrames = get64 (h + 32);
        t.startUnixMs = (int64_t) get64 (h + 40);
        t.cleanClose = get32 (h + 48) == 1;
        return t.channels > 0 && t.channels <= 256 && t.sampleRate > 0 && t.capacityFrames > 0;
    }

    bool TapeReader::open (const std::string& path, std::string& error)
    {
        close();
        file = openFile (path, "rb");
        if (file == nullptr) { error = "cannot open " + path; return false; }
        if (! readHeader (file, tape)) { error = "not a R3W1ND tape"; close(); return false; }
        return true;
    }

    bool TapeReader::readRaw (uint64_t first, uint32_t frames, std::vector<uint8_t>& out)
    {
        const uint64_t frameBytes = (uint64_t) tape.channels * 3;
        out.resize ((size_t) (frames * frameBytes));
        if (file == nullptr || first + frames > tape.totalFrames || first < tape.oldestFrame()) return false;

        uint8_t* dst = out.data();
        while (frames > 0)
        {
            const uint64_t slot = first % tape.capacityFrames;
            const uint32_t run = (uint32_t) std::min<uint64_t> (frames, tape.capacityFrames - slot);
            if (! seekTo (file, TapeInfo::headerBytes + slot * frameBytes)) return false;
            if (std::fread (dst, 1, (size_t) (run * frameBytes), file) != (size_t) (run * frameBytes)) return false;
            dst += run * frameBytes;
            first += run;
            frames -= run;
        }
        return true;
    }
}
