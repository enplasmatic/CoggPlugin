#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <random>

/**
 * GranularPitchShifter
 *
 * A real-time granular pitch shifter supporting three simultaneous pitch voices:
 *   - Voice A: shift up   (0–24 semitones)
 *   - Voice B: shift down (0–24 semitones)
 *   - Detune:  ±N Hz spread between two sub-voices for chorus width
 *
 * Algorithm:
 *   Each channel owns a circular delay buffer. A pool of Grain objects reads
 *   from that buffer at a playback rate equal to the desired pitch ratio.
 *   Grains are windowed with a Hann envelope and overlap-added. A scatter
 *   parameter randomises grain start positions slightly for industrial texture.
 *
 * Usage:
 *   1. Call prepare() once before playback starts.
 *   2. Call setParameters() any time to update pitch/mix values.
 *   3. Call process() per audio block — processes in-place.
 */
class GranularPitchShifter
{
public:
    static constexpr int kMaxGrains    = 16;
    static constexpr int kMaxChannels  = 2;
    static constexpr int kBufSizeSec   = 3;   // circular buffer length in seconds

    struct Parameters
    {
        float upSemitones   = 12.0f;  // 0–24
        float downSemitones = 12.0f;  // 0–24
        float detuneHz      = 2.0f;   // 0–20 Hz spread
        float grainMs       = 60.0f;  // 10–200 ms
        float scatter       = 0.2f;   // 0–1, randomises grain start phase
        float upMix         = 0.5f;   // 0–1
        float downMix       = 0.5f;   // 0–1
        float dryMix        = 0.3f;   // 0–1
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        sr          = sampleRate;
        channels    = juce::jmin (numChannels, kMaxChannels);
        bufSize     = static_cast<int> (sampleRate * kBufSizeSec);

        for (int ch = 0; ch < channels; ++ch)
        {
            circBuf[ch].assign (bufSize, 0.0f);
            writePos[ch] = 0;
        }

        updateGrainPool();
        rng.seed (42);
    }

    void setParameters (const Parameters& p)
    {
        params = p;
        updateGrainPool();
    }

    void reset()
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            std::fill (circBuf[ch].begin(), circBuf[ch].end(), 0.0f);
            writePos[ch]  = 0;
            inputEnv[ch]  = 0.0f;
        }
        for (auto& pool : grains)
            for (auto& g : pool)
                g.active = false;
    }

    // Process in-place. Buffer layout: buffer[ch][sample]
    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);

            const float attackCoef  = 1.0f - std::exp (-1.0f / (kEnvAttack  * (float) sr));
            const float releaseCoef = 1.0f - std::exp (-1.0f / (kEnvRelease * (float) sr));

            for (int i = 0; i < numSamples; ++i)
            {
                // Track input envelope
                const float level = std::abs (data[i]);
                if (level > inputEnv[ch])
                    inputEnv[ch] += attackCoef  * (level - inputEnv[ch]);
                else
                    inputEnv[ch] += releaseCoef * (level - inputEnv[ch]);

                // When input is near-silent, decay the circular buffer toward zero
                // so grains don't pick up stale audio from previous notes
                float writeSample = data[i];
                if (inputEnv[ch] < 0.001f)
                {
                    writeSample = circBuf[ch][writePos[ch]] * 0.3f; // very fast decay
                    // Kill all active grains so nothing plays through
                    for (auto& g : grains[ch])
                        g.active = false;
                }

                // Write to circular buffer
                circBuf[ch][writePos[ch]] = writeSample;

                // Sum all active grains for this channel
                float wet = 0.0f;
                for (auto& g : grains[ch])
                    wet += tickGrain (g, ch);

                // Spawn new grains as needed
                spawnGrains (ch);

                // Crossfade dry/wet
                data[i] = data[i] * params.dryMix + wet;

                writePos[ch] = (writePos[ch] + 1) % bufSize;
            }
        }
    }

