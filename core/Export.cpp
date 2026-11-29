#include "Export.h"
#include "Wav.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace swtd::r3w1nd
{
    uint64_t safeFirstFrame (const TapeInfo& t, uint64_t wanted, uint64_t margin)
    {
        const uint64_t oldestSafe = t.oldestFrame() + (t.totalFrames > t.capacityFrames ? margin : 0);
        return std::max (wanted, std::min (oldestSafe, t.totalFrames));
    }

    ExportResult exportTake (const ExportJob& job, const std::function<bool (float)>& progress)
    {
        ExportResult res;
        TapeReader reader;
        if (! reader.open (job.tapePath, res.error)) return res;

        auto info = reader.info();
        if (job.liveTotal) info.totalFrames = std::max (info.totalFrames, job.liveTotal());
        reader.setTotalFrames (info.totalFrames);

        const uint64_t end = std::min (job.endFrame, info.totalFrames);
        uint64_t first = std::max (job.firstFrame, info.oldestFrame());
        if (end <= first || job.tracks.empty()) { res.error = "nothing to save"; return res; }

        const int chans = info.channels;
        struct Out
        {
            const ExportTrack* track;
            std::unique_ptr<WavWriter> wav;
            std::string path;
            int32_t peak = 0;
        };
        std::vector<Out> outs;
        for (const auto& t : job.tracks)
        {
            bool valid = ! t.channels.empty() && t.channels.size() <= 2;
            for (int c : t.channels) valid = valid && c >= 0 && c < chans;
            if (! valid) continue;
            Out o { &t, std::make_unique<WavWriter>(), job.folder + "/" + t.fileName };
            if (! o.wav->open (o.path, (int) t.channels.size(), info.sampleRate))
            {
                res.error = "cannot write " + o.path;
                for (auto& x : outs) { x.wav->close(); std::remove (x.path.c_str()); }
                return res;
            }
            outs.push_back (std::move (o));
        }

        const uint32_t chunk = (uint32_t) std::max (4096, info.sampleRate);   // about a second at a time
        std::vector<uint8_t> raw, track;
        bool cancelled = false;
        uint64_t pos = first;

        while (pos < end)
        {
            // Was the start overtaken by the writer? Then this part is already gone: skip ahead.
            if (job.liveTotal)
            {
                info.totalFrames = std::max (info.totalFrames, job.liveTotal());
                reader.setTotalFrames (info.totalFrames);
                if (pos < info.oldestFrame())
                {
                    if (pos == first) first = pos = info.oldestFrame();
                    else { res.error = "the disk was too slow: the tape overtook the copy"; break; }
                    if (pos >= end) break;
                }
            }

            const auto n = (uint32_t) std::min<uint64_t> (chunk, end - pos);
            if (! reader.readRaw (pos, n, raw)) { res.error = "cannot read the tape"; break; }

            for (auto& o : outs)
            {
                const auto& cs = o.track->channels;
                const size_t w = cs.size() * 3;
                track.resize ((size_t) n * w);
                for (uint32_t f = 0; f < n; ++f)
                    for (size_t k = 0; k < cs.size(); ++k)
                    {
                        const uint8_t* s = raw.data() + ((size_t) f * (size_t) chans + (size_t) cs[k]) * 3;
                        uint8_t* d = track.data() + (size_t) f * w + k * 3;
                        d[0] = s[0]; d[1] = s[1]; d[2] = s[2];
                        o.peak = std::max (o.peak, std::abs (readInt24 (s)));
                    }
                if (! o.wav->write (track.data(), n)) { res.error = "cannot write " + o.path + " (disk full?)"; break; }
            }
            if (! res.error.empty()) break;

            pos += n;
            if (progress && ! progress ((float) (pos - first) / (float) (end - first))) { cancelled = true; break; }
        }

        for (auto& o : outs)
            if (! o.wav->close() && res.error.empty()) res.error = "cannot finish " + o.path;

        if (cancelled || ! res.error.empty())
        {
            for (auto& o : outs) std::remove (o.path.c_str());
            if (cancelled && res.error.empty()) res.error = "cancelled";
            return res;
        }

        for (auto& o : outs)
        {
            const float db = o.peak > 0 ? 20.0f * std::log10 ((float) o.peak / 8388607.0f) : -144.0f;
            if (job.skipSilent && db < job.silenceDb)
            {
                std::remove (o.path.c_str());
                res.silent.push_back (o.track->fileName);
            }
            else
            {
                res.written.push_back (o.track->fileName);
                res.peakDb.push_back (db);
            }
        }
        res.firstFrame = first;
        res.endFrame = pos;
        res.ok = true;
        return res;
    }
}
