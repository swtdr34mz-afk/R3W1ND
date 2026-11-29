#pragma once
// A made-up DAWless jam for test builds and the demo film: eight interface inputs played by eight
// imaginary devices, 128 BPM, songs of 96 bars with intro, grooves, a break, a breakdown and a drop,
// then a short pause. Deterministic: the same time gives the same sound.
//
//   in 1/2  Juno-106     pad, stereo        in 5  Digitakt     rim and shaker
//   in 3    TR-8S        kick, clap, hats   in 6  FM-1         FM arpeggio
//   in 4    Sub 37       bass               in 7  Vocal mic    (nothing but its noise floor)
//                                           in 8  Space Echo   the echo return of the FM-1 and the clap

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace swtd::r3w1nd
{
    class Jam
    {
    public:
        static constexpr int channels = 8;
        static constexpr double bpm = 128.0;
        static constexpr int songBars = 96, pauseBars = 6;

        explicit Jam (double sampleRate) : sr (sampleRate), echo ((size_t) (sampleRate * 2.0), 0.0f) {}

        static const char* deviceName (int input)
        {
            static const char* n[channels] = { "Juno-106", "Juno-106", "TR-8S", "Sub 37", "Digitakt", "FM-1", "Vocal mic", "Space Echo" };
            return input >= 0 && input < channels ? n[input] : "";
        }

        // Jump to a bar (time 0 = bar 0 of song 0).
        void seekBar (double bar) { n = (uint64_t) (bar * 4.0 * 60.0 / bpm * sr); lastStep = -1; }
        double barNow() const { return (double) n / sr * bpm / 240.0; }

        void render (float* out, int frames)
        {
            for (int i = 0; i < frames; ++i, ++n) tick (out + (size_t) i * channels);
        }

    private:
        struct Section { bool kick, clap, hats, bass, pad, lead, perc; float energy; };

        static Section sectionOf (int barInSong)
        {
            const int b = barInSong;
            if (b < 8)  return { false, false, true,  false, true,  false, false, 0.5f };
            if (b < 32) return { true,  true,  true,  true,  true,  false, true,  0.8f };
            if (b < 40) return { false, false, true,  false, true,  true,  false, 0.6f };
            if (b < 72) return { true,  true,  true,  true,  true,  true,  true,  0.9f };
            if (b < 76) return { false, false, false, false, true,  true,  false, 0.55f };
            if (b < songBars) return { true, true, true, true, true, true, true, 1.0f };
            return { false, false, false, false, false, false, false, 0.0f };
        }

        static float rnd (uint64_t k)   // stable 0..1
        {
            k ^= k >> 33; k *= 0xff51afd7ed558ccdull; k ^= k >> 33; k *= 0xc4ceb9fe1a85ec53ull; k ^= k >> 33;
            return (float) (k & 0xffffff) / (float) 0xffffff;
        }

        static double mtof (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

        void tick (float* o)
        {
            const double t = (double) n / sr;
            const double stepLen = 60.0 / bpm / 4.0;
            const long step = (long) (t / stepLen);
            const int bar = (int) (step / 16), s16 = (int) (step % 16);
            const int song = bar / (songBars + pauseBars), barInSong = bar % (songBars + pauseBars);
            const auto sec = sectionOf (barInSong);
            const int key = (song % 3) * 2 - 2;                    // every song in its own key
            static const int prog[4][4] = { { 57, 60, 64, 67 }, { 53, 57, 60, 64 }, { 48, 52, 55, 60 }, { 55, 59, 62, 67 } };   // Am F C G
            const auto& chord = prog[(barInSong / 2) % 4];

            if (step != lastStep)
            {
                lastStep = step;
                const uint64_t k = (uint64_t) step * 7919u + (uint64_t) song * 104729u;
                const float hum = 0.85f + 0.15f * rnd (k);
                const bool fill = barInSong % 8 == 7 && s16 >= 12;
                if (sec.kick && (s16 % 4 == 0 || (fill && s16 % 2 == 0))) { kickT = 0; kickV = hum * (s16 == 0 ? 1.0f : 0.9f); }
                if (sec.clap && (s16 == 4 || s16 == 12 || (fill && s16 == 15))) { clapT = 0; clapV = hum; }
                if (barInSong == 75 && s16 % (s16 < 8 ? 2 : 1) == 0) { clapT = 0; clapV = 0.3f + 0.7f * (float) s16 / 15.0f; }   // the roll into the drop
                if (sec.hats)
                {
                    if (s16 % 4 == 2) { ohatT = 0; ohatV = hum * 0.8f; }
                    else if (s16 % 2 == 0 || rnd (k + 3) < 0.35f) { hatT = 0; hatV = hum * (s16 % 2 == 0 ? 0.7f : 0.4f); }
                }
                if (sec.perc)
                {
                    if (s16 == 3 || s16 == 10 || (s16 == 14 && rnd (k + 5) < 0.6f)) { rimT = 0; rimV = hum; }
                    shakT = (s16 % 2 == 1) ? -0.022 : 0.0;   // swing: the off-sixteenths come late
                    shakV = hum * (s16 % 4 == 2 ? 0.9f : 0.5f);
                }
                static const char* bassPat = "x.xx.x.xx.x.xxx.";
                if (sec.bass && bassPat[s16] == 'x' && ! (barInSong % 8 == 7 && s16 > 11))
                {
                    bassT = 0;
                    bassV = hum;
                    bassNote = chord[0] - 24 + key + (s16 == 14 ? 7 : (s16 == 7 ? 12 : 0));
                }
                if (sec.lead && (s16 % 2 == 0 || barInSong >= 80) && rnd (k + 11) < 0.9f)
                {
                    leadT = 0;
                    leadV = hum * (barInSong >= 80 ? 1.0f : 0.75f);
                    static const int arp[8] = { 0, 2, 1, 3, 2, 1, 3, 0 };
                    leadNote = chord[arp[(s16 / 2 + barInSong) % 8]] + 12 + key + (s16 >= 8 && barInSong % 4 == 3 ? 12 : 0);
                }
            }

            const double dt = 1.0 / sr;
            auto noise = [this]() { seed = seed * 1664525u + 1013904223u; return (float) ((seed >> 8) & 0xffff) / 32768.0f - 1.0f; };

            // --- TR-8S
            float drums = 0.0f;
            if (kickT >= 0 && kickT < 0.6)
            {
                const double f = 46.0 + 160.0 * std::exp (-kickT * 38.0);
                kickPh += f * dt;
                drums += (float) (std::sin (kickPh * 6.283185307) * std::exp (-kickT * 6.5) * 0.9) * kickV;
                kickT += dt;
            }
            if (clapT >= 0 && clapT < 0.4)
            {
                const double a = clapT < 0.03 ? (std::fmod (clapT, 0.0105) < 0.004 ? 1.0 : 0.25) : std::exp (-(clapT - 0.03) * 16.0);
                const float nz = noise();
                clapBp1 += 0.35f * (nz - clapBp1);
                clapBp2 += 0.08f * (clapBp1 - clapBp2);
                clapOut = (float) ((clapBp1 - clapBp2) * a * 1.4) * clapV;
                drums += clapOut;
                clapT += dt;
            }
            else clapOut = 0.0f;
            auto hat = [&] (double& T, float v, double decay)
            {
                if (T < 0 || T > 0.6) return;
                const float nz = noise();
                hatLp += 0.6f * (nz - hatLp);
                drums += (nz - hatLp) * (float) std::exp (-T * decay) * 0.35f * v;
                T += dt;
            };
            hat (hatT, hatV, 55.0);
            hat (ohatT, ohatV, 11.0);
            o[2] = (float) std::tanh (drums * 1.2 * (0.7 + 0.3 * sec.energy)) * 0.72f;

            // --- Digitakt: rim and shaker
            float perc = 0.0f;
            if (rimT >= 0 && rimT < 0.08) { perc += (float) (std::sin (rimT * 6.283185307 * 1750.0) * std::exp (-rimT * 70.0) * 0.5) * rimV; rimT += dt; }
            shakT += dt;
            if (sec.perc && shakT >= 0 && shakT < 0.12)
            {
                const float nz = noise();
                shakLp += 0.45f * (nz - shakLp);
                perc += (nz - shakLp) * (float) (std::sin (std::min (shakT * 40.0, 3.14159)) * std::exp (-shakT * 25.0) * 0.28) * shakV;
            }
            o[4] = perc;

            // --- Sub 37: saw through a sweeping low-pass
            float bass = 0.0f;
            if (bassT >= 0 && bassT < 0.5)
            {
                bassPh += mtof (bassNote) * dt;
                const float saw = (float) (2.0 * (bassPh - std::floor (bassPh)) - 1.0);
                const float cut = (float) (0.02 + 0.22 * std::exp (-bassT * 16.0));
                bassLp1 += cut * (saw - bassLp1);
                bassLp2 += cut * (bassLp1 - bassLp2);
                bass = (float) std::tanh (bassLp2 * 2.2) * (float) std::min (1.0, bassT * 400.0) * (float) std::exp (-bassT * 3.5) * 0.55f * bassV;
                bassT += dt;
            }
            o[3] = bass;

            // --- Juno-106: four detuned saws per side, slow filter, slow swell
            const double padTarget = sec.pad ? (barInSong >= 72 && barInSong < 76 ? 1.0 : 0.6) : 0.0;
            padAmp += (padTarget - padAmp) * (1.0 / (sr * 0.8));
            float padL = 0.0f, padR = 0.0f;
            for (int v = 0; v < 4; ++v)
            {
                const double f = mtof (chord[v] + key);
                padPhL[(size_t) v] += f * 1.0031 * dt;
                padPhR[(size_t) v] += f * 0.9968 * dt;
                padL += (float) (2.0 * (padPhL[(size_t) v] - std::floor (padPhL[(size_t) v])) - 1.0);
                padR += (float) (2.0 * (padPhR[(size_t) v] - std::floor (padPhR[(size_t) v])) - 1.0);
            }
            const float pc = (float) (0.025 + 0.02 * std::sin (t * 0.31) + 0.01 * sec.energy);
            padLpL += pc * (padL - padLpL);
            padLpR += pc * (padR - padLpR);
            o[0] = padLpL * 0.11f * (float) padAmp;
            o[1] = padLpR * 0.11f * (float) padAmp;

            // --- FM-1: two-operator bell arpeggio
            float lead = 0.0f;
            if (leadT >= 0 && leadT < 0.6)
            {
                const double f = mtof (leadNote);
                leadPh += f * dt;
                leadMod += f * 2.0 * dt;
                const double idx = 2.6 * std::exp (-leadT * 9.0);
                lead = (float) (std::sin (leadPh * 6.283185307 + idx * std::sin (leadMod * 6.283185307)) * std::exp (-leadT * 6.0) * 0.32) * leadV;
                leadT += dt;
            }
            o[5] = lead;

            // --- vocal mic: nobody sang, only its noise floor
            o[6] = noise() * 0.00025f;

            // --- Space Echo: 3/16 delay with feedback, darker every round
            const size_t d = (size_t) (stepLen * 3.0 * sr);
            const size_t w = echoPos % echo.size(), r = (echoPos + echo.size() - d) % echo.size();
            echoLp += 0.25f * (echo[r] - echoLp);
            const float in = lead * 0.7f + clapOut * 0.25f;
            echo[w] = in + echoLp * 0.48f;
            ++echoPos;
            o[7] = echoLp * 0.8f;
            if (barInSong >= 72 && barInSong < 76)   // the riser before the drop, on the echo return
            {
                const double u = ((double) (barInSong - 72) * 16.0 + s16 + std::fmod (t, stepLen) / stepLen) / 64.0;
                const float nz = noise();
                riserLp += (float) (0.02 + 0.5 * u * u) * (nz - riserLp);
                o[7] += riserLp * (float) (u * u * 0.5);
            }
        }

        double sr;
        uint64_t n = 0;
        long lastStep = -1;
        uint32_t seed = 41;
        double kickT = -1, clapT = -1, hatT = -1, ohatT = -1, rimT = -1, shakT = -1, bassT = -1, leadT = -1;
        float kickV = 0, clapV = 0, hatV = 0, ohatV = 0, rimV = 0, shakV = 0, bassV = 0, leadV = 0;
        double kickPh = 0, bassPh = 0, leadPh = 0, leadMod = 0, padAmp = 0;
        int bassNote = 45, leadNote = 69;
        std::array<double, 4> padPhL {}, padPhR {};
        float riserLp = 0, clapBp1 = 0, clapBp2 = 0, clapOut = 0, hatLp = 0, shakLp = 0, bassLp1 = 0, bassLp2 = 0, padLpL = 0, padLpR = 0, echoLp = 0;
        std::vector<float> echo;
        size_t echoPos = 0;
    };
}
