#include "Engine.h"
#include "Lang.h"

#include <cmath>

namespace swtd::r3w1nd
{
    namespace
    {
        constexpr int marginSeconds = 60;   // the tape holds this much more than the buffer: room for a slow save

        juce::String legalName (const juce::String& s)
        {
            auto n = juce::File::createLegalFileName (s.trim());
            return n.isEmpty() ? juce::String ("Input") : n;
        }

        juce::var tracksToVar (const std::vector<Track>& ts)
        {
            juce::Array<juce::var> arr;
            for (const auto& t : ts)
            {
                auto* o = new juce::DynamicObject();
                o->setProperty ("name", t.name);
                o->setProperty ("stereo", t.stereoWithNext);
                o->setProperty ("skip", t.skip);
                arr.add (juce::var (o));
            }
            return arr;
        }

        std::vector<Track> tracksFromVar (const juce::var& v)
        {
            std::vector<Track> ts;
            if (auto* a = v.getArray())
                for (const auto& o : *a)
                    ts.push_back ({ o.getProperty ("name", "").toString(), (bool) o.getProperty ("stereo", false),
                                    (bool) o.getProperty ("skip", false) });
            return ts;
        }
    }

    juce::String MidiTrigger::describe() const
    {
        if (! set) return TR ("not set");
        return (isNote ? juce::MidiMessage::getMidiNoteName (number, true, true, 3) : "CC " + juce::String (number))
               + juce::String::fromUTF8 (" · CH ") + juce::String (channel);
    }

    // ---------------------------------------------------------------------------------------

   #if R3W1ND_SELFTEST
    // Test builds only: eight made-up instruments instead of an interface, and a few minutes of history,
    // so the interface can be checked (and screenshotted) on a machine without audio hardware.
    class FakeInstruments : public juce::Thread
    {
    public:
        explicit FakeInstruments (Engine& e) : juce::Thread ("fake instruments"), engine (e) {}

        void run() override
        {
            const int sr = engine.rateNow, ch = 8;
            const double prefill = juce::SystemStats::getEnvironmentVariable ("R3W1ND_PREFILL_MIN", "14").getDoubleValue() * 60.0;
            std::vector<float> buf;
            {
                const juce::ScopedLock sl (engine.tapeLock);
                engine.tapeStartMs = juce::Time::currentTimeMillis() - (int64_t) (prefill * 1000.0);
                const uint32_t block = 4096;
                buf.resize (block * ch);
                for (uint64_t done = 0; done < (uint64_t) (prefill * sr) && ! threadShouldExit(); done += block)
                {
                    render (buf.data(), block, sr);
                    engine.writer.write (buf.data(), block);
                    engine.ov.add (buf.data(), block);
                }
                engine.liveTotal = engine.writer.totalFrames();
            }
            const int block = sr / 100;
            buf.resize ((size_t) block * ch);
            std::vector<std::vector<float>> planar ((size_t) ch, std::vector<float> ((size_t) block));
            std::vector<const float*> ptr ((size_t) ch);
            auto next = juce::Time::getMillisecondCounterHiRes();
            while (! threadShouldExit())
            {
                render (buf.data(), (uint32_t) block, sr);
                for (int c = 0; c < ch; ++c)
                {
                    for (int f = 0; f < block; ++f) planar[(size_t) c][(size_t) f] = buf[(size_t) (f * ch + c)];
                    ptr[(size_t) c] = planar[(size_t) c].data();
                }
                {
                    const juce::ScopedLock sl (engine.tapeLock);
                    engine.audioDeviceIOCallbackWithContext (ptr.data(), ch, nullptr, 0, block, {});
                }
                next += 10.0;
                const auto wait = next - juce::Time::getMillisecondCounterHiRes();
                if (wait > 0) juce::Thread::sleep ((int) wait);
            }
        }

