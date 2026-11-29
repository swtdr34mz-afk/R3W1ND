#pragma once
// A made-up DAWless jam for test builds and the demo film: eight interface inputs played by eight
// imaginary devices, 128 BPM, songs of 96 bars with intro, grooves, a break, a breakdown and a drop,
// then a short pause. Deterministic: the same time gives the same sound.
//
// Dark dub techno in minor keys.
//   in 1/2  Juno-106     pad, stereo        in 5  Digitakt     rim and shaker
//   in 3    TR-8S        kick, clap, hats   in 6  FM-1         dub chord stabs
//   in 4    Sub 37       rolling sub bass   in 7  Vocal mic    (nothing but its noise floor)
//                                           in 8  Space Echo   the echo return of the stabs and the clap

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
            const int key = (song % 3 == 1) ? -4 : ((song % 3 == 2) ? -7 : 0);   // A minor, F minor, D minor
            // Dark and slow: i9 for four bars, VImaj9 for two, v7 for two.
            static const int chords[3][5] = { { 57, 60, 64, 67, 71 }, { 53, 57, 60, 64, 67 }, { 52, 55, 59, 62, 64 } };
            const int ci = (barInSong % 8) < 4 ? 0 : ((barInSong % 8) < 6 ? 1 : 2);
            const auto& chord = chords[ci];

            if (step != lastStep)
            {
                lastStep = step;
                const uint64_t k = (uint64_t) step * 7919u + (uint64_t) song * 104729u;
                const float hum = 0.86f + 0.14f * rnd (k);
                const bool fill = barInSong % 16 == 15 && s16 >= 12;
                if (sec.kick && s16 % 4 == 0 && ! fill) { kickT = 0; kickV = hum; }
                if (sec.clap && (s16 == 4 || s16 == 12)) { clapT = 0; clapV = hum * 0.8f; }
                if (barInSong == 75 && s16 % (s16 < 8 ? 4 : 2) == 0) { clapT = 0; clapV = 0.25f + 0.6f * (float) s16 / 15.0f; }
                if (sec.hats)
                {
                    if (s16 % 4 == 2) { ohatT = 0; ohatV = hum * 0.55f; }
                    else { hatT = 0; hatV = hum * (s16 % 2 == 0 ? 0.42f : 0.22f + 0.15f * rnd (k + 3)); }
                }
                if (sec.perc)
                {
                    if (s16 == 6 || s16 == 11 || (s16 == 15 && rnd (k + 5) < 0.5f)) { rimT = 0; rimV = hum * 0.7f; }
                    shakT = (s16 % 2 == 1) ? -0.02 : 0.0;
                    shakV = hum * (s16 % 4 == 2 ? 0.7f : 0.35f);
                }
                // Rolling bass: the off-sixteenths, the root of the chord, an octave now and then.
                static const char* bassPat = ".xx..xx..xx..x.x";
                if (sec.bass && bassPat[s16] == 'x')
                {
                    bassT = 0;
                    bassV = hum * (s16 % 4 == 1 ? 1.0f : 0.8f);
                    bassNote = chord[0] - 24 + key + (s16 == 15 ? 12 : 0);
                }
                // Dub stab: a short chord on the off-beats, mostly into the echo.
                static const char* stabPat = "..x.......x..x..";
                if (sec.lead && stabPat[s16] == 'x' && rnd (k + 11) < (barInSong >= 76 ? 0.95f : 0.8f))
                {
                    leadT = 0;
                    leadV = hum * (barInSong >= 76 ? 1.0f : 0.8f);
                    stabRoot = key;
                    stabChord = ci;
                }
            }

            const double dt = 1.0 / sr;
            auto noise = [this]() { seed = seed * 1664525u + 1013904223u; return (float) ((seed >> 8) & 0xffff) / 32768.0f - 1.0f; };

            // --- TR-8S: a deep kick, a clap with a dark tail, hats
            float drums = 0.0f;
            if (kickT >= 0 && kickT < 0.9)
            {
                const double f = 41.0 + 120.0 * std::exp (-kickT * 30.0);
                kickPh += f * dt;
                const double click = std::exp (-kickT * 400.0) * 0.25;
                drums += (float) ((std::sin (kickPh * 6.283185307) * std::exp (-kickT * 4.2) + click) * 0.95) * kickV;
                kickT += dt;
            }
            if (clapT >= 0 && clapT < 0.9)
            {
                const double a = clapT < 0.03 ? (std::fmod (clapT, 0.0105) < 0.004 ? 1.0 : 0.25) : std::exp (-(clapT - 0.03) * 7.0) * 0.55;
                const float nz = noise();
                clapBp1 += 0.22f * (nz - clapBp1);
                clapBp2 += 0.05f * (clapBp1 - clapBp2);
                clapOut = (float) ((clapBp1 - clapBp2) * a * 1.3) * clapV;
                drums += clapOut;
                clapT += dt;
            }
            else clapOut = 0.0f;
            auto hat = [&] (double& T, float v, double decay)
            {
                if (T < 0 || T > 0.6) return;
                const float nz = noise();
                hatLp += 0.7f * (nz - hatLp);
                drums += (nz - hatLp) * (float) std::exp (-T * decay) * 0.3f * v;
                T += dt;
            };
            hat (hatT, hatV, 70.0);
            hat (ohatT, ohatV, 14.0);
            o[2] = (float) std::tanh (drums * 1.1 * (0.75 + 0.25 * sec.energy)) * 0.72f;

            // --- Digitakt: rim and a soft shaker
            float perc = 0.0f;
            if (rimT >= 0 && rimT < 0.08) { perc += (float) (std::sin (rimT * 6.283185307 * 1250.0) * std::exp (-rimT * 60.0) * 0.4) * rimV; rimT += dt; }
            shakT += dt;
            if (sec.perc && shakT >= 0 && shakT < 0.12)
            {
                const float nz = noise();
                shakLp += 0.4f * (nz - shakLp);
                perc += (nz - shakLp) * (float) (std::sin (std::min (shakT * 40.0, 3.14159)) * std::exp (-shakT * 28.0) * 0.22) * shakV;
            }
            o[4] = perc;

            // --- Sub 37: sine sub with a little saw, low and round
            float bass = 0.0f;
            if (bassT >= 0 && bassT < 0.4)
            {
                bassPh += mtof (bassNote) * dt;
                const double ph = bassPh - std::floor (bassPh);
                const float saw = (float) (2.0 * ph - 1.0);
                const float sine = (float) std::sin (ph * 6.283185307);
                const float cut = (float) (0.012 + 0.05 * std::exp (-bassT * 22.0));
                bassLp1 += cut * (saw - bassLp1);
                bassLp2 += cut * (bassLp1 - bassLp2);
                const float env = (float) std::min (1.0, bassT * 300.0) * (float) std::exp (-bassT * 7.0);
                bass = (sine * 0.75f + (float) std::tanh (bassLp2 * 3.0) * 0.45f) * env * 0.85f * bassV;
                bassT += dt;
            }
            o[3] = bass;

            // --- Juno-106: a wide, dark minor-ninth pad, slowly breathing
            const double padTarget = sec.pad ? (barInSong >= 72 && barInSong < 76 ? 1.0 : 0.65) : 0.0;
            padAmp += (padTarget - padAmp) * (1.0 / (sr * 1.6));
            float padL = 0.0f, padR = 0.0f;
            for (int v = 0; v < 5; ++v)
            {
                const double f = mtof (chord[v] + key - 12 * (v == 0 ? 1 : 0));
                padPhL[(size_t) v] += f * 1.0024 * dt;
                padPhR[(size_t) v] += f * 0.9977 * dt;
                padL += (float) (2.0 * (padPhL[(size_t) v] - std::floor (padPhL[(size_t) v])) - 1.0);
                padR += (float) (2.0 * (padPhR[(size_t) v] - std::floor (padPhR[(size_t) v])) - 1.0);
            }
            const float pc = (float) (0.010 + 0.007 * std::sin (t * 0.19) + 0.004 * sec.energy);
            padLpL += pc * (padL - padLpL);
            padLpR += pc * (padR - padLpR);
            padLp2L += pc * (padLpL - padLp2L);
            padLp2R += pc * (padLpR - padLp2R);
            o[0] = padLp2L * 0.24f * (float) padAmp;
            o[1] = padLp2R * 0.24f * (float) padAmp;

            // --- FM-1: the dub chord stab, short and filtered
            float stab = 0.0f;
            if (leadT >= 0 && leadT < 0.35)
            {
                float sum = 0.0f;
                for (int v = 0; v < 4; ++v)
                {
                    stabPh[(size_t) v] += mtof (chords[stabChord][v] + stabRoot) * dt;
                    sum += (float) (2.0 * (stabPh[(size_t) v] - std::floor (stabPh[(size_t) v])) - 1.0);
                }
                const float cut = (float) (0.02 + 0.12 * std::exp (-leadT * 30.0));
                stabLp1 += cut * (sum - stabLp1);
                stabLp2 += cut * (stabLp1 - stabLp2);
                stab = stabLp2 * (float) (std::exp (-leadT * 14.0) * 0.28) * leadV;
                leadT += dt;
            }
            o[5] = stab;

            // --- vocal mic: nobody sang, only its noise floor
            o[6] = noise() * 0.00025f;

            // --- Space Echo: 3/16 delay, long feedback, darker every round – the dub space
            const size_t d = (size_t) (stepLen * 3.0 * sr);
            const size_t w = echoPos % echo.size(), r = (echoPos + echo.size() - d) % echo.size();
            echoLp += 0.12f * (echo[r] - echoLp);
            const float in = stab * 1.1f + clapOut * 0.2f;
            echo[w] = in + echoLp * 0.62f;
            ++echoPos;
            o[7] = echoLp * 0.9f;
            if (barInSong >= 72 && barInSong < 76)   // the riser before the drop
            {
                const double u = ((double) (barInSong - 72) * 16.0 + s16 + std::fmod (t, stepLen) / stepLen) / 64.0;
                const float nz = noise();
                riserLp += (float) (0.02 + 0.4 * u * u) * (nz - riserLp);
                o[7] += riserLp * (float) (u * u * 0.4);
            }
        }

        double sr;
        uint64_t n = 0;
        long lastStep = -1;
        uint32_t seed = 41;
        double kickT = -1, clapT = -1, hatT = -1, ohatT = -1, rimT = -1, shakT = -1, bassT = -1, leadT = -1;
        float kickV = 0, clapV = 0, hatV = 0, ohatV = 0, rimV = 0, shakV = 0, bassV = 0, leadV = 0;
        double kickPh = 0, bassPh = 0, padAmp = 0;
        int bassNote = 45;
        std::array<double, 5> padPhL {}, padPhR {};
        std::array<double, 4> stabPh {};
        int stabRoot = 0, stabChord = 0;
        float padLp2L = 0, padLp2R = 0, stabLp1 = 0, stabLp2 = 0;
        float riserLp = 0, clapBp1 = 0, clapBp2 = 0, clapOut = 0, hatLp = 0, shakLp = 0, bassLp1 = 0, bassLp2 = 0, padLpL = 0, padLpR = 0, echoLp = 0;
        std::vector<float> echo;
        size_t echoPos = 0;
    };
}