private:
    //==========================================================================
    struct Grain
    {
        bool   active       = false;
        float  readPos      = 0.0f;   // fractional read position in circ buf
        float  playRate     = 1.0f;   // < 1 = down, > 1 = up
        float  amplitude    = 1.0f;
        int    grainLen     = 0;      // samples
        int    samplesDone  = 0;
        float  pan          = 1.0f;   // for future stereo spread
    };

    //==========================================================================
    double sr       = 44100.0;
    int    channels = 2;
    int    bufSize  = 0;

    std::vector<float>              circBuf[kMaxChannels];
    int                             writePos[kMaxChannels] = {};
    std::array<Grain, kMaxGrains>   grains[kMaxChannels];

    Parameters  params;
    std::mt19937 rng;

    // Input level tracker — used to decay the circular buffer when input is silent
    // so stale audio doesn't bleed into new notes
    float inputEnv[kMaxChannels] = {};
    static constexpr float kEnvAttack  = 0.001f;   // 1ms
    static constexpr float kEnvRelease = 0.080f;   // 80ms

    // Tracks when the next grain should be spawned per voice per channel
    // Voices: 0 = up, 1 = down, 2 = detune+, 3 = detune-
    static constexpr int kNumVoices = 4;
    int nextSpawnCountdown[kMaxChannels][kNumVoices] = {};

    //==========================================================================
    void updateGrainPool()
    {
        // Reset spawn countdowns so new params take effect quickly
        for (int ch = 0; ch < kMaxChannels; ++ch)
            for (int v = 0; v < kNumVoices; ++v)
                nextSpawnCountdown[ch][v] = 0;
    }

    float pitchRatio (float semitones) const
    {
        return std::pow (2.0f, semitones / 12.0f);
    }

    // Hann window value for position t in [0, 1]
    static float hann (float t)
    {
        return 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * t));
    }

    // Read a sample from the circular buffer at a fractional position
    float readCirc (int ch, float pos) const
    {
        const int p0 = static_cast<int> (pos) % bufSize;
        const int p1 = (p0 + 1) % bufSize;
        const float frac = pos - std::floor (pos);
        return circBuf[ch][p0] * (1.0f - frac) + circBuf[ch][p1] * frac;
    }

    // Advance one grain by one sample; returns its output sample
    float tickGrain (Grain& g, int ch)
    {
        if (!g.active) return 0.0f;

        const float t      = static_cast<float> (g.samplesDone) / static_cast<float> (g.grainLen);
        const float window = hann (t);

        // Map grain readPos back into circular buffer (behind write head)
        float absPos = static_cast<float> (writePos[ch]) - static_cast<float> (bufSize) + g.readPos;
        while (absPos < 0.0f) absPos += static_cast<float> (bufSize);

        const float sample = readCirc (ch, std::fmod (absPos, static_cast<float> (bufSize)));

        g.readPos      += g.playRate;
        g.samplesDone  += 1;

        if (g.samplesDone >= g.grainLen)
            g.active = false;

        return sample * window * g.amplitude;
    }

    // Attempt to spawn grains for each voice if their countdown has elapsed
    void spawnGrains (int ch)
    {
        const int grainLen = static_cast<int> (params.grainMs * sr / 1000.0);
        const int overlap  = 4; // grains per grain-length
        const int hopLen   = juce::jmax (1, grainLen / overlap);

        // Voice definitions: {rate, mixAmp, voiceIndex}
        struct VoiceDef { float rate; float amp; int idx; };
        const VoiceDef voices[kNumVoices] = {
            { pitchRatio ( params.upSemitones),   params.upMix   * 0.5f, 0 },
            { pitchRatio (-params.downSemitones),  params.downMix * 0.5f, 1 },
            { pitchRatio ( params.upSemitones) * (1.0f + params.detuneHz / 440.0f), params.upMix * 0.25f, 2 },
            { pitchRatio (-params.downSemitones) * (1.0f - params.detuneHz / 440.0f), params.downMix * 0.25f, 3 },
        };

        std::uniform_real_distribution<float> scatterDist (-1.0f, 1.0f);

        for (auto& v : voices)
        {
            if (v.amp < 0.001f) continue;

            auto& countdown = nextSpawnCountdown[ch][v.idx];
            if (--countdown > 0) continue;

            // Find a free grain slot
            Grain* slot = nullptr;
            for (auto& g : grains[ch])
                if (!g.active) { slot = &g; break; }

            if (slot)
            {
                const float scatterSamples = params.scatter * grainLen * 0.5f;
                const float startOffset    = scatterSamples * scatterDist (rng);

                slot->active     = true;
                slot->grainLen   = grainLen;
                slot->samplesDone = 0;
                slot->playRate   = v.rate;
                slot->amplitude  = v.amp;
                // Start reading from the recent past; scatter jitters around that
                slot->readPos    = static_cast<float> (bufSize) - static_cast<float> (grainLen) * 0.5f + startOffset;
            }

            // Schedule next grain for this voice
            countdown = hopLen;
        }
    }
};