    private:
        // 150-second songs with 15 seconds of talking in between.
        void render (float* out, uint32_t frames, int sr)
        {
            for (uint32_t f = 0; f < frames; ++f, ++t)
            {
                const double s = (double) t / sr;
                const double inSong = std::fmod (s, 165.0);
                const int song = (int) (s / 165.0);
                const bool playing = inSong < 150.0;
                const double fade = playing ? juce::jmin (1.0, inSong / 2.0, (150.0 - inSong) / 3.0) : 0.0;
                // Song form: intro builds up, verse, breakdown without drums, drop, outro.
                const bool breakdown = inSong > 62.0 && inSong < 84.0;
                const double build = inSong < 30.0 ? 0.35 + 0.65 * inSong / 30.0 : 1.0;
                const double drop = inSong > 84.0 && inSong < 120.0 ? 1.15 : 1.0;
                const double wobble = 0.8 + 0.2 * std::sin (s * 0.21 + song);
                float* o = out + (size_t) f * 8;
                // Pad (stereo): slow chord, swelling every 8 s, louder in the breakdown.
                const double sw = 0.55 + 0.45 * std::sin (s * juce::MathConstants<double>::twoPi / 8.0);
                const double base = 110.0 * std::pow (2.0, (song % 3) / 12.0);
                double pad = 0;
                for (double m : { 2.0, 2.52, 3.0, 4.0 }) pad += std::sin (s * juce::MathConstants<double>::twoPi * base * m);
                const double padGain = 0.06 * sw * fade * (breakdown ? 1.6 : build * wobble);
                o[0] = (float) (pad * padGain);
                o[1] = (float) (pad * padGain * (0.9 + 0.1 * std::sin (s * 3.0)));
                // Bass: plucked notes with rests, quiet in the breakdown.
                const double beat = std::fmod (s, 0.25);
                const bool rest = std::fmod (s, 2.0) > 1.5;
                o[2] = (float) (std::sin (s * juce::MathConstants<double>::twoPi * base * 0.5) * std::exp (-beat * 9.0) * 0.45 * fade
                                * (rest ? 0.15 : 1.0) * (breakdown ? 0.12 : build * drop));
                // Drums: kick on the beat, hats in between, a fill every 8 bars, nothing in the breakdown.
                const double kb = std::fmod (s, 0.5);
                const double fill = std::fmod (s, 16.0) > 15.0 ? 1.2 : 0.8;
                double drum = std::sin (juce::MathConstants<double>::twoPi * (50.0 + 120.0 * std::exp (-kb * 30.0)) * kb) * std::exp (-kb * 7.0) * 0.6;
                const double hb = std::fmod (s + 0.25, 0.5);
                drum += (noise.nextFloat() * 2.0 - 1.0) * std::exp (-hb * 40.0) * 0.18;
                o[3] = (float) juce::jlimit (-1.0, 1.0, drum * fade * fill * (breakdown ? 0.0 : (inSong < 15.0 ? 0.0 : build * drop)));
                // Input 5: nothing plugged in.
                o[4] = 0.0f;
                // Lead: only in the second half of every other song.
                // Lead: phrases of four bars with breaths in between, only in some songs.
                const bool lead = song % 2 == 1 && inSong > 40.0 && std::fmod (inSong, 8.0) < 5.5;
                const double note = std::fmod (s, 0.375);
                o[5] = lead ? (float) (std::sin (s * juce::MathConstants<double>::twoPi * base * (4.0 + std::floor (std::fmod (s * 2.67, 4.0)) * 0.5))
                                       * (0.25 + 0.35 * std::exp (-note * 4.0)) * fade * wobble) : 0.0f;
                // FX return: quiet hiss, louder during songs.
                o[6] = (float) ((noise.nextFloat() * 2.0 - 1.0) * (0.004 + 0.03 * fade));
                o[7] = (float) ((noise.nextFloat() * 2.0 - 1.0) * (0.004 + 0.028 * fade));
            }
        }

        Engine& engine;
        uint64_t t = 0;
        juce::Random noise { 41 };
    };
   #endif

    Engine::Engine (juce::PropertiesFile& s) : juce::Thread ("R3W1ND tape"), settings (s)
    {
        minutes = juce::jlimit (5, 120, settings.getIntValue ("minutes", 20));
        skipQuiet = settings.getBoolValue ("skipSilent", true);
        addMidi = settings.getBoolValue ("withMidi", true);

        const auto t = juce::StringArray::fromTokens (settings.getValue ("trigger"), ":", "");
        if (t.size() == 3)
        {
            midiTrigger.set = true;
            midiTrigger.isNote = t[0] == "n";
            midiTrigger.channel = juce::jlimit (1, 16, t[1].getIntValue());
            midiTrigger.number = juce::jlimit (0, 127, t[2].getIntValue());
        }
        for (auto& m : meters) m.store (0.0f);

        tapeFolder().createDirectory();
        archiveLive();      // whatever the last run left on the tape becomes the "previous" tape
        loadPrevious();
    }

    Engine::~Engine()
    {
        stopTimer();
        for (auto* m : midiIns) m->stop();
        midiIns.clear();
       #if R3W1ND_SELFTEST
        if (fake != nullptr) fake->stopThread (2000);
       #endif
        devices.removeAudioCallback (this);
        devices.closeAudioDevice();
        stopThread (3000);
        if (saveThread.joinable()) saveThread.join();
        const juce::ScopedLock sl (tapeLock);
        drain();
        writer.close();
        liveFifo = nullptr;
        if (auto xml = devices.createStateXml()) settings.setValue ("audioDevice", xml.get());
        settings.saveIfNeeded();
    }

