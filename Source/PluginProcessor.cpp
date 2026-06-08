#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "MetalIRGenerator.h"


//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
IndustrialMetallizerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // ── Granular pitch shifter params ─────────────────────────────────────────
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "pitchUp", "Pitch Up",
        juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f), 12.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "pitchDown", "Pitch Down",
        juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f), 12.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "detuneHz", "Detune",
        juce::NormalisableRange<float> (0.0f, 20.0f, 0.1f), 2.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "grainMs", "Grain Size",
        juce::NormalisableRange<float> (10.0f, 200.0f, 1.0f), 60.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "scatter", "Scatter",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.2f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "upMix", "Up Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "downMix", "Down Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "pitchDry", "Pitch Dry",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f));

    // ── Distortion / harmonics ────────────────────────────────────────────────
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "drive", "Drive",
        juce::NormalisableRange<float> (1.0f, 40.0f, 0.1f, 0.4f), 8.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "harmonics", "Harmonics",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.4f));

    // ── Metal IR convolution ──────────────────────────────────────────────────
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "brightness", "Brightness",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.6f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "convMix", "Metal Reverb",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f));

    // ── Output ────────────────────────────────────────────────────────────────
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "outputGain", "Output",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), -3.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "mix", "Dry/Wet",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));

    return { params.begin(), params.end() };
}

//==============================================================================
IndustrialMetallizerAudioProcessor::IndustrialMetallizerAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    // Harmonic shaper: Chebyshev polynomial fold (3rd + 5th harmonics)
    harmonicShaper.get<0>().functionToUse = [] (float x)
    {
        const float x2 = x * x;
        return x - 0.333f * x * x2 + 0.2f * x * x2 * x2;
    };
    harmonicShaper.get<1>().functionToUse = harmonicShaper.get<0>().functionToUse;

    // Distortion: asymmetric hard clip (hard positive, tanh negative)
    distortionShaper.get<0>().functionToUse = [] (float x)
    {
        return x >= 0.0f ? juce::jlimit (-1.0f, 1.0f, x)
                         : std::tanh (x * 1.5f);
    };
    distortionShaper.get<1>().functionToUse = distortionShaper.get<0>().functionToUse;
}

IndustrialMetallizerAudioProcessor::~IndustrialMetallizerAudioProcessor() {}

//==============================================================================
void IndustrialMetallizerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    const int numCh = getTotalNumOutputChannels();

    juce::dsp::ProcessSpec spec { sampleRate,
                                  static_cast<juce::uint32> (samplesPerBlock),
                                  static_cast<juce::uint32> (numCh) };

    // Granular shifter
    granularShifter.prepare (sampleRate, samplesPerBlock, numCh);

    // Other DSP
    harmonicShaper.prepare (spec);
    distortionShaper.prepare (spec);
    outputGain.prepare (spec);
    outputGain.setRampDurationSeconds (0.02);
    antiAliasFilter.prepare (spec);
    antiAliasFilter.get<0>().setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    antiAliasFilter.get<0>().setCutoffFrequency (18000.0f);
    antiAliasFilter.get<1>().setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    antiAliasFilter.get<1>().setCutoffFrequency (18000.0f);
    convolution.prepare (spec);

    dryBuffer.setSize (numCh, samplesPerBlock);

    loadMetalIR();
}

void IndustrialMetallizerAudioProcessor::releaseResources()
{
    granularShifter.reset();
    harmonicShaper.reset();
    distortionShaper.reset();
    convolution.reset();
    antiAliasFilter.reset();
}

//==============================================================================
void IndustrialMetallizerAudioProcessor::loadMetalIR()
{
    const float brightness = apvts.getRawParameterValue ("brightness")->load();
    auto ir = MetalIRGenerator::generate (currentSampleRate, 0.7, brightness);

    juce::AudioBuffer<float> irBuffer (1, static_cast<int> (ir.size()));
    irBuffer.copyFrom (0, 0, ir.data(), static_cast<int> (ir.size()));

    convolution.loadImpulseResponse (
        std::move (irBuffer),
        currentSampleRate,
        juce::dsp::Convolution::Stereo::no,
        juce::dsp::Convolution::Trim::no,
        juce::dsp::Convolution::Normalise::yes);
}

