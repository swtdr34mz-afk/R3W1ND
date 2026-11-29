// SWTD AUDIO · R3W1ND – the demo film and the README screenshots, made by the app itself.
//
//   R3W1NDFilm film OUTDIR          one minute at 30 fps: OUTDIR/f00000.jpg …, audio.wav, meters.csv,
//                                   cursor.csv, events.json (tools/edit_film.py cuts the film from it)
//   R3W1NDFilm scene N OUT.png      a real-life screenshot: 1 live show, 2 rehearsal, 3 the morning after
//
// Built only with -DR3W1ND_FILM_TOOL=ON (test hooks of the engine). The music is tools' Jam: eight imaginary
// devices on the interface, 128 BPM. Everything else – the tape, the takes, the files – is the real app at work.

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include "Engine.h"
#include "Jam.h"
#include "Lang.h"
#include "MainComponent.h"

#include <cmath>
#include <algorithm>
#include <cstdio>

using namespace swtd::r3w1nd;

namespace
{
    constexpr int SR = 48000, FPS = 30, SPF = SR / FPS, CH = 8;
    constexpr int W = 1600, H = 900;
    constexpr float SCALE = 1.5f;

    void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

    void waitForSave (Engine& e)
    {
        for (int i = 0; i < 2000 && e.isSaving(); ++i) pump (10);
        pump (30);
    }

    std::unique_ptr<juce::PropertiesFile> makeSettings (const juce::File& dir)
    {
        dir.deleteRecursively();
        dir.createDirectory();
        juce::PropertiesFile::Options o;
        o.applicationName = "R3W1ND";
        o.storageFormat = juce::PropertiesFile::storeAsXML;
        return std::make_unique<juce::PropertiesFile> (dir.getChildFile ("R3W1ND.settings"), o);
    }

    void nameTracks (Engine& e, const juce::StringArray& names, bool stereo12)
    {
        for (int i = 0; i < names.size(); ++i)
        {
            Track t;
            t.name = names[i];
            t.stereoWithNext = stereo12 && i == 0;
            e.setTrack (i, t);
        }
    }

    const juce::StringArray rig { "Juno-106", "Juno-106 R", "TR-8S", "Sub 37", "Digitakt", "FM-1", "Vocal mic", "Space Echo" };

    // Feeds `seconds` of the jam onto the tape as fast as the disk allows.
    void prefill (Engine& e, Jam& jam, double seconds, const std::array<float, CH>& gain = { 1, 1, 1, 1, 1, 1, 1, 1 })
    {
        std::vector<float> buf ((size_t) SR / 10 * CH);
        const int blocks = (int) (seconds * 10.0);
        for (int b = 0; b < blocks; ++b)
        {
            jam.render (buf.data(), SR / 10);
            for (size_t i = 0; i < buf.size(); ++i) buf[i] *= gain[i % CH];
            e.testFeed (buf.data(), (uint32_t) SR / 10);
        }
    }

    void snapshot (MainComponent& mc, const juce::File& f, float scale, bool jpeg)
    {
        auto img = mc.createComponentSnapshot (mc.getLocalBounds(), true, scale);
        f.deleteFile();
        juce::FileOutputStream out (f);
        if (jpeg)
        {
            juce::JPEGImageFormat j;
            j.setQuality (0.93f);
            j.writeImageToStream (img, out);
        }
        else juce::PNGImageFormat().writeImageToStream (img, out);
    }

    void makePreviousTape (const juce::File& tapeFolder, const juce::String& device, const juce::StringArray& names,
                           int minutes, int64_t startMs)
    {
        // A tape left behind by the last session, written at a tiny sample rate so it is made in a moment
        // (the banner shows times, length and inputs; the rescued take gets real, if lo-fi, files).
        tapeFolder.createDirectory();
        const auto f = tapeFolder.getChildFile ("previous.r3tape");
        TapeWriter w;
        std::string err;
        w.create (f.getFullPathName().toStdString(), CH, 1000, (uint64_t) (minutes * 60 + 60) * 1000, startMs, err);
        Jam jam (1000.0);   // last night's music, at a sample rate just fine enough for the peaks
        jam.seekBar (40);
        std::vector<float> buf (1000 * CH);
        for (int s = 0; s < minutes * 60; ++s)
        {
            jam.render (buf.data(), 1000);
            w.write (buf.data(), 1000);
        }
        w.close();
        auto* o = new juce::DynamicObject();
        o->setProperty ("device", device);
        juce::Array<juce::var> ts;
        for (int i = 0; i < names.size(); ++i)
        {
            auto* t = new juce::DynamicObject();
            t->setProperty ("name", names[i]);
            t->setProperty ("stereo", i == 0);
            t->setProperty ("skip", false);
            ts.add (juce::var (t));
        }
        o->setProperty ("tracks", ts);
        f.withFileExtension ("json").replaceWithText (juce::JSON::toString (juce::var (o)));
    }