    juce::File Engine::tapeFolder() const { return settings.getFile().getSiblingFile ("R3W1ND Tape"); }
    juce::File Engine::tapeFile() const { return tapeFolder().getChildFile ("live.r3tape"); }

    juce::File Engine::recordingsFolder() const
    {
        const auto custom = settings.getValue ("recordings");
        if (custom.isNotEmpty() && juce::File::isAbsolutePath (custom)) return juce::File (custom);
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("R3W1ND Recordings");
    }

    void Engine::setRecordingsFolder (const juce::File& f) { settings.setValue ("recordings", f.getFullPathName()); }
    void Engine::setSkipSilent (bool b) { skipQuiet = b; settings.setValue ("skipSilent", b); }
    void Engine::setWithMidi (bool b) { addMidi = b; settings.setValue ("withMidi", b); }

    // ---------------------------------------------------------------------------------------
    // Starting

    void Engine::start()
    {
        startThread (juce::Thread::Priority::high);
       #if R3W1ND_SELFTEST
        prepare (8, 12000);
        fake = std::make_unique<FakeInstruments> (*this);
        fake->startThread();
       #else
        // All inputs, no outputs: R3W1ND only listens.
        auto xml = settings.getXmlValue ("audioDevice");
        problem = devices.initialise (256, 0, xml.get(), true);
        if (auto* d = devices.getCurrentAudioDevice())
        {
            // Make sure every input is switched on (a saved state may have fewer).
            auto setup = devices.getAudioDeviceSetup();
            const auto names = d->getInputChannelNames();
            if (setup.inputChannels.countNumberOfSetBits() < names.size() || ! setup.useDefaultInputChannels)
            {
                setup.useDefaultInputChannels = false;
                setup.inputChannels.clear();
                setup.inputChannels.setRange (0, names.size(), true);
                devices.setAudioDeviceSetup (setup, true);
            }
        }
        devices.addAudioCallback (this);
        if (devices.getCurrentAudioDevice() == nullptr && problem.isEmpty())
            problem = TR ("No audio interface found. Connect one and choose it under INTERFACE.");
       #endif
        scanMidiInputs();
        startTimer (2000);
    }

    juce::String Engine::deviceName() const
    {
       #if R3W1ND_SELFTEST
        return "Test instruments";
       #else
        if (auto* d = devices.getCurrentAudioDevice()) return d->getName();
        return {};
       #endif
    }

    juce::StringArray Engine::inputNames() const
    {
        juce::StringArray names;
       #if ! R3W1ND_SELFTEST
        if (auto* d = devices.getCurrentAudioDevice())
        {
            const auto all = d->getInputChannelNames();
            const auto active = d->getActiveInputChannels();
            for (int i = 0; i < all.size(); ++i) if (active[i]) names.add (all[i]);
        }
       #endif
        while (names.size() < channelsNow) names.add ("In " + juce::String (names.size() + 1));
        return names;
    }

    void Engine::audioDeviceAboutToStart (juce::AudioIODevice* d)
    {
        problem.clear();
        prepare (d->getActiveInputChannels().countNumberOfSetBits(), juce::roundToInt (d->getCurrentSampleRate()));
    }

    void Engine::audioDeviceStopped() {}

    void Engine::audioDeviceError (const juce::String& e)
    {
        juce::MessageManager::callAsync ([w = juce::WeakReference<Engine> (this), e]
        {
            if (w != nullptr) { w->problem = e; if (w->onNotice) w->onNotice (e); }
        });
    }

    // Called before the interface starts (and again when it restarts, e.g. a new buffer size).
    void Engine::prepare (int channels, int sampleRate)
    {
        channels = juce::jlimit (0, (int) meters.size(), channels);
        if (saveThread.joinable()) saveThread.join();   // a save must not lose its tape underneath
        const juce::ScopedLock sl (tapeLock);
        drain();

        if (channels == 0 || sampleRate <= 0)
        {
            liveFifo = nullptr;
            return;
        }

        const bool sameFormat = writer.isOpen() && channels == channelsNow && sampleRate == rateNow
                             && writer.info().capacityFrames == (uint64_t) (minutes * 60 + marginSeconds) * (uint64_t) sampleRate;
        if (sameFormat)
        {
            // Same tape: fill the pause with silence, so the clock times under the lanes stay right.
            const auto now = juce::Time::currentTimeMillis();
            const auto expected = writer.info().unixMsOf (writer.totalFrames());
            if (now > expected + 20)
            {
                const auto gap = std::min<uint64_t> ((uint64_t) ((now - expected) * sampleRate / 1000), writer.info().capacityFrames);
                writer.writeSilence (gap);
                ov.addSilence (gap);
                liveTotal = writer.totalFrames();
            }
        }
        else
        {
            if (writer.isOpen())
            {
                writer.close();
                archiveLive();
                loadPrevious();
                if (hasPrevious())
                    juce::MessageManager::callAsync ([w = juce::WeakReference<Engine> (this)]
                    {
                        if (w != nullptr && w->onNotice) w->onNotice (TR ("New tape started. The old one is kept: SAVE IT on the note above the tape."));
                    });
            }
            channelsNow = channels;
            rateNow = sampleRate;
            loadTracks();
            if (! createTape (channels, sampleRate)) return;
        }

        fifo = std::make_unique<AudioFifo> (channels, (uint32_t) sampleRate * 2);
        liveFifo = fifo.get();
        scratch.assign ((size_t) 4096 * (size_t) channels, 0.0f);
    }