//==============================================================================
void IndustrialMetallizerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                        juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh      = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    // ── Read parameters ────────────────────────────────────────────────────────
    GranularPitchShifter::Parameters gp;
    gp.upSemitones   = apvts.getRawParameterValue ("pitchUp")  ->load();
    gp.downSemitones = apvts.getRawParameterValue ("pitchDown")->load();
    gp.detuneHz      = apvts.getRawParameterValue ("detuneHz") ->load();
    gp.grainMs       = apvts.getRawParameterValue ("grainMs")  ->load();
    gp.scatter       = apvts.getRawParameterValue ("scatter")  ->load();
    gp.upMix         = apvts.getRawParameterValue ("upMix")    ->load();
    gp.downMix       = apvts.getRawParameterValue ("downMix")  ->load();
    gp.dryMix        = apvts.getRawParameterValue ("pitchDry") ->load();
    granularShifter.setParameters (gp);

    const float drive      = apvts.getRawParameterValue ("drive")     ->load();
    const float harmonics  = apvts.getRawParameterValue ("harmonics") ->load();
    const float convMix    = apvts.getRawParameterValue ("convMix")   ->load();
    const float outGainDb  = apvts.getRawParameterValue ("outputGain")->load();
    const float mix        = apvts.getRawParameterValue ("mix")       ->load();

    // ── Save dry signal ────────────────────────────────────────────────────────
    dryBuffer.setSize (numCh, numSamples, false, false, true);
    for (int ch = 0; ch < numCh; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    // ── Stage 1: Granular pitch shift ──────────────────────────────────────────
    granularShifter.process (buffer);

    // ── Stage 2: Harmonic saturation ──────────────────────────────────────────
    if (harmonics > 0.001f)
    {
        juce::AudioBuffer<float> harmonicBuf (numCh, numSamples);
        for (int ch = 0; ch < numCh; ++ch)
            harmonicBuf.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        harmonicBuf.applyGain (2.5f);
        auto hBlock = juce::dsp::AudioBlock<float> (harmonicBuf);
        harmonicShaper.process (juce::dsp::ProcessContextReplacing<float> (hBlock));
        harmonicBuf.applyGain (0.4f);

        for (int ch = 0; ch < numCh; ++ch)
            buffer.addFromWithRamp (ch, 0, harmonicBuf.getReadPointer (ch),
                                    numSamples, harmonics * 0.7f, harmonics * 0.7f);
    }

    // ── Stage 3: Drive + hard clip ────────────────────────────────────────────
    buffer.applyGain (drive);
    {
        auto block = juce::dsp::AudioBlock<float> (buffer);
        distortionShaper.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    // ── Stage 4: Anti-alias LP ────────────────────────────────────────────────
    {
        auto block = juce::dsp::AudioBlock<float> (buffer);
        antiAliasFilter.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    // ── Stage 5: Metal IR convolution with blend ───────────────────────────────
    if (convMix > 0.001f)
    {
        juce::AudioBuffer<float> preConv (numCh, numSamples);
        for (int ch = 0; ch < numCh; ++ch)
            preConv.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        auto block = juce::dsp::AudioBlock<float> (buffer);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));

        for (int ch = 0; ch < numCh; ++ch)
        {
            buffer.applyGain (ch, 0, numSamples, convMix);
            buffer.addFromWithRamp (ch, 0, preConv.getReadPointer (ch),
                                    numSamples, 1.0f - convMix, 1.0f - convMix);
        }
    }

    // ── Stage 6: Output gain ──────────────────────────────────────────────────
    outputGain.setGainDecibels (outGainDb);
    {
        auto block = juce::dsp::AudioBlock<float> (buffer);
        outputGain.process (juce::dsp::ProcessContextReplacing<float> (block));
    }



//==============================================================================
juce::AudioProcessorEditor* IndustrialMetallizerAudioProcessor::createEditor()
{
    return new IndustrialMetallizerAudioEditor (*this);
}

void IndustrialMetallizerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void IndustrialMetallizerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new IndustrialMetallizerAudioProcessor();
}

    // ── Stage 7: Global dry/wet ───────────────────────────────────────────────
    for (int ch = 0; ch < numCh; ++ch)
    {
        buffer.applyGain (ch, 0, numSamples, mix);
        buffer.addFromWithRamp (ch, 0, dryBuffer.getReadPointer (ch),
                                numSamples, 1.0f - mix, 1.0f - mix);
    }

    // ── Write output to scope ring buffer (ch 0 only) ─────────────────────────
    {
        const float* src = buffer.getReadPointer (0);
        int wp = scopeWritePos.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            scopeRing[wp] = src[i];
            wp = (wp + 1) % kScopeRingSize;
        }
        scopeWritePos.store (wp, std::memory_order_release);
    }
}

//==============================================================================
void IndustrialMetallizerAudioProcessor::fillScopeBuffer (ScopeComponent& scope)
{
    // Pull the most recent kScopeRingSize samples and push to scope
    const int wp = scopeWritePos.load (std::memory_order_acquire);
    // Push in two segments to handle wrap-around simply
    constexpr int chunk = 256;
    const int start = (wp - chunk + kScopeRingSize) % kScopeRingSize;
    if (start + chunk <= kScopeRingSize)
    {
        scope.pushBuffer (scopeRing.data() + start, chunk);
    }
    else
    {
        const int part1 = kScopeRingSize - start;
        scope.pushBuffer (scopeRing.data() + start, part1);
        scope.pushBuffer (scopeRing.data(), chunk - part1);
    }
}
