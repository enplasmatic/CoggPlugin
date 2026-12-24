#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <functional>
#include <vector>
#include "PitchShifter.h"
#include "TransientMetalShaper.h"

class ScopeComponent;

class CoggAudioProcessor : public juce::AudioProcessor
{
public:
    CoggAudioProcessor();
    ~CoggAudioProcessor() override;
    
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock         (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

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

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    static constexpr int kScopeRingSize = 4096;
    std::array<float, kScopeRingSize> scopeRing;
    std::atomic<int> scopeWritePos;

    void fillScopeBuffer (ScopeComponent& scope);

    // ── Presets ──────────────────────────────────────────────────────────────
    struct Preset
    {
        juce::String name;
        float grind;
        float harmonics;
        float convMix;
        float impact;
        float layer1;       // semitones, -12..+12
        float layer2;       // semitones, -12..+12
        float mix;
    };

    static const std::vector<Preset>& getPresets();
    void loadPreset (int index);
    int  getCurrentPresetIndex() const { return currentPresetIndex; }

private:
    PitchShifter         pitchShifter;
    PitchShifter         convPitchShifter;   // ← pitches signal fed into metal convolution
    TransientMetalShaper transientShaper;

    std::array<juce::dsp::WaveShaper<float>, 2> harmonicShaper;
    std::array<juce::dsp::WaveShaper<float>, 2> distortionShaper;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 2> antiAliasFilter;

    juce::dsp::Gain<float>      outputGain;
    juce::dsp::Gain<float>      makeupGain;
    juce::dsp::Convolution      convolution;
    juce::AudioBuffer<float>    dryBuffer;
    double currentSampleRate = 44100.0;

    float gateEnv = 0.0f;
    static constexpr float kGateAttack  = 0.001f;
    static constexpr float kGateRelease = 0.05f;
    static constexpr float kGateThresh  = 0.0001f;

    void loadMetalIR();

    int currentPresetIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoggAudioProcessor)
};

// Convenience: read metalPreDist as bool
inline bool getMetalPreDist (juce::AudioProcessorValueTreeState& apvts)
{
    return apvts.getRawParameterValue ("metalPreDist")->load() > 0.5f;
}
