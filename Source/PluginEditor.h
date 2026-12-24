#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <random>
#include <array>

class CoggAudioProcessor;

//==============================================================================
class GearComponent : public juce::Component,
                      public juce::Timer
{
public:
    GearComponent();
    ~GearComponent() override;
    void paint (juce::Graphics&) override;
    void setGrindValue (float v) { grindValue = v; }
    void timerCallback() override;

private:
    void drawGear (juce::Graphics&, float cx, float cy,
                   float outerR, float innerR, int teeth, float angle);
    float gearAngle  = 0.0f;
    float grindValue = 0.35f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GearComponent)
};

//==============================================================================
class ScopeComponent : public juce::Component,
                       public juce::Timer
{
public:
    ScopeComponent();
    ~ScopeComponent() override;
    void pushBuffer (const float* data, int numSamples);
    void setGrindValue   (float v) { grindValue   = v; }
    void setGritValue    (float v) { gritValue    = v; }
    void setScatterValue (float v) { scatterValue = v; }
    void paint (juce::Graphics&) override;
    void timerCallback() override;

private:
    static constexpr int kScopeSize = 512;
    std::array<float, kScopeSize> scopeBuf;
    int writePos       = 0;
    float grindValue   = 0.0f;
    float gritValue    = 0.0f;
    float scatterValue = 0.0f;
    std::mt19937 rng;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeComponent)
};

//==============================================================================
class CoggLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CoggLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    // The one place every piece of text in the plugin gets its font from.
    juce::Font font (float height, bool bold = false) const;

private:
    juce::Typeface::Ptr regularFace, boldFace;
};

//==============================================================================
class CoggAudioEditor : public juce::AudioProcessorEditor,
                        public juce::Timer
{
public:
    void mouseDown (const juce::MouseEvent& e) override;

    explicit CoggAudioEditor (CoggAudioProcessor&);
    ~CoggAudioEditor() override;
    void paint   (juce::Graphics&) override;
    void resized () override;
    void timerCallback() override;

private:
    CoggAudioProcessor& audioProcessor;
    CoggLookAndFeel laf;

    using SliderAtt  = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt  = juce::AudioProcessorValueTreeState::ButtonAttachment;

    // ── Left half of left panel: conv pitch (top) + makeup gain (bottom) ──
    juce::Slider convPitchSlider;
    juce::Label  convPitchLabel;
    SliderAtt    convPitchAtt;

    juce::Slider makeupGainSlider;
    juce::Label  makeupGainLabel;
    SliderAtt    makeupGainAtt;

    // ── Right half of left panel: 3 knobs ────────────────────────────────
    juce::Slider gritSlider, metalSlider, impactSlider;
    juce::Label  gritLabel,  metalLabel,  impactLabel;
    SliderAtt    gritAtt,    metalAtt,    impactAtt;

    // ── Metal pre-dist toggle ─────────────────────────────────────────────
    juce::TextButton metalPreDistBtn { "PRE" };
    ButtonAtt        metalPreDistAtt;

    // ── Grind (centre) ────────────────────────────────────────────────────
    juce::Slider grindSlider;
    juce::Label  grindLabel;
    SliderAtt    grindAtt;

    // ── Right panel knobs ─────────────────────────────────────────────────
    juce::Slider layer1Knob, layer2Knob, mixKnob;
    juce::Label  layer1Label, layer2Label, mixLabel;
    SliderAtt    layer1Att,   layer2Att,   mixAtt;

    // ── Preset selector ───────────────────────────────────────────────────
    juce::ComboBox   presetBox;
    juce::Label      presetLabel;
    juce::TextButton prevPresetBtn { "<" };
    juce::TextButton nextPresetBtn { ">" };
    void presetChanged();
    void stepPreset (int direction);

    GearComponent  gear;
    ScopeComponent scope;

    void setupKnob  (juce::Slider&, juce::Label&, const juce::String&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoggAudioEditor)
};
