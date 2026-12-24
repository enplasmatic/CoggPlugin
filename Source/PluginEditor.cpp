#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "CoggFontData.h"

namespace CoggColours
{
    const juce::Colour bg         (0xff1a1a1a);
    const juce::Colour panel      (0xff1e1e1e);
    const juce::Colour gearDark   (0xff2e2e2e);
    const juce::Colour gearStroke (0xff3d3d3d);
    const juce::Colour accent     (0xffcc4400);
    const juce::Colour scopeBg    (0xff030d03);
    const juce::Colour scopeGrid  (0xff0d2a0d);
    const juce::Colour scopeLine  (0xff39ff14);
    const juce::Colour knobBody   (0xff3a3a3a);
    const juce::Colour knobTrack  (0xff252525);
    const juce::Colour textDim    (0xff777777);
    const juce::Colour textBright (0xffd0d0d0);
    const juce::Colour divider    (0xff2a2a2a);
}

static constexpr int kLeftPanelW  = 200;
static constexpr int kRightPanelW = 220;

//==============================================================================
GearComponent::GearComponent() { startTimerHz (60); }
GearComponent::~GearComponent() { stopTimer(); }

void GearComponent::timerCallback()
{
    const float speed = 0.004f + grindValue * 0.06f;
    gearAngle += speed;
    if (gearAngle > juce::MathConstants<float>::twoPi)
        gearAngle -= juce::MathConstants<float>::twoPi;
    repaint();
}

void GearComponent::drawGear (juce::Graphics& g, float cx, float cy,
                               float outerR, float innerR, int teeth, float angle)
{
    juce::Path path;
    const float arc = juce::MathConstants<float>::twoPi / (float) teeth * 0.3f;
    for (int i = 0; i < teeth; ++i)
    {
        const float base = angle + (float) i / (float) teeth * juce::MathConstants<float>::twoPi;
        const float a0 = base - arc * 1.5f;
        const float a1 = base - arc * 0.5f;
        const float a2 = base + arc * 0.5f;
        const float a3 = base + arc * 1.5f;
        auto pt = [&] (float r, float a) -> juce::Point<float>
        { return { cx + r * std::cos (a), cy + r * std::sin (a) }; };
        if (i == 0) path.startNewSubPath (pt (innerR, a0));
        else        path.lineTo          (pt (innerR, a0));
        path.lineTo (pt (outerR, a1));
        path.lineTo (pt (outerR, a2));
        path.lineTo (pt (innerR, a3));
    }
    path.closeSubPath();
    g.setColour (CoggColours::gearDark);
    g.fillPath (path);
    g.setColour (CoggColours::gearStroke);
    g.strokePath (path, juce::PathStrokeType (1.0f));
}

void GearComponent::paint (juce::Graphics& g)
{
    const float cx     = getWidth()  * 0.5f;
    const float cy     = getHeight() * 0.5f;
    const float outerR = juce::jmin (cx, cy) - 2.0f;
    const float innerR = outerR * 0.72f;
    drawGear (g, cx, cy, outerR, innerR, 12, gearAngle);
    g.setColour (juce::Colour (0xffcc4400));
    g.drawEllipse (cx - innerR * 0.78f, cy - innerR * 0.78f,
                   innerR * 1.56f, innerR * 1.56f, 2.0f);
}

//==============================================================================
ScopeComponent::ScopeComponent() : rng (1337)
{
    scopeBuf.fill (0.0f);
    startTimerHz (30);
}
ScopeComponent::~ScopeComponent() { stopTimer(); }
void ScopeComponent::timerCallback() { repaint(); }

void ScopeComponent::pushBuffer (const float* data, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        scopeBuf[writePos] = data[i];
        writePos = (writePos + 1) % kScopeSize;
    }
}