    // Where the takes go in the pictures: a believable place on a musician's Mac.
    juce::File takesFolder() { return juce::File ("/Users/swtdr34mz/Documents/R3W1ND Recordings"); }

    int64_t at (int y, int mo, int d, int h, int mi) { return juce::Time (y, mo - 1, d, h, mi, 0, 0, true).toMilliseconds(); }

    // ------------------------------------------------------------------------------------------
    // The film

    struct Key { double t; float x, y; bool down; };

    int film (const juce::File& out)
    {
        out.createDirectory();
        for (auto& f : out.findChildFiles (juce::File::findFiles, false, "f*.jpg")) f.deleteFile();
        auto settings = makeSettings (out.getChildFile ("settings"));
        Engine engine (*settings);
        engine.testDevice = "Scarlett 18i20";
        takesFolder().deleteRecursively();
        engine.setRecordingsFolder (takesFolder());
        engine.setWithMidi (false);
        engine.testPrepare (CH, SR);
        nameTracks (engine, rig, true);

        // 17 minutes of the evening already on the tape; the film starts at bar 64 of the sixth song.
        Jam jam (SR);
        const double prefillS = 17 * 60.0;
        jam.seekBar (574.0 - prefillS * Jam::bpm / 240.0);
        const int64_t filmStartMs = at (2026, 11, 28, 22, 31);
        engine.testSetStart (filmStartMs - (int64_t) (prefillS * 1000.0));
        prefill (engine, jam, prefillS);

        MainComponent mc (engine);
        mc.setSize (W, H);
        mc.filmMode();
        mc.filmRange (1);   // 5:00
        mc.filmStep();

        const auto layout = mc.filmLayout();
        auto centre = [&layout] (const char* name)
        {
            auto* a = layout.getProperty (name, {}).getArray();
            if (a == nullptr || a->size() < 4) return juce::Point<float> (W * 0.5f, H * 0.5f);
            return juce::Point<float> ((float) (*a)[0] + (float) (*a)[2] * 0.5f, (float) (*a)[1] + (float) (*a)[3] * 0.5f);
        };
        auto lanesRect = [&layout]
        {
            auto* a = layout.getProperty ("lanes", {}).getArray();
            return juce::Rectangle<float> ((float) (*a)[0], (float) (*a)[1], (float) (*a)[2], (float) (*a)[3]);
        }();
        // The tape inside the lanes (the same insets as Lanes::tapeArea).
        const auto tape = lanesRect.withTrimmedTop (26.0f).withTrimmedLeft (184.0f).withTrimmedRight (2.0f);
        const double zoomSpan = 120.0;
        const double selFromBack = 84.0, selToBack = 22.0;   // seconds before NOW, when the drag ends
        auto xBack = [&] (double secondsBack) { return tape.getRight() - (float) (secondsBack / zoomSpan) * tape.getWidth(); };

        const auto save = centre ("saveKey"), learn = centre ("learn"), takes = centre ("takesCard");
        const float laneY = tape.getY() + tape.getHeight() * 0.42f;
        // The drag happens while time runs on: the start point drifts left with the tape.
        const double dragT0 = 46.5, dragT1 = 48.6;
        std::vector<Key> keys {
            { 22.6, 820, 520, false }, { 24.15, save.x, save.y, false }, { 24.4, save.x, save.y, true }, { 24.62, save.x, save.y, false },
            { 26.2, save.x + 40, save.y + 30, false }, { 30.6, takes.x - 60, takes.y - 20, false }, { 33.6, takes.x - 40, takes.y - 16, false },
            { 38.6, learn.x - 220, learn.y - 80, false }, { 39.8, learn.x, learn.y, false }, { 40.0, learn.x, learn.y, true }, { 40.2, learn.x, learn.y, false },
            { 45.0, xBack (60), laneY + 120, false }, { dragT0 - 0.01, xBack (selFromBack + 0), laneY, false },
            { dragT0, xBack (selFromBack), laneY, true }, { dragT1, xBack (selToBack), laneY + 30, true }, { dragT1 + 0.05, xBack (selToBack), laneY + 30, false },
            { 49.7, save.x, save.y, false }, { 50.0, save.x, save.y, true }, { 50.2, save.x, save.y, false },
        };
        std::vector<std::pair<double, double>> hidden { { 0.0, 9.39 }, { 11.6, 22.59 }, { 34.2, 38.59 }, { 41.0, 44.99 }, { 51.2, 99.0 } };

        // The story opens with a power cut: at 7 s the tape of the session that was just cut off shows up as
        // "still here" and is saved at 11 s. The banner's button is placed only once it is shown.
        juce::AudioBuffer<float> audio (2, SPF * FPS * 60);
        audio.clear();
        juce::String meters = "KICK,LEVEL\n", cursor = "f,x,y,down,visible\n";
        juce::Array<juce::var> events;
        auto event = [&events] (double t, const juce::String& what)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("t", t);
            o->setProperty ("what", what);
            events.add (juce::var (o));
        };

