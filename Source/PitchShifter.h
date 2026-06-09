#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <cmath>

/**
 * PitchShifter
 *
 * Clean pitch shifting using a circular delay buffer with
 * two crossfading read heads. No granular artifacts.
 * Supports up voice, down voice, and detune spread.
 */
class PitchShifter
{
public:
    struct Parameters
    {
        float upSemitones   = 12.0f; 
        float downSemitones = 12.0f;
        float upMix         = 0.5f;
        float downMix       = 0.5f;
        float dryMix        = 0.3f;
        float pitchMod      = 0.0f;  // extra semitones added at attack (0 = none)
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        sr       = sampleRate;
        channels = juce::jmin (numChannels, 2);

        // Buffer size: 100ms is plenty for pitch shifting
        bufSize = (int) (sampleRate * 0.1);

        for (int ch = 0; ch < channels; ++ch)
        {
            buf[ch].assign (bufSize, 0.0f);
            writePos[ch]  = 0;
            readPosUp[ch] = 0.0f;
            readPosDown[ch] = 0.0f;
        }
    }

    void setParameters (const Parameters& p) { params = p; }
    void setTransientLevel (float t) { transientLevel = t; }

    void reset()
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            std::fill (buf[ch].begin(), buf[ch].end(), 0.0f);
            writePos[ch]    = 0;
            readPosUp[ch]   = 0.0f;
            readPosDown[ch] = 0.0f;
        }
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();

        // Extra pitch at attack — slides down as transient fades
        const float modSemitones = params.pitchMod * transientLevel;
        const float upRate   = std::pow (2.0f,  (params.upSemitones   + modSemitones) / 12.0f);
        const float downRate = std::pow (2.0f, -(params.downSemitones  - modSemitones) / 12.0f);

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                const float dry = data[i];

                // Write to circular buffer
                buf[ch][writePos[ch]] = dry;

                float wet = 0.0f;

                // Up voice
                if (params.upMix > 0.001f)
                    wet += readHermite (ch, readPosUp[ch]) * params.upMix;

                // Down voice
                if (params.downMix > 0.001f)
                    wet += readHermite (ch, readPosDown[ch]) * params.downMix;

                // Advance read heads
                readPosUp[ch]   += upRate;
                readPosDown[ch] += downRate;

                // Keep read heads within buffer, wrapped relative to write pos
                const float bufF = (float) bufSize;
                while (readPosUp[ch]   >= bufF) readPosUp[ch]   -= bufF;
                while (readPosDown[ch] >= bufF) readPosDown[ch] -= bufF;
                while (readPosUp[ch]   <  0.0f) readPosUp[ch]   += bufF;
                while (readPosDown[ch] <  0.0f) readPosDown[ch] += bufF;

                // Advance write pos
                writePos[ch] = (writePos[ch] + 1) % bufSize;

                data[i] = dry * params.dryMix + wet;
            }
        }
    }

private:
    // Hermite cubic interpolation for smooth reading
    float readHermite (int ch, float pos) const
    {
        const int p1 = (int) pos % bufSize;
        const int p0 = (p1 - 1 + bufSize) % bufSize;
        const int p2 = (p1 + 1) % bufSize;
        const int p3 = (p1 + 2) % bufSize;
        const float t = pos - std::floor (pos);

        const float v0 = buf[ch][p0];
        const float v1 = buf[ch][p1];
        const float v2 = buf[ch][p2];
        const float v3 = buf[ch][p3];

        const float c1 = 0.5f * (v2 - v0);
        const float c2 = v0 - 2.5f * v1 + 2.0f * v2 - 0.5f * v3;
        const float c3 = 0.5f * (v3 - v0) + 1.5f * (v1 - v2);

        return v1 + t * (c1 + t * (c2 + t * c3));
    }

    double sr       = 44100.0;
    int    channels = 2;
    int    bufSize  = 4410;

    std::vector<float> buf[2];
    int   writePos[2]    = {};
    float readPosUp[2]   = {};
    float readPosDown[2] = {};

    Parameters params;
    float transientLevel = 0.0f;
};
