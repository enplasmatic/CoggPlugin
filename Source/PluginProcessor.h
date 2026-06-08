#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "GranularPitchShifter.h"

// Forward declare so processor header doesn't need full editor header
class ScopeComponent;

class IndustrialMetallizerAudioProcessor : public juce::AudioProcessor
{
public:
    IndustrialMetallizerAudioProcessor();
    ~IndustrialMetallizerAudioProcessor() override;

    void prepareToPlay  (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock   (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool   acceptsMidi()  const override { return false; }
    bool   producesMidi() const override { return false; }
    bool   isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int  getNumPrograms()    override { return 1; }
    int  getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts {
        *this, nullptr, "Parameters", createParameterLayout()
    };

    // Called by the editor timer to pull latest output samples into the scope
    void fillScopeBuffer (ScopeComponent& scope);

    //── Scope ring buffer (written on audio thread, read on message thread) ───
    static constexpr int kScopeRingSize = 4096;
    std::array<float, kScopeRingSize> scopeRing {};
    std::atomic<int> scopeWritePos { 0 };

private:
    //── Granular pitch shifter (Stage 1) ───────────────────────────────────────
    GranularPitchShifter granularShifter;

    //── Harmonic exciter waveshaper (Stage 2) ─────────────────────────────────
    using WaveShaper = juce::dsp::WaveShaper<float>;
    juce::dsp::ProcessorDuplicator<WaveShaper, WaveShaper> harmonicShaper;

    //── Distortion waveshaper (Stage 3) ───────────────────────────────────────
    juce::dsp::ProcessorDuplicator<WaveShaper, WaveShaper> distortionShaper;

    //── Gain stages ───────────────────────────────────────────────────────────
    juce::dsp::Gain<float> outputGain;

    //── Metal IR convolution (Stage 4) ────────────────────────────────────────
    juce::dsp::Convolution convolution;

    //── Anti-alias LP after distortion ────────────────────────────────────────
    using StateVar = juce::dsp::StateVariableTPTFilter<float>;
    juce::dsp::ProcessorDuplicator<StateVar, StateVar> antiAliasFilter;

    //── Dry signal buffer ─────────────────────────────────────────────────────
    juce::AudioBuffer<float> dryBuffer;

    double currentSampleRate = 44100.0;

    void loadMetalIR();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IndustrialMetallizerAudioProcessor)
};