        std::vector<float> buf ((size_t) SPF * CH);
        bool didSave1 = false, didLearn = false, didMidi1 = false, didMidi1Off = false, didMidi2 = false, didMidi2Off = false,
             didZoom = false, didSave2 = false, didRescue = false, didRescueSave = false, didFit = false;
        uint64_t selStart = 0;
        juce::Point<float> rescueBtn;

        for (int f = 0; f < FPS * 60; ++f)
        {
            const double t = (double) f / FPS;
            jam.render (buf.data(), SPF);
            engine.testFeed (buf.data(), (uint32_t) SPF);
            float kick = 0.0f, level = 0.0f;
            for (int i = 0; i < SPF; ++i)
            {
                const float* o = buf.data() + (size_t) i * CH;
                const float l = o[0] + o[2] * 0.85f + o[3] * 0.9f + o[4] * 0.7f + o[5] * 0.6f + o[7] * 0.45f;
                const float r = o[1] + o[2] * 0.85f + o[3] * 0.9f + o[4] * 0.5f + o[5] * 0.5f + o[7] * 0.65f;
                audio.setSample (0, f * SPF + i, std::tanh (l * 0.8f));
                audio.setSample (1, f * SPF + i, std::tanh (r * 0.8f));
                kick = juce::jmax (kick, std::abs (o[2]));
                level = juce::jmax (level, std::abs (l));
            }
            meters << juce::String (kick, 4) << "," << juce::String (level, 4) << "\n";

            const auto v = engine.view();
            if (! didSave1 && t >= 24.45) { didSave1 = true; mc.filmSave(); event (t, "save"); }
            if (! didLearn && t >= 40.05) { didLearn = true; mc.filmLearn(); event (t, "learn"); }
            if (! didMidi1 && t >= 41.6) { didMidi1 = true; engine.testMidi (juce::MidiMessage::controllerEvent (1, 64, 127)); event (t, "footswitch-learn"); }
            if (! didMidi1Off && t >= 41.8) { didMidi1Off = true; engine.testMidi (juce::MidiMessage::controllerEvent (1, 64, 0)); }
            if (! didMidi2 && t >= 43.6) { didMidi2 = true; engine.testMidi (juce::MidiMessage::controllerEvent (1, 64, 127)); event (t, "footswitch-save"); }
            if (! didMidi2Off && t >= 43.8) { didMidi2Off = true; engine.testMidi (juce::MidiMessage::controllerEvent (1, 64, 0)); }
            if (! didZoom && t >= 45.0) { didZoom = true; mc.filmLanes().zoomBy (zoomSpan / (engine.bufferMinutes() * 60.0)); event (t, "zoom"); }
            if (t >= dragT0 && t <= dragT1 + 0.02)
            {
                if (selStart == 0) selStart = v.total - (uint64_t) (selFromBack * SR);
                const double u = juce::jlimit (0.0, 1.0, (t - dragT0) / (dragT1 - dragT0));
                const double eased = 1.0 - std::pow (1.0 - u, 3.0);
                // The end of the drag: from the start point to 22 s before NOW (which keeps moving).
                const uint64_t endNow = v.total - (uint64_t) (selToBack * SR);
                const uint64_t end = selStart + (uint64_t) (eased * (double) (endNow - selStart));
                if (end > selStart + (uint64_t) SR) mc.filmLanes().select (selStart, end);
            }
            if (! didSave2 && t >= 50.05) { didSave2 = true; mc.filmSave(); event (t, "save-selection"); }
            if (! didFit && t >= 52.4) { didFit = true; mc.filmLanes().zoomFit(); }
            if (! didRescue && t >= 7.0)
            {
                didRescue = true;
                makePreviousTape (engine.testTapeFolder(), "Scarlett 18i20", rig, 41, filmStartMs + 7000 - (int64_t) 41 * 60000);
                engine.testReloadPrevious();
                event (t, "rescue");
            }
            if (! didRescueSave && t >= 11.05) { didRescueSave = true; mc.filmRescueSave(); event (t, "rescue-save"); }

            mc.filmStep();
            pump (1);
            if (didRescue && rescueBtn.x == 0.0f)
            {
                const auto l2 = mc.filmLayout();
                if (auto* a = l2.getProperty ("rescueSave", {}).getArray(); a != nullptr && (float) (*a)[2] > 0)
                {
                    rescueBtn = { (float) (*a)[0] + (float) (*a)[2] * 0.5f, (float) (*a)[1] + (float) (*a)[3] * 0.5f };
                    keys.push_back ({ 9.4, rescueBtn.x - 300, rescueBtn.y + 240, false });
                    keys.push_back ({ 10.75, rescueBtn.x, rescueBtn.y, false });
                    keys.push_back ({ 11.0, rescueBtn.x, rescueBtn.y, true });
                    keys.push_back ({ 11.2, rescueBtn.x, rescueBtn.y, false });
                    std::sort (keys.begin(), keys.end(), [] (const Key& a, const Key& b) { return a.t < b.t; });
                }
            }

            // The mouse: eased moves between the key points.
            float cx = keys.front().x, cy = keys.front().y;
            bool down = false;
            for (size_t k = 0; k + 1 < keys.size(); ++k)
                if (t >= keys[k].t && t < keys[k + 1].t)
                {
                    const double u = (t - keys[k].t) / (keys[k + 1].t - keys[k].t);
                    const double e = u * u * (3.0 - 2.0 * u);
                    cx = keys[k].x + (keys[k + 1].x - keys[k].x) * (float) e;
                    cy = keys[k].y + (keys[k + 1].y - keys[k].y) * (float) e;
                    down = keys[k].down;
                }
            if (t >= keys.back().t) { cx = keys.back().x; cy = keys.back().y; }
            bool visible = true;
            for (auto& h : hidden) if (t >= h.first && t <= h.second) visible = false;
            cursor << f << "," << juce::String (cx * SCALE, 1) << "," << juce::String (cy * SCALE, 1) << "," << (down ? 1 : 0) << "," << (visible ? 1 : 0) << "\n";

            snapshot (mc, out.getChildFile (juce::String::formatted ("f%05d.jpg", f)), SCALE, true);
            if (f % 150 == 0) std::printf ("frame %d\n", f), std::fflush (stdout);
        }
        waitForSave (engine);
        out.getChildFile ("takes").deleteRecursively();
        takesFolder().copyDirectoryTo (out.getChildFile ("takes"));   // edit_film.py shows the real files

