#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "MetalIRGenerator.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
CoggAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto makeParam = [] (const juce::String& id, const juce::String& name,
                         juce::NormalisableRange<float> range, float def)
    {
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (id, 1), name, range, def);
    };

    auto makeHidden = [] (const juce::String& id, const juce::String& name,
                          juce::NormalisableRange<float> range, float def)
    {
        juce::AudioParameterFloatAttributes attr;
        attr = attr.withAutomatable (false);
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (id, 1), name, range, def, attr);
    };

    // Pitch layer: signed semitones, shown as "+7 st" / "-12 st" / "0 st"
    auto makeLayer = [] (const juce::String& id, const juce::String& name, float def)
    {
        auto toText = [] (float v, int) -> juce::String
        {
            const float n     = std::round (v);
            const bool  whole = std::abs (v - n) < 0.05f;
            const float shown = whole ? n : v;
            if (shown == 0.0f)
                return "0 st";
            return juce::String (shown > 0.0f ? "+" : "")
                 + juce::String (shown, whole ? 0 : 1) + " st";
        };

        juce::AudioParameterFloatAttributes attr;
        attr = attr.withStringFromValueFunction (toText);
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (id, 1), name,
            juce::NormalisableRange<float> (-12.0f, 12.0f, 0.01f), def, attr);
    };

    // ── Visible parameters ─────────────────────────────────────────────────
    params.push_back (makeParam ("grind",      "Grind",        juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 0.3f));
    params.push_back (makeParam ("impact",     "Impact",       juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 0.4f));
    params.push_back (makeParam ("drive",      "Drive",        juce::NormalisableRange<float> (1.0f,   40.0f,  0.1f),  8.0f));
    params.push_back (makeParam ("harmonics",  "Harmonics",    juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 0.4f));
    params.push_back (makeParam ("convMix",    "Metal Rev",    juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 0.35f));
    // Pitch layers: signed semitones, so both can go up, both down, or one of each
    params.push_back (makeLayer ("layer1", "Layer 1",  12.0f));
    params.push_back (makeLayer ("layer2", "Layer 2", -12.0f));
    params.push_back (makeParam ("mix",        "Dry/Wet",      juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 1.0f));
    params.push_back (makeParam ("makeupGain", "Makeup Gain",  juce::NormalisableRange<float> (-20.0f, 6.0f,   0.1f), -10.0f));
    // Metal convolution pitch: -24 to +24 semitones, snaps to integers within ±0.05
    params.push_back (makeParam ("convPitch",  "Metal Pitch",  juce::NormalisableRange<float> (-24.0f, 24.0f,  0.01f), 0.0f));

    // ── Metal pre-dist toggle: 0 = parallel (default), 1 = pre-distortion ──
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("metalPreDist", 1), "Metal Pre-Dist", false));

    // ── Hidden internal parameters ─────────────────────────────────────────
    params.push_back (makeHidden ("brightness", "Brightness",  juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 0.6f));
    params.push_back (makeHidden ("upMix",      "Up Mix",      juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 0.5f));
    params.push_back (makeHidden ("downMix",    "Down Mix",    juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 0.5f));
    params.push_back (makeHidden ("pitchDry",   "Pitch Dry",   juce::NormalisableRange<float> (0.0f,   1.0f,   0.01f), 0.3f));
    params.push_back (makeHidden ("outputGain", "Output",      juce::NormalisableRange<float> (-24.0f, 12.0f,  0.1f), -3.0f));

    return { params.begin(), params.end() };
}

