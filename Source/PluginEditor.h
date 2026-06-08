#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <random>

//==============================================================================
// GearComponent — draws and animates the cog, hosts the Grind knob
//==============================================================================
class GearComponent : public juce::Component,
                      public juce::Timer
{
public:
    GearComponent();
    ~GearComponent() override { stopTimer(); }

    void paint (juce::Graphics&) override;

    // Call this every frame with the current grind value (0–1)
    void setGrindValue (float v) { grindValue = v; }

    // Timer drives the rotation
    void timerCallback() override
    {
        // Rotate proportional to grind; always creep slightly so it looks alive
        const float speed = 0.004f + grindValue * 0.06f;
        gearAngle += speed;
        if (agearAngle > juce::MathConstants<float>::twoPi)
            gearAngle -= juce::MathConstants<float>::twoPi;
        repaint();
    }

private:
    void drawGear (juce::Graphics& g, float cx, float cy,
                   float outerR, float innerR, int teeth, float angle);

    float gearAngle  = 0.0f;
    float grindValue = 0.35f;
};

//==============================================================================
// ScopeComponent — CRT-style oscilloscope display
//==============================================================================
class ScopeComponent : public juce::Component,
                       public juce::Timer
{
public:
    ScopeComponent();
    ~ScopeComponent() override { stopTimer(); }

    // Push a block of output samples in from the processor
    void pushBuffer (const float* data, int numSamples);

    void setGrindValue  (float v) { grindValue  = v; }
    void setGritValue   (float v) { gritValue   = v; }
    void setScatterValue(float v) { scatterValue = v; }

    void paint (juce::Graphics&) override;
    void timerCallback() override { repaint(); }

private:
    static constexpr int kScopeSize = 512;
    std::array<float, kScopeSize> scopeBuf {};
    int writePos = 0;

    float grindValue   = 0.0f;
    float gritValue    = 0.0f;
    float scatterValue = 0.0f;

    std::mt19937 rng { 1337 };
};

//==============================================================================
// CoggLookAndFeel
//==============================================================================
class CoggLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CoggLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
    void drawLinearSlider  (juce::Graphics&, int x, int y, int w, int h,
                            float sliderPos, float minPos, float maxPos,
                            juce::Slider::SliderStyle, juce::Slider&) override;
};

//==============================================================================
// Main editor
//==============================================================================
class IndustrialMetallizerAudioEditor : public juce::AudioProcessorEditor,
                                         public juce::Timer
{
public:
    explicit IndustrialMetallizerAudioEditor (IndustrialMetallizerAudioProcessor&);
    ~IndustrialMetallizerAudioEditor() override;

    void paint   (juce::Graphics&) override;
    void resized () override;
    void timerCallback() override;   // polls params → updates gear + scope

private:
    IndustrialMetallizerAudioProcessor& audioProcessor;
    CoggLookAndFeel laf;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;

    //── Left panel knobs ──────────────────────────────────────────────────────
    juce::Slider gritSlider, scatterSlider, metalSlider;
    juce::Label  gritLabel,  scatterLabel,  metalLabel;
    SliderAtt    gritAtt,    scatterAtt,    metalAtt;

    //── Centre — Grind macro knob ─────────────────────────────────────────────
    juce::Slider grindSlider;
    juce::Label  grindLabel;
    SliderAtt    grindAtt;

    //── Right panel faders ────────────────────────────────────────────────────
    juce::Slider upFader, downFader, mixFader;
    juce::Label  upLabel,  downLabel,  mixLabel;
    SliderAtt    upAtt,    downAtt,    mixAtt;

    //── Sub-components ────────────────────────────────────────────────────────
    GearComponent  gear;
    ScopeComponent scope;

    void setupKnob  (juce::Slider&, juce::Label&, const juce::String&);
    void setupFader (juce::Slider&, juce::Label&, const juce::String&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IndustrialMetallizerAudioEditor)
};
