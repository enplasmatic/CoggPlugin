#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <random>
#include <cmath>

/**
 * TransientMetalShaper
 *
 * Detects note attacks and injects a short burst of metallic noise
 * to give sounds a sharp, industrial clank on the transient.
 *
 * How it works:
 *   - Tracks a fast and slow envelope follower
 *   - When fast env rises significantly above slow env = transient detected
 *   - Fires a 5-15ms burst of bandpass filtered noise at metallic frequencies
 *   - Burst decays exponentially so only the attack is affected
 */
class TransientMetalShaper
{
public:
    struct Parameters
    {
        float impact    = 0.5f;   // 0-1, burst amplitude
        float brightness = 0.6f; // 0-1, metallic frequency character
        float decay     = 0.5f;  // 0-1, how long the clank lasts (5-20ms)
        float threshold = 0.3f;  // 0-1, sensitivity to transients
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        sr       = sampleRate;
        channels = juce::jmin (numChannels, 2);

        for (int ch = 0; ch < channels; ++ch)
        {
            fastEnv[ch]  = 0.0f;
            slowEnv[ch]  = 0.0f;
            burstPhase[ch] = 0.0f;
            burstEnv[ch]   = 0.0f;
        }

        // BP filters for metallic noise colouring — two parallel bands
        juce::dsp::ProcessSpec monoSpec;
        monoSpec.sampleRate       = sampleRate;
        monoSpec.maximumBlockSize = (juce::uint32) maxBlockSize;
        monoSpec.numChannels      = 1;

        for (int ch = 0; ch < 2; ++ch)
        {
            bpFilter1[ch].prepare (monoSpec);
            bpFilter1[ch].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
            bpFilter1[ch].setCutoffFrequency (3200.0f);  // metallic mid crack
            bpFilter1[ch].setResonance (2.5f);

            bpFilter2[ch].prepare (monoSpec);
            bpFilter2[ch].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
            bpFilter2[ch].setCutoffFrequency (7800.0f);  // upper metallic sheen
            bpFilter2[ch].setResonance (2.0f);
        }
    }

    void setParameters (const Parameters& p) { params = p; }

    void reset()
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            fastEnv[ch] = slowEnv[ch] = burstEnv[ch] = 0.0f;
            bpFilter1[ch].reset();
            bpFilter2[ch].reset();
        }
    }

    // Process in-place — adds metallic transient burst to buffer
    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();

        // Envelope follower time constants
        const float fastAttack   = 1.0f - std::exp (-1.0f / (0.0005f * (float) sr)); // 0.5ms
        const float fastRelease  = 1.0f - std::exp (-1.0f / (0.010f  * (float) sr)); // 10ms
        const float slowAttack   = 1.0f - std::exp (-1.0f / (0.020f  * (float) sr)); // 20ms
        const float slowRelease  = 1.0f - std::exp (-1.0f / (0.080f  * (float) sr)); // 80ms

        // Burst decay length from params (5ms to 20ms)
        const float burstDecaySamples = (float) sr * (0.005f + params.decay * 0.015f);
        const float burstDecayCoef    = 1.0f / burstDecaySamples;

        // Transient threshold — how much faster needs to be above slow
        const float thresh = 0.01f + params.threshold * 0.15f;

        for (int ch = 0; ch < channels && ch < 2; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                const float in = std::abs (data[i]);

                // Fast envelope
                if (in > fastEnv[ch])
                    fastEnv[ch] += fastAttack  * (in - fastEnv[ch]);
                else
                    fastEnv[ch] += fastRelease * (in - fastEnv[ch]);

                // Slow envelope
                if (in > slowEnv[ch])
                    slowEnv[ch] += slowAttack  * (in - slowEnv[ch]);
                else
                    slowEnv[ch] += slowRelease * (in - slowEnv[ch]);

                // Transient detected when fast rises well above slow
                const float diff = fastEnv[ch] - slowEnv[ch];
                if (diff > thresh && burstEnv[ch] < 0.01f)
                    burstEnv[ch] = params.impact; // fire burst

                // Generate metallic noise burst
                if (burstEnv[ch] > 0.0001f)
                {
                    // White noise
                    float noise = noiseDist (rng);

                    // Filter through two BP bands for metallic character
                    const float band1 = bpFilter1[ch].processSample (0, noise) * 0.7f;
                    const float band2 = bpFilter2[ch].processSample (0, noise) * 0.4f;
                    const float clank = (band1 + band2) * burstEnv[ch];

                    data[i] += clank;

                    // Decay burst envelope
                    burstEnv[ch] -= burstDecayCoef * burstEnv[ch];
                    burstEnv[ch] = juce::jmax (0.0f, burstEnv[ch]);
                }
            }
        }
    }

private:
    double sr       = 44100.0;
    int    channels = 2;

    // Envelope followers
    float fastEnv[2]  = {};
    float slowEnv[2]  = {};

    // Burst state
    float burstEnv[2]   = {};
    float burstPhase[2] = {};

    // BP filters for metallic colouring
    std::array<juce::dsp::StateVariableTPTFilter<float>, 2> bpFilter1;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 2> bpFilter2;

    Parameters params;

    std::mt19937 rng { 99 };
    std::uniform_real_distribution<float> noiseDist { -1.0f, 1.0f };
};