    bool Engine::createTape (int channels, int sampleRate)
    {
        auto capacity = (uint64_t) (minutes * 60 + marginSeconds) * (uint64_t) sampleRate;
        const auto bytesPerSecond = (int64_t) channels * 3 * sampleRate;
        const auto freeBytes = tapeFolder().getBytesFreeOnVolume();
        const int64_t reserve = (int64_t) 2 << 30;   // always leave 2 GB for the saved takes and the system
        if (freeBytes > 0 && (int64_t) capacity * channels * 3 > freeBytes - reserve)
        {
            const int64_t fits = juce::jmax ((int64_t) 0, (int64_t) ((freeBytes - reserve) / bytesPerSecond - marginSeconds)) / 60;
            if (fits < 1)
            {
                tapeFailed = true;
                problem = TR ("The disk is full: no room for the tape.");
                return false;
            }
            minutes = (int) juce::jmin ((int64_t) minutes, fits);
            capacity = (uint64_t) (minutes * 60 + marginSeconds) * (uint64_t) sampleRate;
            juce::MessageManager::callAsync ([w = juce::WeakReference<Engine> (this), m = minutes]
            {
                if (w != nullptr && w->onNotice) w->onNotice (TRF ("Not much space on the disk: the tape holds {0} minutes for now.", m));
            });
        }

        std::string err;
        tapeStartMs = juce::Time::currentTimeMillis();
        if (! writer.create (tapeFile().getFullPathName().toStdString(), channels, sampleRate, capacity, tapeStartMs, err))
        {
            tapeFailed = true;
            problem = TR ("The tape could not be created:") + " " + juce::String (err);
            return false;
        }
        tapeFailed = false;
        ++tapeId;
        {
            const juce::ScopedWriteLock wl (ovLock);
            ov.reset (channels, (uint32_t) juce::jmax (1, sampleRate / 25), capacity);   // 40 ms blocks
        }
        liveTotal = 0;
        writeSidecar (tapeFile());
        return true;
    }

    void Engine::setBufferMinutes (int m)
    {
        m = juce::jlimit (5, 120, m);
        if (m == minutes) return;
        minutes = m;
        settings.setValue ("minutes", m);
        if (rateNow > 0 && channelsNow > 0)
        {
           #if R3W1ND_SELFTEST
            prepare (channelsNow, rateNow);
           #else
            // Restarting the interface makes a new tape at the new length (the old one is kept for a rescue).
            devices.closeAudioDevice();
            devices.restartLastAudioDevice();
           #endif
        }
    }

    // ---------------------------------------------------------------------------------------
    // Audio and tape threads

