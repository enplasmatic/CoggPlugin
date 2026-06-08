#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <cmath>
#include <random>

/**
 * MetalIRGenerator
 *
 * Synthesises an impulse response that mimics a resonant metal surface:
 *   - A cluster of exponentially-decaying sinusoids at inharmonic "metallic"
 *     frequencies (chosen to avoid musical ratios)
 *   - A short noise burst at the very start to simulate the attack transient
 *   - All summed and normalised
 *
 * Call generate() once at plugin initialisation or when the sample-rate changes.
 */
class MetalIRGenerator
{
public:
    /**
     * @param sampleRate   Host sample rate
     * @param durationSec  Length of the IR in seconds (0.4 – 1.5 s works well)
     * @param brightness   0.0 = dull iron, 1.0 = bright steel  (controls freq spread)
     */
    static std::vector<float> generate (double sampleRate,
                                        double durationSec = 0.7,
                                        float  brightness  = 0.6f)
    {
        const int numSamples = static_cast<int> (sampleRate * durationSec);
        std::vector<float> ir (numSamples, 0.0f);

        // ── Inharmonic resonant frequencies (Hz) ──────────────────────────
        // Ratios inspired by rectangular metal plate modes (Chladni patterns).
        // Using irrational-ish multipliers keeps it from sounding pitched.
        const float baseFreq = 180.0f + brightness * 220.0f; // 180–400 Hz
        const std::vector<float> freqRatios = {
            1.000f, 1.573f, 2.917f, 4.531f, 6.002f,
            7.849f, 9.211f, 11.47f, 14.03f, 17.61f
        };
        // Decay time constants (seconds) – higher modes decay faster
        const std::vector<float> decayTimes = {
            0.65f, 0.50f, 0.38f, 0.28f, 0.20f,
            0.15f, 0.12f, 0.09f, 0.07f, 0.05f
        };
        // Amplitude weights
        const std::vector<float> amps = {
            1.00f, 0.80f, 0.65f, 0.55f, 0.45f,
            0.35f, 0.28f, 0.22f, 0.16f, 0.11f
        };

        const float sr = static_cast<float> (sampleRate);

        // ── Sum sinusoidal modes ───────────────────────────────────────────
        for (size_t m = 0; m < freqRatios.size(); ++m)
        {
            const float freq  = baseFreq * freqRatios[m];
            if (freq >= sr * 0.45f) continue;          // stay below Nyquist

            const float decay = decayTimes[m];
            const float amp   = amps[m];
            const float omega = juce::MathConstants<float>::twoPi * freq / sr;
            const float kDecay = 1.0f / (decay * sr);  // per-sample decay coeff

            for (int n = 0; n < numSamples; ++n)
            {
                const float env = amp * std::exp (-kDecay * static_cast<float>(n));
                ir[static_cast<size_t>(n)] += env * std::sin (omega * static_cast<float>(n));
            }
        }

        // ── Noise burst at attack (first 5 ms) ────────────────────────────
        const int noiseSamples = static_cast<int> (sr * 0.005);
        std::mt19937 rng (42);
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);

        for (int n = 0; n < noiseSamples && n < numSamples; ++n)
        {
            const float env = std::exp (-static_cast<float>(n) / (noiseSamples * 0.3f));
            ir[static_cast<size_t>(n)] += dist (rng) * env * 0.6f;
        }

        // ── Normalise ──────────────────────────────────────────────────────
        float peak = 0.0f;
        for (auto s : ir) peak = std::max (peak, std::abs (s));
        if (peak > 0.0f)
            for (auto& s : ir) s /= peak;

        return ir;
    }
};
