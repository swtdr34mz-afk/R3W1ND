// Core tests: the tape, the overview, WAV files and saving. Plain C++, no JUCE.

#include "AudioFifo.h"
#include "Export.h"
#include "Overview.h"
#include "Tape.h"
#include "Wav.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using namespace swtd::r3w1nd;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static fs::path tmpDir()
{
    auto d = fs::temp_directory_path() / ("r3w1nd-tests-" + std::to_string (std::rand()));
    fs::create_directories (d);
    return d;
}

static std::vector<uint8_t> readAll (const fs::path& p)
{
    std::vector<uint8_t> v;
    if (auto* f = std::fopen (p.string().c_str(), "rb"))
    {
        uint8_t buf[65536];
        size_t n;
        while ((n = std::fread (buf, 1, sizeof (buf), f)) > 0) v.insert (v.end(), buf, buf + n);
        std::fclose (f);
    }
    return v;
}

static uint32_t le32 (const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t) p[3] << 24); }

// Channel c at frame k carries a ramp that encodes both, so every sample can be checked after the copy.
static float marker (int c, uint64_t k) { return (float) ((int64_t) ((k * 7 + (uint64_t) c * 1000) % 20000) - 10000) / 16384.0f; }

static void testInt24()
{
    uint8_t b[3];
    for (float x : { 0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 2.0f, -3.0f, 1e-6f })
    {
        writeInt24 (b, x);
        const float back = (float) readInt24 (b) / 8388607.0f;
        CHECK (std::abs (back - std::clamp (x, -1.0f, 1.0f)) < 1.0f / 8388607.0f + 1e-7f);
    }
}

static void testFifo()
{
    AudioFifo fifo (3, 100);   // rounds to 128 frames
    CHECK (fifo.capacityFrames() == 128);
    std::vector<float> a (200), b (200);
    for (int i = 0; i < 200; ++i) { a[(size_t) i] = (float) i; b[(size_t) i] = (float) -i; }
    const float* in[2] = { a.data(), b.data() };    // only two channels given: the third is silent
    fifo.push (in, 2, 200);                          // 72 frames do not fit
    CHECK (fifo.available() == 128);
    CHECK (fifo.takeDropped() == 72);
    CHECK (fifo.takeDropped() == 0);
    std::vector<float> out (128 * 3);
    CHECK (fifo.pop (out.data(), 1000) == 128);
    CHECK (out[0] == 0.0f && out[3] == 1.0f && out[4] == -1.0f && out[5] == 0.0f && out[127 * 3] == 127.0f);
}

static void testTapeWrap (const fs::path& dir)
{
    const std::string path = (dir / "wrap.tape").string();
    TapeWriter w;
    std::string err;
    CHECK (w.create (path, 2, 1000, 1000, 1700000000000LL, err));
    CHECK (fs::file_size (path) == TapeInfo::headerBytes + 1000 * 2 * 3);

    // 2600 frames in odd chunks, so the ring wraps twice and chunks cross the end.
    std::vector<float> buf;
    uint64_t k = 0;
    for (uint32_t chunk : { 333u, 777u, 1u, 999u, 490u })
    {
        buf.resize (chunk * 2);
        for (uint32_t f = 0; f < chunk; ++f, ++k) { buf[f * 2] = marker (0, k); buf[f * 2 + 1] = marker (1, k); }
        CHECK (w.write (buf.data(), chunk));
    }
    CHECK (w.totalFrames() == 2600);
    CHECK (w.flushHeader());

    TapeReader r;
    CHECK (r.open (path, err));
    CHECK (r.info().totalFrames == 2600 && r.info().oldestFrame() == 1600 && r.info().heldFrames() == 1000);
    CHECK (r.info().unixMsOf (1000) == 1700000001000LL);

    std::vector<uint8_t> raw;
    CHECK (! r.readRaw (1599, 10, raw));             // gone already
    CHECK (! r.readRaw (2595, 10, raw));             // not written yet
    CHECK (r.readRaw (1600, 1000, raw));
    bool same = true;
    for (uint64_t f = 0; f < 1000; ++f)
        for (int c = 0; c < 2; ++c)
        {
            uint8_t e[3];
            writeInt24 (e, marker (c, 1600 + f));
            same = same && std::memcmp (e, raw.data() + (f * 2 + (uint64_t) c) * 3, 3) == 0;
        }
    CHECK (same);

    // Silence also wraps and counts.
    CHECK (w.writeSilence (1500));
    CHECK (w.totalFrames() == 4100);
    w.close();
    CHECK (r.open (path, err));
    CHECK (r.info().cleanClose && r.info().totalFrames == 4100);
    CHECK (r.readRaw (3500, 600, raw));
    bool silent = true;
    for (auto b : raw) silent = silent && b == 0;
    CHECK (silent);
}

static void testOverview()
{
    Overview o;
    o.reset (2, 10, 100);   // 12 blocks of room
    std::vector<float> fr (2 * 35, 0.0f);
    fr[2 * 12] = 0.5f;           // channel 0, block 1
    fr[2 * 31 + 1] = 1.0f;       // channel 1, block 3 (still open after 35 frames)
    o.add (fr.data(), 35);
    CHECK (o.blocksWritten() == 3);
    CHECK (o.level (0, 0) == 0.0f);
    CHECK (std::abs (o.peakDb (0, 0, 30) - (-6.02f)) < 0.3f);
    o.addSilence (5);
    CHECK (o.blocksWritten() == 4);
    CHECK (o.level (1, 3) == 1.0f);
    CHECK (o.rms (1, 3) > 0.0f && o.rms (1, 3) < o.level (1, 3));   // one full-scale sample in ten frames
    CHECK (o.rms (0, 2) == 0.0f);
    CHECK (o.peakDb (1, 0, 20) <= Overview::floorDb + 0.01f);
    o.addSilence (200);          // the early blocks fall off the end
    CHECK (o.level (1, 3) == 0.0f);
}