void ScopeComponent::paint (juce::Graphics& g)
{
    const int W = getWidth();
    const int H = getHeight();
    g.setColour (CoggColours::scopeBg);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    g.setColour (CoggColours::scopeGrid);
    for (int i = 1; i < 8; ++i) g.drawVerticalLine   (i * W / 8, 0.0f, (float) H);
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine (i * H / 4, 0.0f, (float) W);
    g.setColour (CoggColours::scopeGrid.brighter (0.4f));
    g.drawVerticalLine   (W / 2, 0.0f, (float) H);
    g.drawHorizontalLine (H / 2, 0.0f, (float) W);
    std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
    juce::Path wave;
    bool first = true;
    for (int x = 0; x < W; ++x)
    {
        const int idx = (writePos + x * kScopeSize / W) % kScopeSize;
        float s = scopeBuf[idx];
        s += std::sin ((float) x * 0.15f + (float) writePos * 0.02f) * 0.15f;
        s += noise (rng) * scatterValue * 0.08f;
        const float py = (float) H * 0.5f - s * (float) H * 0.4f;
        if (first) { wave.startNewSubPath ((float) x, py); first = false; }
        else         wave.lineTo           ((float) x, py);
    }
    g.setColour (CoggColours::scopeLine.withAlpha (0.18f));
    g.strokePath (wave, juce::PathStrokeType (4.0f));
    g.setColour (CoggColours::scopeLine);
    g.strokePath (wave, juce::PathStrokeType (1.5f));
    g.setColour (CoggColours::scopeGrid.brighter (0.3f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 3.0f, 0.5f);
}

//==============================================================================
CoggLookAndFeel::CoggLookAndFeel()
{
    regularFace = juce::Typeface::createSystemTypefaceFor (CoggFontData::regular, CoggFontData::regularSize);
    boldFace    = juce::Typeface::createSystemTypefaceFor (CoggFontData::bold,    CoggFontData::boldSize);

    setColour (juce::Slider::rotarySliderFillColourId,         CoggColours::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId,      CoggColours::knobTrack);
    setColour (juce::Slider::thumbColourId,                    CoggColours::accent);
    setColour (juce::Slider::trackColourId,                    CoggColours::knobTrack);
    setColour (juce::Slider::backgroundColourId,               CoggColours::knobTrack);
    setColour (juce::Slider::textBoxTextColourId,              CoggColours::textDim);
    setColour (juce::Slider::textBoxBackgroundColourId,        juce::Colour (0xff141414));
    setColour (juce::Slider::textBoxOutlineColourId,           CoggColours::divider);
    setColour (juce::Label::textColourId,                      CoggColours::textDim);
    setColour (juce::ComboBox::backgroundColourId,             juce::Colour (0xff232323));
    setColour (juce::ComboBox::textColourId,                   CoggColours::textBright);
    setColour (juce::ComboBox::outlineColourId,                CoggColours::divider);
    setColour (juce::ComboBox::arrowColourId,                  CoggColours::accent);
    setColour (juce::PopupMenu::backgroundColourId,            juce::Colour (0xff1e1e1e));
    setColour (juce::PopupMenu::textColourId,                  CoggColours::textBright);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, CoggColours::accent);
    setColour (juce::TextButton::buttonColourId,               juce::Colour (0xff232323));
    setColour (juce::TextButton::textColourOffId,              CoggColours::textBright);
}

void CoggLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                         int x, int y, int w, int h,
                                         float sliderPos,
                                         float startAngle, float endAngle,
                                         juce::Slider& slider)
{
    const float hpi = juce::MathConstants<float>::halfPi;
    startAngle -= hpi;
    endAngle   -= hpi;
    const float cx    = x + w * 0.5f;
    const float cy    = y + h * 0.5f;
    const float r     = juce::jmin (w, h) * 0.5f - 5.0f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const bool isGrind = (slider.getName() == "GRIND");

    if (isGrind)
    {
        g.setColour (juce::Colours::white);
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        juce::Path track, fill;
        track.addCentredArc (cx, cy, r + 3.0f, r + 3.0f, 0.0f, startAngle+hpi, endAngle+hpi, true);
        fill .addCentredArc (cx, cy, r + 3.0f, r + 3.0f, 0.0f, startAngle+hpi, angle+hpi,    true);
        g.setColour (CoggColours::gearDark);
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (CoggColours::accent);
        g.strokePath (fill,  juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float px = cx + std::cos (angle) * r * 0.6f;
        const float py = cy + std::sin (angle) * r * 0.6f;
        g.setColour (CoggColours::bg);
        g.drawLine (cx, cy, px, py, 3.0f);
        return;
    }

    juce::Path track, fill;
    track.addCentredArc (cx, cy, r, r, 0.0f, startAngle+hpi, endAngle+hpi, true);
    fill .addCentredArc (cx, cy, r, r, 0.0f, startAngle+hpi, angle+hpi,    true);
    g.setColour (CoggColours::knobTrack);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (CoggColours::accent);
    g.strokePath (fill,  juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (CoggColours::knobBody);
    g.fillEllipse (cx - r * 0.68f, cy - r * 0.68f, r * 1.36f, r * 1.36f);
    g.setColour (CoggColours::knobTrack);
    g.drawEllipse (cx - r * 0.68f, cy - r * 0.68f, r * 1.36f, r * 1.36f, 1.0f);
    const float px = cx + std::cos (angle) * r * 0.52f;
    const float py = cy + std::sin (angle) * r * 0.52f;
    g.setColour (CoggColours::textBright);
    g.drawLine (cx, cy, px, py, 2.0f);
}

juce::Font CoggLookAndFeel::font (float height, bool bold) const
{
    // Barlow Semi Condensed is narrower and sits smaller than Helvetica/Arial at the same
    // height, so every size in the UI is scaled up a little. Change this one number to
    // make all text bigger or smaller.
    constexpr float kFontScale = 1.12f;

    const auto& face = bold ? boldFace : regularFace;
    if (face.get() == nullptr)   // font failed to load: fall back to the system font
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));

    return juce::Font (juce::FontOptions (face).withHeight (height * kFontScale));
}

juce::Font CoggLookAndFeel::getLabelFont (juce::Label& label)
{
    if (label.isBeingEdited())
        return font (9.0f);
    return font (11.0f);
}

juce::Font CoggLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return font (13.0f);
}

juce::Font CoggLookAndFeel::getPopupMenuFont()
{
    return font (13.0f);
}

juce::Font CoggLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return font (juce::jmin (12.0f, (float) buttonHeight * 0.6f), true);
}

void CoggLookAndFeel::drawLinearSlider (juce::Graphics& g,
                                         int x, int y, int w, int h,
                                         float sliderPos, float, float,
                                         juce::Slider::SliderStyle, juce::Slider&)
{
    const float cx     = x + w * 0.5f;
    const float trackW = 5.0f;
    const float thumbW = 18.0f;
    const float thumbH = 9.0f;
    g.setColour (CoggColours::knobTrack);
    g.fillRoundedRectangle (cx - trackW * 0.5f, (float) y, trackW, (float) h, 2.0f);
    g.setColour (CoggColours::accent.withAlpha (0.5f));
    g.fillRoundedRectangle (cx - trackW * 0.5f, sliderPos, trackW,
                            (float) (y + h) - sliderPos, 2.0f);
    g.setColour (CoggColours::knobBody);
    g.fillRoundedRectangle (cx - thumbW * 0.5f, sliderPos - thumbH * 0.5f,
                            thumbW, thumbH, 2.0f);
    g.setColour (CoggColours::gearStroke);
    g.drawRoundedRectangle (cx - thumbW * 0.5f, sliderPos - thumbH * 0.5f,
                            thumbW, thumbH, 2.0f, 1.0f);
    g.setColour (CoggColours::textDim);
    for (int i = -1; i <= 1; ++i)
        g.drawHorizontalLine ((int) (sliderPos + i * 2.5f),
                              cx - thumbW * 0.3f, cx + thumbW * 0.3f);
}