//==============================================================================
const std::vector<CoggAudioProcessor::Preset>& CoggAudioProcessor::getPresets()
{
    static const std::vector<Preset> presets = {
        { "ROUGH",      0.25f, 0.30f, 0.40f, 0.20f,  12.0f, -12.0f, 1.00f },
        { "PUNCH",      0.90f, 0.60f, 0.20f, 1.00f,   0.0f, -12.0f, 1.00f },
        { "CHROMIUM",   0.10f, 0.25f, 1.00f, 0.30f,  12.0f,   0.0f, 1.00f },
        { "SCREAMO",    0.45f, 1.00f, 0.00f, 0.00f,  12.0f, -12.0f, 0.50f },
        { "CAVE",       0.50f, 0.75f, 0.80f, 0.12f,   0.0f,   0.0f, 1.00f },
        { "RUST",       0.05f, 0.15f, 0.40f, 0.00f,   0.0f,   0.0f, 0.60f },
        { "SHRAPNEL",   1.00f, 0.90f, 0.30f, 0.80f,  12.0f, -12.0f, 1.00f },
        { "MELTDOWN",   1.00f, 1.00f, 0.00f, 1.00f,  12.0f,  -6.0f, 1.00f },
        { "GRAVEL",     0.35f, 0.45f, 0.60f, 0.25f,   0.0f,   0.0f, 0.80f },
        { "WIRE",       0.15f, 0.60f, 0.20f, 0.70f,  12.0f,   0.0f, 0.70f },
        { "FURNACE",    0.80f, 0.70f, 0.90f, 0.45f,   2.9f,  -2.9f, 1.00f },
        { "TUNGSTEN",   1.00f, 0.85f, 0.10f, 1.00f,   0.0f,   0.0f, 1.00f },
        { "SLAG",       0.60f, 0.50f, 0.75f, 0.60f,   0.0f, -12.0f, 1.00f },
        { "REBAR",      0.70f, 0.80f, 0.15f, 0.90f,   7.0f,   0.0f, 1.00f },
        { "ACID BATH",  0.30f, 0.40f, 0.95f, 0.10f,  12.0f, -12.0f, 0.65f },
        { "PISTON",     0.85f, 0.55f, 0.00f, 1.00f,   0.0f, -12.0f, 1.00f },
        { "CINDER",     0.20f, 0.35f, 0.55f, 0.05f,   0.0f,   0.0f, 0.45f },
        { "REACTOR",    1.00f, 0.95f, 0.70f, 0.75f,  12.0f, -12.0f, 1.00f },
        { "BARBED",     0.55f, 1.00f, 0.10f, 0.50f,  12.0f,   0.0f, 0.90f },
        { "COLDWELD",   0.08f, 0.20f, 0.85f, 0.00f,   0.0f, -12.0f, 0.55f },
    };
    return presets;
}

void CoggAudioProcessor::loadPreset (int index)
{
    const auto& presets = getPresets();
    if (index < 0 || index >= (int) presets.size())
        return;

    currentPresetIndex = index;
    const auto& p = presets[(size_t) index];

    auto setParam = [this] (const juce::String& id, float value)
    {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };

    setParam ("grind",     p.grind);
    setParam ("harmonics", p.harmonics);
    setParam ("convMix",   p.convMix);
    setParam ("impact",    p.impact);
    setParam ("layer1",    p.layer1);
    setParam ("layer2",    p.layer2);
    setParam ("mix",       p.mix);
    // makeupGain and convPitch intentionally not reset by presets
}

//==============================================================================
CoggAudioProcessor::CoggAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout()),
      scopeWritePos (0)
{
    scopeRing.fill (0.0f);

    auto harmonicFn = [] (float x) -> float
    {
        const float x2 = x * x;
        return x - 0.333f * x * x2 + 0.2f * x * x2 * x2;
    };
    auto distortFn = [] (float x) -> float
    {
        return x >= 0.0f ? juce::jlimit (-1.0f, 1.0f, x)
                         : std::tanh (x * 1.5f);
    };

    for (int ch = 0; ch < 2; ++ch)
    {
        harmonicShaper[ch].functionToUse   = harmonicFn;
        distortionShaper[ch].functionToUse = distortFn;
    }
}

CoggAudioProcessor::~CoggAudioProcessor() {}

//==============================================================================
#ifndef JucePlugin_PreferredChannelConfigurations
bool CoggAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}
#endif

//==============================================================================
void CoggAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    const int numCh = getTotalNumOutputChannels();

    juce::dsp::ProcessSpec monoSpec;
    monoSpec.sampleRate       = sampleRate;
    monoSpec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    monoSpec.numChannels      = 1;

    juce::dsp::ProcessSpec stereoSpec;
    stereoSpec.sampleRate       = sampleRate;
    stereoSpec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    stereoSpec.numChannels      = (juce::uint32) numCh;

    pitchShifter.prepare (sampleRate, samplesPerBlock, numCh);
    transientShaper.prepare (sampleRate, samplesPerBlock, numCh);

    for (int ch = 0; ch < 2; ++ch)
    {
        harmonicShaper[ch].prepare (monoSpec);
        distortionShaper[ch].prepare (monoSpec);
        antiAliasFilter[ch].prepare (monoSpec);
        antiAliasFilter[ch].setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        antiAliasFilter[ch].setCutoffFrequency (18000.0f);
    }

    outputGain.prepare (stereoSpec);
    outputGain.setRampDurationSeconds (0.02);
    makeupGain.prepare (stereoSpec);
    makeupGain.setRampDurationSeconds (0.02);
    convPitchShifter.prepare (sampleRate, samplesPerBlock, numCh);
    convolution.prepare (stereoSpec);
    dryBuffer.setSize (numCh, samplesPerBlock);
    loadMetalIR();
}

