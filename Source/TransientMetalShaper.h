#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>

/**
 * MetalEnvelopeShaper
 *
 * On each note attack:
 *   - Boosts volume and drive hard for the first few ms
 *   - Pulls back to calmer level during sustain
 *   - Exposes a transientLevel (0-1) for pitch modulation
 *
 * impact = 0: bypassed
 * impact = 1: max hit — loud distorted attack, calm sustain, pitch drops from high
 */
class TransientMetalShaper
{
public:
    struct Parameters
    {
        float impact     = 0.5f;
        float brightness = 0.6f;
        float decay      = 0.5f;
        float threshold  = 0.15f;
    };

    // Call this after process() to get the current transient level (0-1)
    // Used to modulate pitch — 1.0 = full attack, 0.0 = settled sustain
    float getTransientLevel() const { return transientLevel; }

    void prepare (double sampleRate, int, int numChannels)
    {
        sr       = sampleRate;
        channels = juce::jmin (numChannels, 2);
        for (int ch = 0; ch < 2; ++ch)
        {
            attackEnv[ch]  = 0.0f;
            sustainEnv[ch] = 0.0f;
            hitGain[ch]    = 1.0f;
        }
        transientLevel = 0.0f;
    }

    void setParameters (const Parameters& p) { params = p; }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            attackEnv[ch]  = 0.0f;
            sustainEnv[ch] = 0.0f;
            hitGain[ch]    = 1.0f;
        }
        transientLevel = 0.0f;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();

        const float fastA = 1.0f - std::exp (-1.0f / (0.001f * (float) sr));
        const float fastR = 1.0f - std::exp (-1.0f / (0.010f * (float) sr));
        const float slowA = 1.0f - std::exp (-1.0f / (0.030f * (float) sr));
        const float slowR = 1.0f - std::exp (-1.0f / (0.100f * (float) sr));

        const float hitDecay  = 1.0f - std::exp (-1.0f / ((0.02f + params.impact * 0.06f) * (float) sr));
        const float maxBoost  = 1.0f + params.impact * 3.0f;
        const float sustainLv = 1.0f - params.impact * 0.5f;

        float lastRatio = 1.0f;

        for (int ch = 0; ch < channels && ch < 2; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                const float in = std::abs (data[i]);

                if (in > attackEnv[ch])  attackEnv[ch]  += fastA * (in - attackEnv[ch]);
                else                     attackEnv[ch]  += fastR * (in - attackEnv[ch]);
                if (in > sustainEnv[ch]) sustainEnv[ch] += slowA * (in - sustainEnv[ch]);
                else                     sustainEnv[ch] += slowR * (in - sustainEnv[ch]);

                const float ratio = (sustainEnv[ch] > 0.001f)
                                    ? attackEnv[ch] / sustainEnv[ch]
                                    : 1.0f;

                lastRatio = ratio;

                if (params.impact < 0.001f) continue;

                const float targetGain = (ratio > 1.5f)
                                         ? maxBoost
                                         : sustainLv + (ratio - 1.0f) * (maxBoost - sustainLv);

                hitGain[ch] += hitDecay * (targetGain - hitGain[ch]);

                float out = data[i] * hitGain[ch];
                if (hitGain[ch] > 1.5f)
                    out = std::tanh (out * 1.5f);

                data[i] = out;
            }
        }

        // Transient level = how much above 1.0 the ratio is, clamped 0-1
        // 1.0 = fresh attack, 0.0 = fully settled
        const float rawLevel = juce::jlimit (0.0f, 1.0f, (lastRatio - 1.0f) / 3.0f);
        // Smooth it so pitch doesn't jump
        const float smoothCoef = 1.0f - std::exp (-1.0f / (0.003f * (float) sr));
        transientLevel += smoothCoef * (rawLevel - transientLevel);
    }

private:
    double sr       = 44100.0;
    int    channels = 2;

    float attackEnv[2]  = {};
    float sustainEnv[2] = {};
    float hitGain[2]    = { 1.0f, 1.0f };
    float transientLevel = 0.0f;

    Parameters params;
};