//==============================================================================
CoggAudioEditor::CoggAudioEditor (CoggAudioProcessor& p)
    : AudioProcessorEditor (p),
      audioProcessor (p),
      convPitchAtt  (p.apvts, "convPitch",  convPitchSlider),
      makeupGainAtt (p.apvts, "makeupGain", makeupGainSlider),
      gritAtt       (p.apvts, "harmonics",  gritSlider),
      metalAtt      (p.apvts, "convMix",    metalSlider),
      impactAtt     (p.apvts, "impact",     impactSlider),
      metalPreDistAtt (p.apvts, "metalPreDist", metalPreDistBtn),
      grindAtt      (p.apvts, "grind",      grindSlider),
      layer1Att     (p.apvts, "layer1",     layer1Knob),
      layer2Att     (p.apvts, "layer2",     layer2Knob),
      mixAtt        (p.apvts, "mix",        mixKnob)
{
    setLookAndFeel (&laf);

    // ── Conv pitch knob (top of left half) ───────────────────────────────
    setupKnob (convPitchSlider, convPitchLabel, "TONE");
    convPitchSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 14);
    convPitchSlider.setTextValueSuffix (" st");
    convPitchSlider.setNumDecimalPlacesToDisplay (1);
    convPitchSlider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    // Snap to integer semitones when within ±0.05
    convPitchSlider.onValueChange = [this]
    {
        const float v = (float) convPitchSlider.getValue();
        const float nearest = std::round (v);
        if (std::abs (v - nearest) < 0.05f && v != nearest)
            convPitchSlider.setValue (nearest, juce::sendNotificationSync);
    };

    // ── Makeup gain knob (bottom of left half) ───────────────────────────
    setupKnob (makeupGainSlider, makeupGainLabel, "GAIN");
    makeupGainSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 14);
    makeupGainSlider.setTextValueSuffix (" dB");
    makeupGainSlider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);

    // ── Left panel right-half knobs ───────────────────────────────────────
    setupKnob (gritSlider,   gritLabel,   "GRIT");
    setupKnob (metalSlider,  metalLabel,  "METAL");
    setupKnob (impactSlider, impactLabel, "IMPACT");

    // ── Metal pre-dist toggle button ──────────────────────────────────────
    metalPreDistBtn.setClickingTogglesState (true);
    metalPreDistBtn.setColour (juce::TextButton::buttonColourId,   juce::Colour (0xff1a1a1a));
    metalPreDistBtn.setColour (juce::TextButton::buttonOnColourId, CoggColours::accent);
    metalPreDistBtn.setColour (juce::TextButton::textColourOffId,  CoggColours::textDim);
    metalPreDistBtn.setColour (juce::TextButton::textColourOnId,   juce::Colours::white);
    addAndMakeVisible (metalPreDistBtn);

    // ── Grind ─────────────────────────────────────────────────────────────
    grindSlider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    grindSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    grindSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                     juce::MathConstants<float>::pi * 2.75f, true);
    grindSlider.setName ("GRIND");
    grindLabel.setText ("GRIND", juce::dontSendNotification);
    grindLabel.setFont (laf.font (9.5f, true));
    grindLabel.setColour (juce::Label::textColourId, CoggColours::accent);
    grindLabel.setJustificationType (juce::Justification::centred);

    // ── Right panel knobs ─────────────────────────────────────────────────
    setupKnob (layer1Knob, layer1Label, "LAYER 1");
    setupKnob (layer2Knob, layer2Label, "LAYER 2");
    setupKnob (mixKnob,    mixLabel,    "MIX");
    for (auto* s : { &layer1Knob, &layer2Knob, &mixKnob })
        s->setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);

    // Layers snap to whole semitones when within +-0.05 (same behaviour as TONE)
    for (auto* s : { &layer1Knob, &layer2Knob })
    {
        s->onValueChange = [s]
        {
            const float v = (float) s->getValue();
            const float nearest = std::round (v);
            if (std::abs (v - nearest) < 0.05f && v != nearest)
                s->setValue (nearest, juce::sendNotificationSync);
        };
    }

    // ── Preset bar ────────────────────────────────────────────────────────
    const auto& presets = CoggAudioProcessor::getPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
        presetBox.addItem (presets[(size_t) i].name, i + 1);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.onChange = [this] { presetChanged(); };
    addAndMakeVisible (presetBox);

    presetLabel.setText ("PRESET", juce::dontSendNotification);
    presetLabel.setFont (laf.font (8.5f, true));
    presetLabel.setColour (juce::Label::textColourId, CoggColours::textDim);
    presetLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (presetLabel);

    prevPresetBtn.onClick = [this] { stepPreset (-1); };
    nextPresetBtn.onClick = [this] { stepPreset (+1); };
    addAndMakeVisible (prevPresetBtn);
    addAndMakeVisible (nextPresetBtn);

    addAndMakeVisible (gear);
    addAndMakeVisible (scope);
    addAndMakeVisible (grindSlider);
    addAndMakeVisible (grindLabel);

    setSize (720, 300);
    startTimerHz (30);
}

