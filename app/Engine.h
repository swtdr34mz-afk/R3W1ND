#pragma once
// The engine: opens the audio interface, records every input onto the tape (a ring file on disk) on its
// own thread, saves takes in the background, keeps the tape of the last session for a rescue, and
// listens to MIDI for a hands-free SAVE (footswitch, pad, button on a controller).

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_data_structures/juce_data_structures.h>

#include "AudioFifo.h"
#include "Export.h"
#include "Overview.h"
#include "Tape.h"

#include <array>
#include <atomic>
#include <thread>
#include <vector>

namespace swtd::r3w1nd
{
    class FakeInstruments;

    struct Track
    {
        juce::String name;            // empty = "Input N"
        bool stereoWithNext = false;  // this input and the next one become one stereo file
        bool skip = false;            // never saved
    };

    struct Take
    {
        int number = 0;
        uint64_t first = 0, end = 0;  // tape frames (live tape only; 0/0 for a rescued tape)
        int64_t startMs = 0, endMs = 0;
        juce::File folder;
        juce::StringArray files, silent;
        int midiFiles = 0;
        bool fromPreviousSession = false;
        juce::String error;
    };

    struct TapeView
    {
        bool running = false;
        int channels = 0, sampleRate = 0;
        uint64_t total = 0, oldest = 0, shownFrames = 0;   // shownFrames = the buffer length
        int64_t startUnixMs = 0;
        int64_t unixMsOf (uint64_t f) const { return startUnixMs + (sampleRate > 0 ? (int64_t) ((double) f * 1000.0 / sampleRate) : 0); }
    };

    struct MidiTrigger
    {
        bool set = false;
        bool isNote = true;
        int channel = 0, number = 0;   // channel 1..16
        juce::String describe() const;
    };

    class Engine : private juce::AudioIODeviceCallback,
                   private juce::MidiInputCallback,
                   private juce::Timer,
                   private juce::Thread
    {
    public:
        explicit Engine (juce::PropertiesFile& settings);
        ~Engine() override;

        juce::PropertiesFile& settingsFile() { return settings; }
        void start();                              // opens the interface (or the test instruments)
        juce::AudioDeviceManager& deviceManager() { return devices; }
        juce::String deviceName() const;
        juce::String deviceProblem() const { return problem; }

        // --- what is on the tape (message thread)
        TapeView view() const;
        const Overview& overview() const { return ov; }
        juce::ReadWriteLock& overviewLock() { return ovLock; }
        float meter (int channel) const;           // peak since the last call, 0..1 (linear)
        juce::StringArray inputNames() const;
        int dropoutsTotal() const { return dropoutCount.load(); }
        juce::String tapeProblem() const;
        juce::File tapeFile() const;

        // --- the inputs
        std::vector<Track> tracks() const { return trackList; }
        void setTrack (int index, const Track&);
        juce::String trackName (int index) const;  // with the "Input N" fallback
        juce::StringArray br41nrodDevices() const; // names from BR41NROD's setlist, for quick naming

        // --- settings
        int bufferMinutes() const { return minutes; }
        void setBufferMinutes (int);               // the old tape is kept for a rescue
        bool skipSilent() const { return skipQuiet; }
        void setSkipSilent (bool);
        bool withMidi() const { return addMidi; }
        void setWithMidi (bool);
        juce::File recordingsFolder() const;
        void setRecordingsFolder (const juce::File&);

        // --- saving
        // lastSeconds <= 0: everything on the tape. selFirst/selEnd (tape frames) override when set.
        void save (double lastSeconds, uint64_t selFirst = 0, uint64_t selEnd = 0);
        bool isSaving() const { return saving.load(); }
        float saveProgress() const { return progress.load(); }
        const std::vector<Take>& takes() const { return takeList; }
        std::function<void (const Take&)> onTakeSaved;
        std::function<void (const juce::String&)> onNotice;
        std::function<void()> onSaveTriggered;     // MIDI or keyboard: the interface flashes the key

        // --- the tape of the last session (left behind by quitting or a crash)
        bool hasPrevious() const { return previous.totalFrames > 0; }
        const TapeInfo& previousInfo() const { return previous; }
        void savePrevious();
        void discardPrevious();

        // --- MIDI trigger
        const MidiTrigger& trigger() const { return midiTrigger; }
        void learnTrigger (bool on) { learning = on; }
        bool isLearning() const { return learning.load(); }
        void clearTrigger();

       #if R3W1ND_SELFTEST
        // Test builds only: drive the engine without an interface (the demo film and the screenshots).
        void testPrepare (int channels, int sampleRate) { prepare (channels, sampleRate); }
        void testFeed (const float* interleaved, uint32_t frames);
        void testSetStart (int64_t unixMs) { tapeStartMs = unixMs; }
        void testMidi (const juce::MidiMessage& m) { handleIncomingMidiMessage (nullptr, m); }
        void testReloadPrevious() { loadPrevious(); }
        void testForgetLastSave() { lastSaveMs = 0; }
        void testSetMinutes (int m) { minutes = m; }
        juce::File testTapeFolder() const { return tapeFolder(); }
        juce::String testDevice;
       #endif

    private:
        void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                               int numSamples, const juce::AudioIODeviceCallbackContext&) override;
        void audioDeviceAboutToStart (juce::AudioIODevice*) override;
        void audioDeviceStopped() override;
        void audioDeviceError (const juce::String&) override;
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
        void timerCallback() override;
        void run() override;   // the tape thread