    void Engine::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                                   int numSamples, const juce::AudioIODeviceCallbackContext&)
    {
        for (int c = 0; c < numOut; ++c) if (out[c] != nullptr) juce::FloatVectorOperations::clear (out[c], numSamples);
        if (auto* f = liveFifo.load()) f->push (in, numIn, numSamples);
        const int n = juce::jmin (numIn, (int) meters.size());
        for (int c = 0; c < n; ++c)
            if (in[c] != nullptr)
            {
                const auto r = juce::FloatVectorOperations::findMinAndMax (in[c], numSamples);
                const float p = juce::jmax (std::abs (r.getStart()), std::abs (r.getEnd()));
                if (p > meters[(size_t) c].load (std::memory_order_relaxed)) meters[(size_t) c].store (p, std::memory_order_relaxed);
            }
    }

    float Engine::meter (int c) const
    {
        if (c < 0 || c >= (int) meters.size()) return 0.0f;
        return const_cast<std::atomic<float>&> (meters[(size_t) c]).exchange (0.0f);
    }

    void Engine::drain()
    {
        auto* f = fifo.get();
        if (f == nullptr || ! writer.isOpen()) return;
        const int ch = f->numChannels();
        for (;;)
        {
            const auto n = f->pop (scratch.data(), (uint32_t) (scratch.size() / (size_t) ch));
            if (n == 0) break;
            if (! writer.write (scratch.data(), n)) tapeFailed = true;
            ov.add (scratch.data(), n);
        }
        if (const auto lost = f->takeDropped(); lost > 0)
        {
            writer.writeSilence (lost);
            ov.addSilence (lost);
            ++dropoutCount;
        }
        liveTotal.store (writer.totalFrames(), std::memory_order_release);
    }

    void Engine::run()
    {
        while (! threadShouldExit())
        {
            wait (15);
            const juce::ScopedLock sl (tapeLock);
            drain();
            const auto now = juce::Time::getMillisecondCounterHiRes();
            if (writer.isOpen() && now - lastHeaderFlushMs > 1000.0)
            {
                writer.flushHeader();
                lastHeaderFlushMs = now;
            }
        }
    }

    TapeView Engine::view() const
    {
        TapeView v;
        v.running = liveFifo.load() != nullptr && ! tapeFailed;
        v.channels = channelsNow;
        v.sampleRate = rateNow;
        v.total = liveTotal.load (std::memory_order_acquire);
        const auto cap = (uint64_t) (minutes * 60 + marginSeconds) * (uint64_t) juce::jmax (1, rateNow);
        v.oldest = v.total > cap ? v.total - cap : 0;
        v.shownFrames = (uint64_t) minutes * 60 * (uint64_t) juce::jmax (1, rateNow);
        v.startUnixMs = tapeStartMs;
        return v;
    }

    juce::String Engine::tapeProblem() const
    {
        if (tapeFailed) return problem.isNotEmpty() ? problem : TR ("Writing the tape failed (disk full?)");
        return {};
    }

    // ---------------------------------------------------------------------------------------
    // Tracks

    void Engine::loadTracks()
    {
        trackList = tracksFromVar (juce::JSON::parse (settings.getValue ("tracks:" + deviceName())));
        trackList.resize ((size_t) juce::jmax (channelsNow, (int) trackList.size()));
    }

    void Engine::saveTracks()
    {
        settings.setValue ("tracks:" + deviceName(), juce::JSON::toString (tracksToVar (trackList), true));
        writeSidecar (tapeFile());
    }

    void Engine::setTrack (int i, const Track& t)
    {
        if (i < 0) return;
        if (i >= (int) trackList.size()) trackList.resize ((size_t) i + 1);
        trackList[(size_t) i] = t;
        saveTracks();
    }

    juce::String Engine::trackName (int i) const
    {
        if (i >= 0 && i < (int) trackList.size() && trackList[(size_t) i].name.trim().isNotEmpty())
            return trackList[(size_t) i].name.trim();
        return TR ("Input") + " " + juce::String (i + 1);
    }

    juce::StringArray Engine::br41nrodDevices() const
    {
        // BR41NROD keeps its setlist next to our settings (both live in the SWTD AUDIO folder).
        juce::StringArray names;
        const auto v = juce::JSON::parse (settings.getFile().getSiblingFile ("BR41NROD Setlist.json"));
        if (auto* a = v.getProperty ("devices", {}).getArray())
            for (const auto& d : *a)
            {
                auto n = d.getProperty ("port", "").toString().trim();
                if (n.isNotEmpty()) names.addIfNotAlreadyThere (n);
            }
        return names;
    }

    void Engine::writeSidecar (const juce::File& tape) const
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("device", deviceName());
        o->setProperty ("tracks", tracksToVar (trackList));
        juce::Array<juce::var> ins;
        for (auto& n : inputNames()) ins.add (n);
        o->setProperty ("inputs", ins);
        tape.withFileExtension ("json").replaceWithText (juce::JSON::toString (juce::var (o)));
    }

    // ---------------------------------------------------------------------------------------
    // The previous tape

    void Engine::archiveLive()
    {
        const auto live = tapeFile();
        if (! live.existsAsFile()) return;
        auto* f = openFile (live.getFullPathName().toStdString(), "rb");
        TapeInfo info;
        const bool ok = f != nullptr && TapeReader::readHeader (f, info);
        if (f != nullptr) std::fclose (f);

        const auto prev = tapeFolder().getChildFile ("previous.r3tape");
        if (ok && info.heldSeconds() >= 5.0)
        {
            prev.deleteFile();
            prev.withFileExtension ("json").deleteFile();
            live.moveFileTo (prev);
            live.withFileExtension ("json").moveFileTo (prev.withFileExtension ("json"));
        }
        live.deleteFile();
        live.withFileExtension ("json").deleteFile();
    }

    void Engine::loadPrevious()
    {
        previous = {};
        const auto prev = tapeFolder().getChildFile ("previous.r3tape");
        if (! prev.existsAsFile()) return;
        TapeReader r;
        std::string err;
        if (! r.open (prev.getFullPathName().toStdString(), err)) { prev.deleteFile(); return; }
        previous = r.info();
        const auto side = juce::JSON::parse (prev.withFileExtension ("json"));
        previousDevice = side.getProperty ("device", "").toString();
        previousTracks = tracksFromVar (side.getProperty ("tracks", {}));
        previousInputNames.clear();
        if (auto* a = side.getProperty ("inputs", {}).getArray()) for (auto& n : *a) previousInputNames.add (n.toString());
    }

    void Engine::discardPrevious()
    {
        const auto prev = tapeFolder().getChildFile ("previous.r3tape");
        prev.deleteFile();
        prev.withFileExtension ("json").deleteFile();
        previous = {};
    }

    // ---------------------------------------------------------------------------------------
    // Saving

    namespace
    {
        std::vector<ExportTrack> makeTracks (const std::vector<Track>& tracks, int channels,
                                             const std::function<juce::String (int)>& nameOf)
        {
            std::vector<ExportTrack> out;
            juce::StringArray used;
            for (int i = 0; i < channels; ++i)
            {
                const Track t = i < (int) tracks.size() ? tracks[(size_t) i] : Track {};
                const bool stereo = t.stereoWithNext && i + 1 < channels;
                if (! t.skip)
                {
                    auto base = juce::String (i + 1).paddedLeft ('0', 2) + " " + legalName (nameOf (i));
                    auto name = base;
                    for (int k = 2; used.contains (name, true); ++k) name = base + " " + juce::String (k);
                    used.add (name);
                    ExportTrack e;
                    e.fileName = (name + ".wav").toStdString();
                    e.channels = stereo ? std::vector<int> { i, i + 1 } : std::vector<int> { i };
                    out.push_back (e);
                }
                if (stereo) ++i;
            }
            return out;
        }

        juce::File takeFolder (const juce::File& root, int64_t startMs, int number)
        {
            const auto t = juce::Time (startMs);
            auto day = root.getChildFile (t.formatted ("%Y-%m-%d"));
            return day.getNonexistentChildFile (t.formatted ("%H-%M-%S") + " Take " + juce::String (number).paddedLeft ('0', 2), {}, false);
        }
    }

    void Engine::save (double lastSeconds, uint64_t selFirst, uint64_t selEnd)
    {
        if (saving) { if (onNotice) onNotice (TR ("Still saving the last take …")); return; }
        const auto v = view();
        if (v.total == 0 || v.sampleRate <= 0) { if (onNotice) onNotice (TR ("Nothing on the tape yet.")); return; }

        const auto nowMs = juce::Time::currentTimeMillis();
        uint64_t end = v.total, first;
        const uint64_t bufferStart = v.total > v.shownFrames ? v.total - v.shownFrames : 0;
        const bool selection = selEnd > selFirst;
        if (selection) { first = juce::jmax (selFirst, v.oldest); end = juce::jmin (selEnd, v.total); }
        else if (lastSeconds > 0) first = v.total > (uint64_t) (lastSeconds * v.sampleRate) ? v.total - (uint64_t) (lastSeconds * v.sampleRate) : 0;
        else first = bufferStart;
        first = juce::jmax (first, v.oldest);

        // Pressed again soon after: the same take grows (one folder, the files rewritten from its start).
        bool extending = false;
        Take take;
        if (! selection && ! takeList.empty() && ! takeList.back().fromPreviousSession && lastTakeTapeId == tapeId
            && nowMs - lastSaveMs < (int64_t) minutes * 60000 && takeList.back().first >= v.oldest
            && takeList.back().folder.isDirectory())
        {
            take = takeList.back();
            first = juce::jmin (first, take.first);
            extending = true;
        }
        else
        {
            take.number = ++takeCounter;
            take.folder = takeFolder (recordingsFolder(), v.unixMsOf (first), take.number);
        }
        take.first = first;
        take.end = end;
        take.startMs = v.unixMsOf (first);
        take.endMs = v.unixMsOf (end);

        if (! take.folder.createDirectory())
        {
            if (onNotice) onNotice (TRF ("Cannot create the folder {0}", take.folder.getFullPathName()));
            return;
        }

        ExportJob job;
        job.tapePath = tapeFile().getFullPathName().toStdString();
        job.folder = take.folder.getFullPathName().toStdString();
        job.firstFrame = first;
        job.endFrame = end;
        job.tracks = makeTracks (trackList, v.channels, [this] (int i) { return trackName (i); });
        job.skipSilent = skipQuiet;
        job.liveTotal = [this] { return liveTotal.load (std::memory_order_acquire); };
        if (job.tracks.empty()) { if (onNotice) onNotice (TR ("Every input is switched off: nothing to save.")); return; }

        lastSaveMs = nowMs;
        lastTakeTapeId = tapeId;
        if (saveThread.joinable()) saveThread.join();
        saving = true;
        progress = 0.0f;
        saveThread = std::thread ([this, job, take, extending] { runExport (job, take, extending, false); });
    }

    void Engine::savePrevious()
    {
        if (saving || ! hasPrevious()) return;
        if (saveThread.joinable()) saveThread.join();

        const auto prev = tapeFolder().getChildFile ("previous.r3tape");
        Take take;
        take.number = ++takeCounter;
        take.fromPreviousSession = true;
        take.startMs = previous.unixMsOf (previous.oldestFrame());
        take.endMs = previous.unixMsOf (previous.totalFrames);
        take.folder = takeFolder (recordingsFolder(), take.startMs, take.number);
        if (! take.folder.createDirectory()) return;

        ExportJob job;
        job.tapePath = prev.getFullPathName().toStdString();
        job.folder = take.folder.getFullPathName().toStdString();
        job.firstFrame = previous.oldestFrame();
        job.endFrame = previous.totalFrames;
        const auto tracks = previousTracks;
        job.tracks = makeTracks (tracks, previous.channels, [&tracks] (int i)
        {
            if (i < (int) tracks.size() && tracks[(size_t) i].name.trim().isNotEmpty()) return tracks[(size_t) i].name.trim();
            return TR ("Input") + " " + juce::String (i + 1);
        });
        job.skipSilent = skipQuiet;

        saving = true;
        progress = 0.0f;
        saveThread = std::thread ([this, job, take] { runExport (job, take, false, true); });
    }

    void Engine::runExport (ExportJob job, Take take, bool extending, bool fromPrevious)
    {
        if (extending)   // the take is written again from its (earlier) start: old files go first
            for (auto& f : take.files) take.folder.getChildFile (f).deleteFile();
        const auto res = exportTake (job, [this] (float p) { progress = p; return ! threadShouldExit(); });
        juce::MessageManager::callAsync ([w = juce::WeakReference<Engine> (this), take, res, extending, fromPrevious]
        {
            if (w != nullptr) w->finishTake (take, res, extending, fromPrevious);
        });
    }

    void Engine::finishTake (Take take, const ExportResult& res, bool extending, bool fromPrevious)
    {
        saving = false;
        progress = 1.0f;
        if (! res.ok)
        {
            take.error = juce::String (res.error);
            if (take.folder.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0) take.folder.deleteFile();
            if (onNotice) onNotice (TR ("Saving failed:") + " " + take.error);
            if (! extending && ! fromPrevious) lastSaveMs = 0;
            return;
        }

        take.files.clear();
        take.silent.clear();
        for (auto& f : res.written) take.files.add (juce::String (f));
        for (auto& f : res.silent) take.silent.add (juce::String (f));
        if (! fromPrevious)
        {
            take.first = res.firstFrame;
            take.end = res.endFrame;
            const auto v = view();
            take.startMs = v.unixMsOf (res.firstFrame);
            take.endMs = v.unixMsOf (res.endFrame);
        }
        take.midiFiles = addMidi ? copyBr41nrodMidi (take) : 0;
        writeInfo (take, res);

        if (extending && ! takeList.empty()) takeList.back() = take;
        else takeList.push_back (take);
        if (fromPrevious) discardPrevious();
        if (onTakeSaved) onTakeSaved (take);
    }

    int Engine::copyBr41nrodMidi (const Take& take) const
    {
        // BR41NROD's show recorder writes one .mid per song into Documents/BR41NROD Recordings/<date>/.
        // Every file that was being written while this take ran goes with it.
        const auto root = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("BR41NROD Recordings");
        if (! root.isDirectory()) return 0;
        const auto midiDir = take.folder.getChildFile ("MIDI (BR41NROD)");
        midiDir.deleteRecursively();
        int copied = 0;
        juce::StringArray days { juce::Time (take.startMs).formatted ("%Y-%m-%d"), juce::Time (take.endMs).formatted ("%Y-%m-%d") };
        days.removeDuplicates (false);
        for (auto& d : days)
            for (const auto& f : root.getChildFile (d).findChildFiles (juce::File::findFiles, false, "*.mid"))
            {
                const auto modified = f.getLastModificationTime().toMilliseconds();
                const auto created = juce::jmin (f.getCreationTime().toMilliseconds(), modified);
                if (modified >= take.startMs && created <= take.endMs + 60000)
                {
                    midiDir.createDirectory();
                    if (f.copyFileTo (midiDir.getChildFile (f.getFileName()))) ++copied;
                }
            }
        return copied;
    }

    void Engine::writeInfo (const Take& take, const ExportResult& res) const
    {
        juce::String s;
        const auto t0 = juce::Time (take.startMs), t1 = juce::Time (take.endMs);
        const int secs = (int) ((take.endMs - take.startMs) / 1000);
        s << "R3W1ND " << JUCE_APPLICATION_VERSION_STRING << juce::String::fromUTF8 (" · SWTD AUDIO\n\n")
          << "Take " << take.number << (take.fromPreviousSession ? " (rescued from the last session)" : "") << "\n"
          << "From:      " << t0.formatted ("%Y-%m-%d %H:%M:%S") << "\n"
          << "To:        " << t1.formatted ("%Y-%m-%d %H:%M:%S") << "\n"
          << "Length:    " << juce::String (secs / 60) << ":" << juce::String (secs % 60).paddedLeft ('0', 2) << "\n"
          << "Interface: " << (take.fromPreviousSession ? previousDevice : deviceName()) << "\n"
          << "Format:    " << (take.fromPreviousSession ? previous.sampleRate : rateNow) << " Hz, 24 bit\n\n"
          << "All files start at the same moment: drop them into your DAW at bar 1 and they line up.\n\n";
        for (size_t i = 0; i < res.written.size(); ++i)
            s << "  " << juce::String (res.written[i]) << "   peak " << juce::String (res.peakDb[i], 1) << " dBFS\n";
        if (! res.silent.empty())
        {
            s << "\nLeft out (silent the whole time):\n";
            for (auto& f : res.silent) s << "  " << juce::String (f) << "\n";
        }
        if (take.midiFiles > 0) s << "\nMIDI from BR41NROD: " << take.midiFiles << " file(s) in \"MIDI (BR41NROD)\"\n";
        take.folder.getChildFile ("R3W1ND Take.txt").replaceWithText (s);
    }

    // ---------------------------------------------------------------------------------------
    // MIDI trigger

    void Engine::scanMidiInputs()
    {
        const auto available = juce::MidiInput::getAvailableDevices();
        juce::StringArray ids;
        for (auto& d : available) ids.add (d.identifier);
        if (ids == openMidiIds) return;
        for (auto* m : midiIns) m->stop();
        midiIns.clear();
        for (auto& d : available)
            if (auto in = juce::MidiInput::openDevice (d.identifier, this))
            {
                in->start();
                midiIns.add (in.release());
            }
        openMidiIds = ids;
    }

    void Engine::timerCallback() { scanMidiInputs(); }

    void Engine::clearTrigger()
    {
        midiTrigger = {};
        settings.removeValue ("trigger");
    }

    void Engine::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
    {
        const bool note = m.isNoteOn() && m.getVelocity() > 0;
        const bool cc = m.isController();
        if (! note && ! cc) return;
        const int ch = m.getChannel(), num = note ? m.getNoteNumber() : m.getControllerNumber();

        if (learning)
        {
            if (cc && m.getControllerValue() < 64) return;
            learning = false;
            juce::MessageManager::callAsync ([w = juce::WeakReference<Engine> (this), note, ch, num]
            {
                if (w == nullptr) return;
                w->midiTrigger = { true, note, ch, num };
                w->settings.setValue ("trigger", juce::String (note ? "n" : "c") + ":" + juce::String (ch) + ":" + juce::String (num));
                if (w->onNotice) w->onNotice (TR ("SAVE now answers to") + " " + w->midiTrigger.describe());
            });
            return;
        }

        if (! midiTrigger.set || note != midiTrigger.isNote || ch != midiTrigger.channel || num != midiTrigger.number) return;
        if (cc)
        {
            // Footswitches send 127 when pressed and 0 when released: only the press counts.
            auto& high = ccHigh[(size_t) ((ch - 1) * 128 + num)];
            const bool nowHigh = m.getControllerValue() >= 64;
            const bool rising = nowHigh && ! high;
            high = nowHigh;
            if (! rising) return;
        }
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastTriggerMs < 500) return;
        lastTriggerMs = now;
        juce::MessageManager::callAsync ([w = juce::WeakReference<Engine> (this)]
        {
            if (w == nullptr) return;
            if (w->onSaveTriggered) w->onSaveTriggered();
        });
    }
}
