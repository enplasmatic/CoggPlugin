#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <cmath>

/**
 * PitchShifter — overlap-add with cosine crossfade
 *
 * Two read heads per voice, each with an independent cosine fade envelope.
 * Heads are offset by half the window size. When a head reaches the end
 * of its window, it resets to the write position and fades back in while
 * the other head carries the signal. This produces click-free pitch shifting.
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
        float pitchMod      = 0.0f;
    };

    void prepare (double sampleRate, int, int numChannels)
    {
        sr       = sampleRate;
        channels = juce::jmin (numChannels, 2);

        // Window: 80ms
        windowSize = (int) (sampleRate * 0.08);
        bufSize    = windowSize * 4;

        for (int ch = 0; ch < channels; ++ch)
        {
            buf[ch].assign (bufSize, 0.0f);
            writePos[ch] = 0;
            for (int h = 0; h < 4; ++h)
            {
                // Heads A (0,2) start at 0, heads B (1,3) start halfway
                readPos[ch][h] = (h % 2 == 0) ? 0.0f : (float) (windowSize / 2);
                fadePos[ch][h] = (h % 2 == 0) ? 0     : windowSize / 2;
            }
        }
    }

    void setParameters (const Parameters& p) { params = p; }
    void setTransientLevel (float t)          { transientLevel = t; }

    void reset()
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            std::fill (buf[ch].begin(), buf[ch].end(), 0.0f);
            writePos[ch] = 0;
            for (int h = 0; h < 4; ++h)
            {
                readPos[ch][h] = (h % 2 == 0) ? 0.0f : (float) (windowSize / 2);
                fadePos[ch][h] = (h % 2 == 0) ? 0     : windowSize / 2;
            }
        }
        transientLevel = 0.0f;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();

        const float modSemitones = params.pitchMod * transientLevel;
        const float upRate   = std::pow (2.0f,  (params.upSemitones   + modSemitones) / 12.0f);
        const float downRate = std::pow (2.0f, -(params.downSemitones  - modSemitones) / 12.0f);

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                buf[ch][writePos[ch]] = data[i];

                float wet = 0.0f;

                if (params.upMix > 0.001f)
                    wet += processVoice (ch, 0, upRate) * params.upMix;

                if (params.downMix > 0.001f)
                    wet += processVoice (ch, 1, downRate) * params.downMix;

                writePos[ch] = (writePos[ch] + 1) % bufSize;
                data[i] = data[i] * params.dryMix + wet;
            }
        }
    }

private:
    float processVoice (int ch, int voice, float rate)
    {
        const int hA = voice * 2;
        const int hB = voice * 2 + 1;
        const float wf = (float) windowSize;

        // Cosine envelope — two heads always sum to 1.0
        const float envA = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                     * (float) fadePos[ch][hA] / wf);
        const float envB = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                     * (float) fadePos[ch][hB] / wf);

        const float out = readHermite (ch, readPos[ch][hA]) * envA
                        + readHermite (ch, readPos[ch][hB]) * envB;

        readPos[ch][hA] = std::fmod (readPos[ch][hA] + rate, (float) bufSize);
        readPos[ch][hB] = std::fmod (readPos[ch][hB] + rate, (float) bufSize);

        fadePos[ch][hA] = (fadePos[ch][hA] + 1) % windowSize;
        fadePos[ch][hB] = (fadePos[ch][hB] + 1) % windowSize;

        // When a head completes its window, snap it back near the write head
        if (fadePos[ch][hA] == 0)
            readPos[ch][hA] = (float) ((writePos[ch] - windowSize + bufSize) % bufSize);
        if (fadePos[ch][hB] == 0)
            readPos[ch][hB] = (float) ((writePos[ch] - windowSize + bufSize) % bufSize);

        return out;
    }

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

    double sr         = 44100.0;
    int    channels   = 2;
    int    windowSize = 3528;
    int    bufSize    = 14112;

    std::vector<float> buf[2];
    int   writePos[2]    = {};
    float readPos[2][4]  = {};
    int   fadePos[2][4]  = {};

    Parameters params;
    float transientLevel = 0.0f;
};
