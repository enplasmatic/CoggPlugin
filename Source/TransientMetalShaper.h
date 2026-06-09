#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <random>
#include <cmath>

/**
 * TransientMetalShaper
 *
 * Detects note attacks and injects a metallic transient burst.
 * At low Impact: subtle click/clank on the attack edge.
 * At high Impact: full metal snare character — broadband crack,
 * resonant wire buzz, fast metallic decay.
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

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        sr       = sampleRate;
        channels = juce::jmin (numChannels, 2);

        for (int ch = 0; ch < channels; ++ch)
        {
            fastEnv[ch]  = 0.0f;
            slowEnv[ch]  = 0.0f;
            burstEnv[ch] = 0.0f;
            wireEnv[ch]  = 0.0f;
        }

        juce::dsp::ProcessSpec mono;
        mono.sampleRate       = sampleRate;
        mono.maximumBlockSize = (juce::uint32) maxBlockSize;
        mono.numChannels      = 1;

        for (int ch = 0; ch < 2; ++ch)
        {
            // Crack layer — high mid punch (2-4kHz)
            crackFilter[ch].prepare (mono);
            crackFilter[ch].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
            crackFilter[ch].setCutoffFrequency (2800.0f);
            crackFilter[ch].setResonance (1.8f);

            // Wire buzz layer — snare wire rattle (4-8kHz)
            wireFilter[ch].prepare (mono);
            wireFilter[ch].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
            wireFilter[ch].setCutoffFrequency (5500.0f);
            wireFilter[ch].setResonance (2.5f);

            // Body thud — low click (200-600Hz)
            bodyFilter[ch].prepare (mono);
            bodyFilter[ch].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
            bodyFilter[ch].setCutoffFrequency (380.0f);
            bodyFilter[ch].setResonance (1.5f);

            // HP to keep it tight
            hpFilter[ch].prepare (mono);
            hpFilter[ch].setType (juce::dsp::StateVariableTPTFilterType::highpass);
            hpFilter[ch].setCutoffFrequency (120.0f);
            hpFilter[ch].setResonance (0.7f);
        }
    }

    void setParameters (const Parameters& p) { params = p; }

    void reset()
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            fastEnv[ch] = slowEnv[ch] = burstEnv[ch] = wireEnv[ch] = 0.0f;
            crackFilter[ch].reset();
            wireFilter[ch].reset();
            bodyFilter[ch].reset();
            hpFilter[ch].reset();
        }
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();

        const float fastAttack  = 1.0f - std::exp (-1.0f / (0.0004f * (float) sr));
        const float fastRelease = 1.0f - std::exp (-1.0f / (0.008f  * (float) sr));
        const float slowAttack  = 1.0f - std::exp (-1.0f / (0.015f  * (float) sr));
        const float slowRelease = 1.0f - std::exp (-1.0f / (0.060f  * (float) sr));

        // Crack decays fast (5-12ms), wire buzz decays slower (15-40ms)
        const float crackDecay = 1.0f / ((float) sr * (0.005f + params.impact * 0.007f));
        const float wireDecay  = 1.0f / ((float) sr * (0.015f + params.decay  * 0.025f));

        // How much of each layer depending on impact
        const float crackAmp = params.impact * 2.5f;
        const float wireAmp  = params.impact * params.impact * 3.0f; // quadratic — grows fast at high impact
        const float bodyAmp  = params.impact * 1.2f;

        for (int ch = 0; ch < channels && ch < 2; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                const float in = std::abs (data[i]);

                // Envelope followers
                if (in > fastEnv[ch]) fastEnv[ch] += fastAttack  * (in - fastEnv[ch]);
                else                  fastEnv[ch] += fastRelease * (in - fastEnv[ch]);
                if (in > slowEnv[ch]) slowEnv[ch] += slowAttack  * (in - slowEnv[ch]);
                else                  slowEnv[ch] += slowRelease * (in - slowEnv[ch]);

                // Transient detected
                const float diff = fastEnv[ch] - slowEnv[ch];
                if (diff > params.threshold && burstEnv[ch] < 0.05f)
                {
                    burstEnv[ch] = crackAmp;
                    wireEnv[ch]  = wireAmp;
                }

                // Generate layered metallic burst
                float clank = 0.0f;

                if (burstEnv[ch] > 0.0001f)
                {
                    float noise = noiseDist (rng);
                    // Crack: tight bandpass crack
                    clank += crackFilter[ch].processSample (0, noise) * burstEnv[ch];
                    // Body: low thud
                    clank += bodyFilter[ch].processSample (0, noise) * burstEnv[ch] * 0.5f;
                    burstEnv[ch] = juce::jmax (0.0f, burstEnv[ch] - crackDecay * burstEnv[ch]);
                }

                if (wireEnv[ch] > 0.0001f)
                {
                    float noise2 = noiseDist (rng);
                    // Wire buzz: high sizzle like snare wires
                    clank += wireFilter[ch].processSample (0, noise2) * wireEnv[ch];
                    wireEnv[ch] = juce::jmax (0.0f, wireEnv[ch] - wireDecay * wireEnv[ch]);
                }

                // HP to remove any DC/sub rumble
                clank = hpFilter[ch].processSample (0, clank);

                data[i] += clank;
            }
        }
    }

private:
    double sr       = 44100.0;
    int    channels = 2;

    float fastEnv[2]  = {};
    float slowEnv[2]  = {};
    float burstEnv[2] = {};
    float wireEnv[2]  = {};

    std::array<juce::dsp::StateVariableTPTFilter<float>, 2> crackFilter;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 2> wireFilter;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 2> bodyFilter;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 2> hpFilter;

    Parameters params;
    std::mt19937 rng { 99 };
    std::uniform_real_distribution<float> noiseDist { -1.0f, 1.0f };
};
