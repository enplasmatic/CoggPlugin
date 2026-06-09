#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <cmath>
#include <random>

class MetalIRGenerator
{
public:
    static std::vector<float> generate (double sampleRate,
                                        double durationSec = 0.4,   // shorter = less tail
                                        float  brightness  = 0.6f)
    {
        const int numSamples = static_cast<int> (sampleRate * durationSec);
        std::vector<float> ir (numSamples, 0.0f);
        const float sr = static_cast<float> (sampleRate);

        // Inharmonic metallic modes — tighter decay times to kill the ringing tail
        const float baseFreq = 180.0f + brightness * 120.0f; // narrower range, less shriek
        const std::vector<float> freqRatios = {
            1.000f, 1.573f, 2.917f, 4.531f, 6.002f,
            7.849f, 9.211f, 11.47f, 14.03f, 17.61f
        };
        // Much faster decays — especially high modes (kill the high-freq ring)
        const std::vector<float> decayTimes = {
            0.30f, 0.22f, 0.15f, 0.10f, 0.07f,
            0.05f, 0.04f, 0.03f, 0.02f, 0.01f
        };
        const std::vector<float> amps = {
            1.00f, 0.80f, 0.65f, 0.55f, 0.40f,
            0.25f, 0.15f, 0.08f, 0.04f, 0.02f  // roll off high modes harder
        };

        for (size_t m = 0; m < freqRatios.size(); ++m)
        {
            const float freq = baseFreq * freqRatios[m];
            if (freq >= sr * 0.35f) continue;   // lower Nyquist guard (cut more highs)

            const float omega  = juce::MathConstants<float>::twoPi * freq / sr;
            const float kDecay = 1.0f / (decayTimes[m] * sr);

            for (int n = 0; n < numSamples; ++n)
            {
                const float env = amps[m] * std::exp (-kDecay * (float) n);
                ir[(size_t) n] += env * std::sin (omega * (float) n);
            }
        }

        // Clank transient — longer noise burst with metallic band-pass character
        // Simulates a hard metal strike: broadband crack at attack
        const int clankSamples = static_cast<int> (sr * 0.012f); // 12ms crack
        std::mt19937 rng (42);
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);

        for (int n = 0; n < clankSamples && n < numSamples; ++n)
        {
            // Sharp attack, fast exponential decay
            const float env = std::exp (-(float) n / (clankSamples * 0.15f));
            ir[(size_t) n] += dist (rng) * env * 1.2f;
        }

        // Secondary clank layer — slightly delayed resonant crack (like metal bouncing)
        const int clank2Start  = (int) (sr * 0.008f);
        const int clank2Samples = (int) (sr * 0.006f);
        for (int n = 0; n < clank2Samples; ++n)
        {
            const int idx = clank2Start + n;
            if (idx >= numSamples) break;
            const float env = std::exp (-(float) n / (clank2Samples * 0.2f));
            ir[(size_t) idx] += dist (rng) * env * 0.6f;
        }

        // Apply a simple one-pole LP to the whole IR to kill any remaining HF ringing
        {
            const float lpCoeff = 0.35f; // heavier LP = darker, less ringy
            float z = 0.0f;
            for (int n = 0; n < numSamples; ++n)
            {
                z = z + lpCoeff * (ir[(size_t) n] - z);
                ir[(size_t) n] = z;
            }
        }

        // Normalise
        float peak = 0.0f;
        for (auto s : ir) peak = std::max (peak, std::abs (s));
        if (peak > 0.0f)
            for (auto& s : ir) s /= peak;

        return ir;
    }
};