        void prepare (int channels, int sampleRate);
        void archiveLive();                         // live tape → previous tape (keeps the newest)
        void loadPrevious();
        void drain();                               // fifo → tape (tape thread, under tapeLock)
        bool createTape (int channels, int sampleRate);
        void saveTracks();
        void loadTracks();
        void writeSidecar (const juce::File& tape) const;
        void runExport (ExportJob job, Take take, bool extending, bool fromPrevious);
        void finishTake (Take take, const ExportResult& res, bool extending, bool fromPrevious);
        int copyBr41nrodMidi (const Take&) const;
        void writeInfo (const Take&, const ExportResult&) const;
        juce::File tapeFolder() const;
        void scanMidiInputs();

        juce::PropertiesFile& settings;
        juce::AudioDeviceManager devices;
        juce::String problem;

        juce::CriticalSection tapeLock;
        std::unique_ptr<AudioFifo> fifo;
        std::atomic<AudioFifo*> liveFifo { nullptr };
        TapeWriter writer;
        Overview ov;
        juce::ReadWriteLock ovLock;
        std::atomic<uint64_t> liveTotal { 0 };
        int channelsNow = 0, rateNow = 0;
        int64_t tapeStartMs = 0;
        std::atomic<bool> tapeFailed { false };
        std::atomic<int> dropoutCount { 0 };
        std::vector<float> scratch;
        double lastHeaderFlushMs = 0;

        std::array<std::atomic<float>, 64> meters {};

        std::vector<Track> trackList;
        int minutes = 20;
        bool skipQuiet = true, addMidi = true;

        std::atomic<bool> saving { false };
        std::atomic<float> progress { 0.0f };
        std::thread saveThread;
        std::vector<Take> takeList;
        int takeCounter = 0;
        int64_t lastSaveMs = 0;
        uint64_t tapeId = 0;          // changes whenever a new tape starts; takes only extend on the same tape
        uint64_t lastTakeTapeId = 0;

        TapeInfo previous;
        juce::String previousDevice;
        std::vector<Track> previousTracks;
        juce::StringArray previousInputNames;

        MidiTrigger midiTrigger;
        std::atomic<bool> learning { false };
        juce::OwnedArray<juce::MidiInput> midiIns;
        juce::StringArray openMidiIds;
        uint32_t lastTriggerMs = 0;
        std::array<bool, 16 * 128> ccHigh {};

        std::unique_ptr<juce::Thread> fake;
        friend class FakeInstruments;

        JUCE_DECLARE_WEAK_REFERENCEABLE (Engine)
    };
}