void CoggAudioProcessor::releaseResources()
{
    pitchShifter.reset();
    transientShaper.reset();
    convPitchShifter.reset();
    for (int ch = 0; ch < 2; ++ch)
    {
        harmonicShaper[ch].reset();
        distortionShaper[ch].reset();
        antiAliasFilter[ch].reset();
    }
    convolution.reset();
}

void CoggAudioProcessor::loadMetalIR()
{
    const float brightness = apvts.getRawParameterValue ("brightness")->load();
    auto ir = MetalIRGenerator::generate (currentSampleRate, 0.7, brightness);
    juce::AudioBuffer<float> irBuffer (1, (int) ir.size());
    irBuffer.copyFrom (0, 0, ir.data(), (int) ir.size());
    convolution.loadImpulseResponse (std::move (irBuffer), currentSampleRate,
        juce::dsp::Convolution::Stereo::no,
        juce::dsp::Convolution::Trim::no,
        juce::dsp::Convolution::Normalise::yes);
}

//==============================================================================
void CoggAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                       juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh      = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    // Layers are signed semitones (-12..+12). PitchShifter voice 0 plays at +upSemitones and
    // voice 1 at -downSemitones, so layer 2 is negated to share the same sign convention.
    auto snapSemitones = [] (float v)
    {
        const float n = std::round (v);
        return std::abs (v - n) < 0.05f ? n : v;
    };
    const float layer1 = snapSemitones (apvts.getRawParameterValue ("layer1")->load());
    const float layer2 = snapSemitones (apvts.getRawParameterValue ("layer2")->load());

    PitchShifter::Parameters pp;
    pp.upSemitones   = layer1;
    pp.downSemitones = -layer2;
    pp.upMix         = apvts.getRawParameterValue ("upMix")    ->load();
    pp.downMix       = apvts.getRawParameterValue ("downMix")  ->load();
    pp.dryMix        = apvts.getRawParameterValue ("pitchDry") ->load();
    pitchShifter.setParameters (pp);

    const float grind        = apvts.getRawParameterValue ("grind")      ->load();
    const float drive        = apvts.getRawParameterValue ("drive")      ->load() * (1.0f + grind * 4.0f);
    const float impact       = apvts.getRawParameterValue ("impact")     ->load();
    const float harmonics    = apvts.getRawParameterValue ("harmonics")  ->load() + grind * 0.4f;
    const float convMix      = apvts.getRawParameterValue ("convMix")    ->load();
    const float outGainDb    = apvts.getRawParameterValue ("outputGain") ->load();
    const float makeupGainDb = apvts.getRawParameterValue ("makeupGain") ->load();
    const float mix          = apvts.getRawParameterValue ("mix")        ->load();
    const bool  metalPreDist = apvts.getRawParameterValue ("metalPreDist")->load() > 0.5f;

    // convPitch: snap to integer if within ±0.05 of one
    float rawConvPitch = apvts.getRawParameterValue ("convPitch")->load();
    const float nearestInt = std::round (rawConvPitch);
    if (std::abs (rawConvPitch - nearestInt) < 0.05f)
        rawConvPitch = nearestInt;
    const float convPitchSemitones = rawConvPitch;

    if (mix < 0.005f)
        return;

    TransientMetalShaper::Parameters tp;
    tp.impact     = impact;
    tp.brightness = apvts.getRawParameterValue ("brightness")->load();
    tp.decay      = 0.3f + impact * 0.5f;
    tp.threshold  = 0.15f;
    transientShaper.setParameters (tp);

    dryBuffer.setSize (numCh, numSamples, false, false, true);
    for (int ch = 0; ch < numCh; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    if (impact > 0.001f)
        transientShaper.process (buffer);

    pp.pitchMod = impact * 12.0f;
    pitchShifter.setParameters (pp);
    pitchShifter.setTransientLevel (transientShaper.getTransientLevel());

    if (std::abs (layer1) > 0.01f || std::abs (layer2) > 0.01f)
        pitchShifter.process (buffer);

    if (harmonics > 0.001f)
    {
        juce::AudioBuffer<float> hBuf (numCh, numSamples);
        for (int ch = 0; ch < numCh; ++ch)
            hBuf.copyFrom (ch, 0, buffer, ch, 0, numSamples);
        hBuf.applyGain (2.5f);
        for (int ch = 0; ch < numCh && ch < 2; ++ch)
        {
            auto* data = hBuf.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                data[i] = harmonicShaper[ch].processSample (data[i]);
        }
        hBuf.applyGain (0.4f);
        for (int ch = 0; ch < numCh; ++ch)
            buffer.addFrom (ch, 0, hBuf, ch, 0, numSamples, harmonics * 0.7f);
    }

    // ── PRE-DIST mode: run metal convolution BEFORE distortion ───────────────
    if (metalPreDist && convMix > 0.001f)
    {
        // Save signal before convolution for dry blend
        juce::AudioBuffer<float> preBuf (numCh, numSamples);
        for (int ch = 0; ch < numCh; ++ch)
            preBuf.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        // Convolution on a copy — we don't want to distort the wet reverb separately
        juce::AudioBuffer<float> convBuf (numCh, numSamples);
        for (int ch = 0; ch < numCh; ++ch)
            convBuf.copyFrom (ch, 0, buffer, ch, 0, numSamples);
        {
            auto block = juce::dsp::AudioBlock<float> (convBuf);
            convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        }

        // Optional pitch-shift on the reverb output
        if (std::abs (convPitchSemitones) > 0.01f)
        {
            PitchShifter::Parameters cpp;
            cpp.upSemitones   = convPitchSemitones > 0.0f ? convPitchSemitones : 0.0f;
            cpp.downSemitones = convPitchSemitones < 0.0f ? -convPitchSemitones : 0.0f;
            cpp.upMix         = convPitchSemitones > 0.0f ? 1.0f : 0.0f;
            cpp.downMix       = convPitchSemitones < 0.0f ? 1.0f : 0.0f;
            cpp.dryMix        = 0.0f;
            cpp.pitchMod      = 0.0f;
            convPitchShifter.setParameters (cpp);
            convPitchShifter.process (convBuf);
        }

        // Blend reverb into signal BEFORE distortion — the whole mix will get crushed
        for (int ch = 0; ch < numCh; ++ch)
        {
            buffer.applyGain (ch, 0, numSamples, 1.0f - convMix);
            buffer.addFrom   (ch, 0, convBuf, ch, 0, numSamples, convMix);
        }
    }

    // ── Distortion (always) ───────────────────────────────────────────────────
    buffer.applyGain (drive);
    for (int ch = 0; ch < numCh && ch < 2; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
            data[i] = distortionShaper[ch].processSample (data[i]);
    }

    for (int ch = 0; ch < numCh && ch < 2; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
            data[i] = antiAliasFilter[ch].processSample (0, data[i]);
    }

    // ── PARALLEL mode (default): run metal convolution AFTER distortion ───────
    if (!metalPreDist && convMix > 0.001f)
    {
        // Save post-distortion signal for dry blend
        juce::AudioBuffer<float> preBuf (numCh, numSamples);
        for (int ch = 0; ch < numCh; ++ch)
            preBuf.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        // Run convolution on buffer to get wet reverb signal
        auto block = juce::dsp::AudioBlock<float> (buffer);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));

        // Pitch shift the wet reverb output only
        if (std::abs (convPitchSemitones) > 0.01f)
        {
            PitchShifter::Parameters cpp;
            cpp.upSemitones   = convPitchSemitones > 0.0f ? convPitchSemitones : 0.0f;
            cpp.downSemitones = convPitchSemitones < 0.0f ? -convPitchSemitones : 0.0f;
            cpp.upMix         = convPitchSemitones > 0.0f ? 1.0f : 0.0f;
            cpp.downMix       = convPitchSemitones < 0.0f ? 1.0f : 0.0f;
            cpp.dryMix        = 0.0f;
            cpp.pitchMod      = 0.0f;
            convPitchShifter.setParameters (cpp);
            convPitchShifter.process (buffer);
        }

        // Blend: pitch-shifted wet reverb + original pre-convolution dry
        for (int ch = 0; ch < numCh; ++ch)
        {
            buffer.applyGain (ch, 0, numSamples, convMix);
            buffer.addFrom (ch, 0, preBuf, ch, 0, numSamples, 1.0f - convMix);
        }
    }

    outputGain.setGainDecibels (outGainDb);
    {
        auto block = juce::dsp::AudioBlock<float> (buffer);
        outputGain.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    for (int ch = 0; ch < numCh; ++ch)
    {
        buffer.applyGain (ch, 0, numSamples, mix);
        buffer.addFrom (ch, 0, dryBuffer, ch, 0, numSamples, 1.0f - mix);
    }

    {
        const float* inputSig   = dryBuffer.getReadPointer (0);
        const float attackCoef  = 1.0f - std::exp (-1.0f / (kGateAttack  * (float) currentSampleRate));
        const float releaseCoef = 1.0f - std::exp (-1.0f / (kGateRelease * (float) currentSampleRate));
        for (int i = 0; i < numSamples; ++i)
        {
            const float inputLevel = std::abs (inputSig[i]);
            if (inputLevel > gateEnv)
                gateEnv += attackCoef  * (inputLevel - gateEnv);
            else
                gateEnv += releaseCoef * (inputLevel - gateEnv);
            const float gateGain = gateEnv > kGateThresh ? 1.0f : gateEnv / kGateThresh;
            for (int ch = 0; ch < numCh; ++ch)
                buffer.getWritePointer (ch)[i] *= gateGain;
        }
        if (gateEnv < kGateThresh * 0.01f)
        {
            pitchShifter.reset();
            convPitchShifter.reset();
            transientShaper.reset();
            dryBuffer.clear();
        }
    }

    makeupGain.setGainDecibels (makeupGainDb);
    {
        auto block = juce::dsp::AudioBlock<float> (buffer);
        makeupGain.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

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
void CoggAudioProcessor::fillScopeBuffer (ScopeComponent& scope)
{
    const int wp = scopeWritePos.load (std::memory_order_acquire);
    constexpr int chunk = 256;
    const int start = (wp - chunk + kScopeRingSize) % kScopeRingSize;
    if (start + chunk <= kScopeRingSize)
        scope.pushBuffer (scopeRing.data() + start, chunk);
    else
    {
        const int part1 = kScopeRingSize - start;
        scope.pushBuffer (scopeRing.data() + start, part1);
        scope.pushBuffer (scopeRing.data(), chunk - part1);
    }
}

//==============================================================================
void CoggAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", currentPresetIndex, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void CoggAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xmlState);
        currentPresetIndex = tree.getProperty ("presetIndex", 0);

        // Sessions saved before v1.5 stored "pitchUp" / "pitchDown" (0..24 st each).
        // Convert them: layer 1 = +up, layer 2 = -down, both clamped to +-12.
        if (! tree.getChildWithProperty ("id", "layer1").isValid())
        {
            auto addLayer = [&tree] (const juce::String& id, float value)
            {
                juce::ValueTree node ("PARAM");
                node.setProperty ("id", id, nullptr);
                node.setProperty ("value", value, nullptr);
                tree.appendChild (node, nullptr);
            };

            auto oldUp   = tree.getChildWithProperty ("id", "pitchUp");
            auto oldDown = tree.getChildWithProperty ("id", "pitchDown");

            if (oldUp.isValid())
            {
                addLayer ("layer1", juce::jlimit (-12.0f, 12.0f, (float) oldUp.getProperty ("value")));
                tree.removeChild (oldUp, nullptr);
            }
            if (oldDown.isValid())
            {
                addLayer ("layer2", -juce::jlimit (0.0f, 12.0f, (float) oldDown.getProperty ("value")));
                tree.removeChild (oldDown, nullptr);
            }
        }

        apvts.replaceState (tree);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CoggAudioProcessor();
}

//==============================================================================
void CoggAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer&)
{
    pitchShifter.reset();
    convPitchShifter.reset();
    transientShaper.reset();
    gateEnv = 0.0f;
    dryBuffer.clear();
    buffer.clear();
}

//==============================================================================
juce::AudioProcessorEditor* CoggAudioProcessor::createEditor()
{
    return new CoggAudioEditor (*this);
}