CoggAudioEditor::~CoggAudioEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void CoggAudioEditor::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isRightButtonDown())
        if (auto* slider = dynamic_cast<juce::Slider*> (e.eventComponent))
            slider->showTextBox();
}

void CoggAudioEditor::setupKnob (juce::Slider& s, juce::Label& l,
                                  const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 14);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                           juce::MathConstants<float>::pi * 2.75f, true);
    s.addMouseListener (this, false);
    addAndMakeVisible (s);
    l.setText (text, juce::dontSendNotification);
    l.setFont (laf.font (9.5f, true));
    l.setColour (juce::Label::textColourId, CoggColours::textDim);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

//==============================================================================
void CoggAudioEditor::presetChanged()
{
    const int selectedId = presetBox.getSelectedId();
    if (selectedId <= 0) return;
    audioProcessor.loadPreset (selectedId - 1);
}

void CoggAudioEditor::stepPreset (int direction)
{
    const auto& presets  = CoggAudioProcessor::getPresets();
    const int numPresets = (int) presets.size();
    if (numPresets == 0) return;
    int currentIndex = presetBox.getSelectedId() - 1;
    if (currentIndex < 0) currentIndex = 0;
    int newIndex = (currentIndex + direction + numPresets) % numPresets;
    presetBox.setSelectedId (newIndex + 1, juce::sendNotificationSync);
}

void CoggAudioEditor::timerCallback()
{
    const float grind = audioProcessor.apvts.getRawParameterValue ("grind")    ->load();
    const float grit  = audioProcessor.apvts.getRawParameterValue ("harmonics")->load();
    gear.setGrindValue (grind);
    scope.setGrindValue (grind);
    scope.setGritValue (grit);
    scope.setScatterValue (0.0f);
    audioProcessor.fillScopeBuffer (scope);
    const int processorIndex = audioProcessor.getCurrentPresetIndex();
    if (presetBox.getSelectedId() != processorIndex + 1)
        presetBox.setSelectedId (processorIndex + 1, juce::dontSendNotification);
}