        out.getChildFile ("meters.csv").replaceWithText (meters);
        out.getChildFile ("cursor.csv").replaceWithText (cursor);
        auto* ev = new juce::DynamicObject();
        ev->setProperty ("events", events);
        ev->setProperty ("layout", mc.filmLayout());
        ev->setProperty ("scale", SCALE);
        out.getChildFile ("events.json").replaceWithText (juce::JSON::toString (juce::var (ev)));
        {
            auto wf = out.getChildFile ("audio.wav");
            wf.deleteFile();
            std::unique_ptr<juce::OutputStream> os (new juce::FileOutputStream (wf));
            juce::WavAudioFormat wav;
            auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (SR).withNumChannels (2).withBitsPerSample (24);
            if (auto w = wav.createWriterFor (os, opts)) w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
        }
        std::printf ("film done\n");
        return 0;
    }

    // ------------------------------------------------------------------------------------------
    // Screenshots

    int scene (int n, const juce::File& png)
    {
        const auto dir = png.getParentDirectory().getChildFile ("scene" + juce::String (n));
        auto settings = makeSettings (dir.getChildFile ("settings"));
        takesFolder().deleteRecursively();
        Jam jam (SR);

        if (n == 3)   // the morning after: last night's tape is still there
        {
            makePreviousTape (dir.getChildFile ("settings").getChildFile ("R3W1ND Tape"), "Scarlett 18i20", rig, 47, at (2026, 11, 28, 23, 4));
        }

        if (n == 1) settings->setValue ("minutes", 30);
        Engine engine (*settings);
        engine.testDevice = "Scarlett 18i20";
        engine.setRecordingsFolder (takesFolder());
        engine.setWithMidi (n == 1);
        MainComponent mc (engine);   // made first: it presses SAVE when the footswitch is heard
        mc.setSize (1320, 860);
        mc.filmMode();

        if (n == 1)   // live show: half an hour on the tape, two takes, the footswitch set
        {
            engine.testPrepare (CH, SR);
            nameTracks (engine, rig, true);
            jam.seekBar (12);
            engine.testSetStart (at (2026, 11, 28, 22, 12));
            prefill (engine, jam, 11 * 60.0);
            engine.save (300);
            waitForSave (engine);
            engine.testForgetLastSave();
            prefill (engine, jam, 9 * 60.0);
            engine.learnTrigger (true);   // LEARN, then the footswitch
            engine.testMidi (juce::MidiMessage::controllerEvent (1, 64, 127));
            pump (50);
            engine.testMidi (juce::MidiMessage::controllerEvent (1, 64, 0));
            prefill (engine, jam, 4 * 60.0);
            engine.testMidi (juce::MidiMessage::controllerEvent (1, 64, 127));   // the footswitch: SAVE
            pump (50);
            waitForSave (engine);
            prefill (engine, jam, 6.0);
        }
        else if (n == 2)   // rehearsal: zoomed in, one exact part picked
        {
            engine.testPrepare (CH, SR);
            nameTracks (engine, { "Keys", "Keys R", "Drums", "Bass", "Percussion", "Lead", "Vocals", "Delay return" }, true);
            jam.seekBar (102 * 2 + 20);
            engine.testSetStart (at (2026, 11, 26, 19, 3));
            prefill (engine, jam, 7 * 60.0);
            engine.save (120);
            waitForSave (engine);
            engine.testForgetLastSave();
            prefill (engine, jam, 5 * 60.0);
            engine.save (180);
            waitForSave (engine);
            engine.testForgetLastSave();
            prefill (engine, jam, 4 * 60.0 + 20.0);
        }
        else   // the morning after: a new, quiet tape, the old one waiting
        {
            engine.testPrepare (CH, SR);
            nameTracks (engine, rig, true);
            jam.seekBar (102 * 3);
            engine.testSetStart (at (2026, 11, 29, 10, 14));
            prefill (engine, jam, 3 * 60.0 + 40.0, { 1, 1, 0, 0, 0.0f, 1, 1, 1 });   // only the Juno and the FM-1, softly
        }

        mc.filmRange (n == 1 ? 3 : 1);
        mc.filmStep();
        if (n == 2)
        {
            const auto v = engine.view();
            mc.filmLanes().zoomBy (150.0 / (engine.bufferMinutes() * 60.0));
            mc.filmLanes().select (v.total - (uint64_t) SR * 118, v.total - (uint64_t) SR * 46);
        }
        for (int i = 0; i < 40; ++i)   // let the meters, the reels and the notices settle
        {
            std::vector<float> buf ((size_t) SPF * CH);
            jam.render (buf.data(), SPF);
            if (n == 3) for (size_t k = 0; k < buf.size(); ++k) if (k % CH >= 2 && k % CH <= 4) buf[k] = 0.0f;
            engine.testFeed (buf.data(), (uint32_t) SPF);
            mc.filmStep();
            pump (5);
        }
        snapshot (mc, png, 1.0f, false);
        std::printf ("scene %d done\n", n);
        return 0;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    lang::set (lang::Language::english);
    const juce::String mode = argc > 1 ? argv[1] : "";
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    if (mode == "film" && argc > 2) return film (cwd.getChildFile (argv[2]));
    if (mode == "scene" && argc > 3) return scene (juce::String (argv[2]).getIntValue(), cwd.getChildFile (argv[3]));
    std::printf ("R3W1NDFilm film OUTDIR | R3W1NDFilm scene N OUT.png\n");
    return 1;
}