static void testWav (const fs::path& dir)
{
    const auto p = dir / "s.wav";
    WavWriter w;
    CHECK (w.open (p.string(), 2, 44100));
    std::vector<uint8_t> frames (3 * 6);   // 3 stereo frames
    for (size_t i = 0; i < frames.size(); ++i) frames[i] = (uint8_t) i;
    CHECK (w.write (frames.data(), 3));
    CHECK (w.close());
    auto b = readAll (p);
    CHECK (b.size() == WavWriter::headerBytes + 18);
    CHECK (std::memcmp (b.data(), "RIFF", 4) == 0 && le32 (b.data() + 4) == b.size() - 8);
    CHECK (std::memcmp (b.data() + 12, "JUNK", 4) == 0);
    CHECK (std::memcmp (b.data() + 48, "fmt ", 4) == 0 && le32 (b.data() + 60) == 44100);
    CHECK (b[58] == 2 && b[70] == 24);
    CHECK (std::memcmp (b.data() + 72, "data", 4) == 0 && le32 (b.data() + 76) == 18);
    CHECK (b[80] == 0 && b[97] == 17);

    // Odd data size gets a pad byte.
    CHECK (w.open (p.string(), 1, 48000));
    CHECK (w.write (frames.data(), 1));
    CHECK (w.close());
    CHECK (fs::file_size (p) == WavWriter::headerBytes + 4);
}

static void testExport (const fs::path& dir)
{
    const std::string path = (dir / "show.tape").string();
    TapeWriter w;
    std::string err;
    CHECK (w.create (path, 4, 2000, 6000, 0, err));
    std::vector<float> buf (4 * 500);
    uint64_t k = 0;
    for (int block = 0; block < 20; ++block)   // 10000 frames: the tape holds 4000..9999
    {
        for (uint32_t f = 0; f < 500; ++f, ++k)
        {
            buf[f * 4 + 0] = marker (0, k);
            buf[f * 4 + 1] = marker (1, k);
            buf[f * 4 + 2] = 0.0f;                                   // a synth that stayed silent
            buf[f * 4 + 3] = (k % 100 == 0) ? 0.0005f : 0.0f;        // only a little noise (-66 dB)
        }
        w.write (buf.data(), 500);
    }

    ExportJob job;
    job.tapePath = path;
    job.folder = dir.string();
    job.firstFrame = 1000;                 // asks for more than the tape holds
    job.endFrame = 20000;
    job.tracks = { { "01 Juno.wav", { 0, 1 } }, { "02 Bass.wav", { 2 } }, { "03 Noise.wav", { 3 } } };
    job.liveTotal = [&w] { return w.totalFrames(); };

    float last = 0.0f;
    auto res = exportTake (job, [&last] (float p) { last = p; return true; });
    CHECK (res.ok);
    CHECK (res.firstFrame == 4000 && res.endFrame == 10000);
    CHECK (std::abs (last - 1.0f) < 1e-6f);
    CHECK (res.written.size() == 1 && res.written[0] == "01 Juno.wav");
    CHECK (res.silent.size() == 2);
    CHECK (! fs::exists (dir / "02 Bass.wav") && ! fs::exists (dir / "03 Noise.wav"));

    auto b = readAll (dir / "01 Juno.wav");
    CHECK (b.size() == WavWriter::headerBytes + 6000 * 6);
    bool same = b.size() == WavWriter::headerBytes + 6000 * 6;
    for (uint64_t f = 0; same && f < 6000; ++f)
        for (int c = 0; c < 2; ++c)
        {
            uint8_t e[3];
            writeInt24 (e, marker (c, 4000 + f));
            same = same && std::memcmp (e, b.data() + WavWriter::headerBytes + (f * 2 + (uint64_t) c) * 3, 3) == 0;
        }
    CHECK (same);

    // Keep silent tracks when asked to.
    job.skipSilent = false;
    job.firstFrame = 9000;
    res = exportTake (job);
    CHECK (res.ok && res.written.size() == 3 && fs::file_size (dir / "02 Bass.wav") == WavWriter::headerBytes + 1000 * 3);

    // Cancel removes the files.
    job.firstFrame = 4000;
    res = exportTake (job, [] (float) { return false; });
    CHECK (! res.ok && ! fs::exists (dir / "01 Juno.wav"));

    // The writer keeps going during a save: the copy stays correct.
    job.firstFrame = safeFirstFrame (w.info(), 0, 2000);
    job.skipSilent = true;
    std::thread writer ([&]
    {
        std::vector<float> b2 (4 * 100, 0.25f);
        for (int i = 0; i < 10; ++i) w.write (b2.data(), 100);
    });
    res = exportTake (job);
    writer.join();
    CHECK (res.ok && res.firstFrame == 6000 && res.endFrame >= 10000);

    CHECK (safeFirstFrame (w.info(), 0, 500) == w.info().oldestFrame() + 500);
    CHECK (safeFirstFrame (w.info(), w.totalFrames() - 10, 500) == w.totalFrames() - 10);
}

int main()
{
    const auto dir = tmpDir();
    testInt24();
    testFifo();
    testTapeWrap (dir);
    testOverview();
    testWav (dir);
    testExport (dir);
    std::error_code ec;
    fs::remove_all (dir, ec);
    if (failures == 0) std::printf ("All core tests passed.\n");
    return failures == 0 ? 0 : 1;
}