//==============================================================================
void CoggAudioEditor::paint (juce::Graphics& g)
{
    const int W          = getWidth();
    const int H          = getHeight();
    const int presetBarH = 28;

    g.fillAll (CoggColours::bg);

    g.setColour (CoggColours::panel);
    g.fillRect (0, 0, W, presetBarH);
    g.setColour (CoggColours::divider);
    g.drawHorizontalLine (presetBarH, 0.0f, (float) W);

    g.setColour (CoggColours::panel);
    g.fillRect (0, presetBarH, kLeftPanelW, H - presetBarH);
    g.setColour (CoggColours::divider);
    g.drawVerticalLine (kLeftPanelW, (float) presetBarH, (float) H);

    // Divider inside left panel between left-half knobs and right-half knobs
    g.setColour (CoggColours::divider);
    g.drawVerticalLine (kLeftPanelW / 2, (float) presetBarH, (float) H);

    g.setColour (CoggColours::panel);
    g.fillRect (W - kRightPanelW, presetBarH, kRightPanelW, H - presetBarH);
    g.setColour (CoggColours::divider);
    g.drawVerticalLine (W - kRightPanelW, (float) presetBarH, (float) H);

    g.setColour (juce::Colours::white);
    g.setFont (laf.font (20.0f, true));
    g.drawText ("COGG", W - kRightPanelW + 4, presetBarH + 6, kRightPanelW - 8, 24,
                juce::Justification::centredRight);
    g.setColour (CoggColours::textDim);
    g.setFont (laf.font (8.0f));
    g.drawText ("BY PLASMATIC", W - kRightPanelW + 4, presetBarH + 30, kRightPanelW - 8, 12,
                juce::Justification::centredRight);

    const int rivetPositions[][2] = {
        {6,          presetBarH + 6}, {W - 10,               presetBarH + 6},
        {6,          H - 10},         {W - 10,               H - 10},
        {kLeftPanelW + 6, presetBarH + 6}, {kLeftPanelW + 6, H - 10},
        {W - kRightPanelW - 4, presetBarH + 6}, {W - kRightPanelW - 4, H - 10}
    };
    for (auto& rp : rivetPositions)
    {
        g.setColour (juce::Colour (0xff333333));
        g.fillEllipse ((float) rp[0] - 3, (float) rp[1] - 3, 6, 6);
        g.setColour (CoggColours::gearStroke);
        g.drawEllipse ((float) rp[0] - 3, (float) rp[1] - 3, 6, 6, 0.5f);
    }

    g.setColour (CoggColours::textDim);
    g.setFont (laf.font (9.0f, true));
    const int centreZoneX = kLeftPanelW;
    const int centreZoneW = W - kLeftPanelW - kRightPanelW;
    g.drawText ("GRIND", centreZoneX, presetBarH + H / 2 + 14, centreZoneW, 14,
                juce::Justification::centred);
}

