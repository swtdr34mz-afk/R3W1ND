#pragma once
// Saving a take: copies a stretch of the tape into one WAV file per instrument (mono, or stereo when
// two inputs are linked). Runs on a background thread; the tape keeps recording meanwhile.

#include "Tape.h"

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace swtd::r3w1nd
{
    struct ExportTrack
    {
        std::string fileName;          // without folder, with ".wav"
        std::vector<int> channels;     // one (mono) or two (stereo) tape channels
    };

    struct ExportJob
    {
        std::string tapePath;
        std::string folder;            // must exist
        uint64_t firstFrame = 0, endFrame = 0;
        std::vector<ExportTrack> tracks;
        bool skipSilent = true;
        float silenceDb = -54.0f;      // a track whose loudest peak stays below this is left out
        // The writer's live frame count. Frames older than live - capacity are gone; the copy checks
        // as it goes and starts later if it was overtaken (only possible with a very slow disk).
        std::function<uint64_t()> liveTotal;
    };

    struct ExportResult
    {
        bool ok = false;
        std::string error;
        uint64_t firstFrame = 0, endFrame = 0;   // what was actually saved
        std::vector<std::string> written;        // file names
        std::vector<std::string> silent;         // left out because nothing was played
        std::vector<float> peakDb;               // per written track
    };

    // progress (0..1) returns false to cancel.
    ExportResult exportTake (const ExportJob&, const std::function<bool (float)>& progress = {});

    // Frames that are certainly still there while a copy of `frames` frames runs: keeps a safety
    // margin of `marginFrames` ahead of the writer.
    uint64_t safeFirstFrame (const TapeInfo& liveInfo, uint64_t wanted, uint64_t marginFrames);
}