//==============================================================================
void CoggAudioEditor::resized()
{
    const int W          = getWidth();
    const int H          = getHeight();
    const int labelH     = 14;
    const int presetBarH = 28;

    // ── Preset bar ────────────────────────────────────────────────────────
    {
        const int margin = 8;
        const int btnW   = 22;
        const int labelW = 50;
        const int gap    = 4;
        int px = margin;
        presetLabel.setBounds (px, 0, labelW, presetBarH);
        px += labelW + gap;
        prevPresetBtn.setBounds (px, 4, btnW, presetBarH - 8);
        px += btnW + gap;
        const int comboW = W - px - btnW - gap - margin;
        presetBox.setBounds (px, 4, comboW, presetBarH - 8);
        px += comboW + gap;
        nextPresetBtn.setBounds (px, 4, btnW, presetBarH - 8);
    }

    const int contentTop = presetBarH;
    const int contentH   = H - presetBarH;

    // ── Left panel ────────────────────────────────────────────────────────
    {
        const int halfW  = kLeftPanelW / 2;   // 100px each half
        const int margin = 4;

        // Each knob slot height
        const int knobSlotH = contentH / 3;  // smaller — two knobs take 2/3 of height

        // Total group height = convPitch knob slot + makeupGain knob slot
        const int groupH = knobSlotH * 2;
        // Y-centre the group within the content area
        const int groupY = contentTop + (contentH - groupH) / 2;

        const int knobW = halfW - margin * 2;

        // makeupGain knob — top of the group
        const int mgY = groupY;
        makeupGainLabel.setBounds  (margin, mgY, halfW - margin, labelH);
        makeupGainSlider.setBounds (margin, mgY + labelH, knobW, knobSlotH - labelH - 4);

        // convPitch (TONE) knob — bottom of the group
        const int cpY = groupY + knobSlotH;
        convPitchLabel.setBounds  (margin, cpY, halfW - margin, labelH);
        convPitchSlider.setBounds (margin, cpY + labelH, knobW, knobSlotH - labelH - 4);

        // Three knobs in right half of left panel
        const int knobH = (contentH - 20) / 3;
        int ky = contentTop + 10;

        // GRIT
        gritLabel .setBounds (halfW, ky, halfW, labelH);
        gritSlider.setBounds (halfW + margin, ky + labelH, halfW - margin * 2, knobH - labelH - 4);
        ky += knobH;

        // METAL — label on left, PRE toggle button on right of same row
        {
            constexpr int btnW = 26;
            constexpr int btnH = 13;
            const int labelAvailW = halfW - btnW - 2;
            metalLabel.setBounds (halfW, ky, labelAvailW, labelH);
            metalPreDistBtn.setBounds (halfW + labelAvailW + 2, ky, btnW, btnH);
            metalSlider.setBounds (halfW + margin, ky + labelH, halfW - margin * 2, knobH - labelH - 4);
        }
        ky += knobH;

        // IMPACT
        impactLabel .setBounds (halfW, ky, halfW, labelH);
        impactSlider.setBounds (halfW + margin, ky + labelH, halfW - margin * 2, knobH - labelH - 4);
    }

    // ── Centre gear + grind ───────────────────────────────────────────────
    {
        const int centreZoneX = kLeftPanelW;
        const int centreZoneW = W - kLeftPanelW - kRightPanelW;
        const int gearSize    = contentH - 20;
        const int gearX       = centreZoneX + (centreZoneW - gearSize) / 2;
        gear.setBounds (gearX, contentTop + 10, gearSize, gearSize);
        const int knobSize = (int) (gearSize * 0.52f);
        const int knobX    = gearX + (gearSize - knobSize) / 2;
        const int knobY    = contentTop + 10 + (gearSize - knobSize) / 2;
        grindSlider.setBounds (knobX, knobY, knobSize, knobSize);
        grindLabel .setBounds (gearX, contentTop + 10 + gearSize - 20, gearSize, 16);
    }

    // ── Right panel ───────────────────────────────────────────────────────
    {
        const int scopeMargin = 10;
        const int rpX    = W - kRightPanelW + 2 + scopeMargin;
        const int rpW    = kRightPanelW - 4 - scopeMargin * 2;
        const int scopeH = contentH / 2 - 10;
        scope.setBounds (rpX, contentTop + 46, rpW, scopeH);

        // LAYER 1 / LAYER 2 / MIX: compact knobs, centred in their column and in the free space
        const int knobAreaY = contentTop + 46 + scopeH + 8;
        const int knobAreaH = H - knobAreaY - 8;
        const int colW      = (kRightPanelW - 4) / 3;
        constexpr int knobW = 58;   // slider width (same as its value box)
        constexpr int knobH = 62;   // 14 px value box + a 48 px knob area
        const int blockY    = knobAreaY + juce::jmax (0, (knobAreaH - (labelH + knobH)) / 2);
        int fx = W - kRightPanelW + 2;
        for (auto pair : { std::make_pair (&layer1Knob, &layer1Label),
                           std::make_pair (&layer2Knob, &layer2Label),
                           std::make_pair (&mixKnob,    &mixLabel) })
        {
            pair.second->setBounds (fx, blockY, colW, labelH);
            pair.first ->setBounds (fx + (colW - knobW) / 2, blockY + labelH, knobW, knobH);
            fx += colW;
        }
    }
}
