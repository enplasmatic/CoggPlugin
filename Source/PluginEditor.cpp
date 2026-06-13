#include "PluginEditor.h"
#include "PluginProcessor.h"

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

//==============================================================================
// GearComponent
//==============================================================================
GearComponent::GearComponent()
{
    startTimerHz (60);
}

GearComponent::~GearComponent()
{
    stopTimer();
}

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
        {
            return { cx + r * std::cos (a), cy + r * std::sin (a) };
        };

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

    // Don't fill the centre — the Grind knob component sits behind and shows through
    // Just draw the orange ring to define the knob area
    g.setColour (juce::Colour (0xffcc4400));
    g.drawEllipse (cx - innerR * 0.78f, cy - innerR * 0.78f,
                   innerR * 1.56f, innerR * 1.56f, 2.0f);
}

//==============================================================================
// ScopeComponent
//==============================================================================
ScopeComponent::ScopeComponent()
    : rng (1337)
{
    scopeBuf.fill (0.0f);
    startTimerHz (30);
}

ScopeComponent::~ScopeComponent()
{
    stopTimer();
}

void ScopeComponent::timerCallback()
{
    repaint();
}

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

    // Graticule
    g.setColour (CoggColours::scopeGrid);
    for (int i = 1; i < 8; ++i)
        g.drawVerticalLine   (i * W / 8, 0.0f, (float) H);
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine (i * H / 4, 0.0f, (float) W);
    g.setColour (CoggColours::scopeGrid.brighter (0.4f));
    g.drawVerticalLine   (W / 2, 0.0f, (float) H);
    g.drawHorizontalLine (H / 2, 0.0f, (float) W);

    // Waveform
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
// CoggLookAndFeel
//==============================================================================
CoggLookAndFeel::CoggLookAndFeel()
{
    setColour (juce::Slider::rotarySliderFillColourId,     CoggColours::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId,  CoggColours::knobTrack);
    setColour (juce::Slider::thumbColourId,                CoggColours::accent);
    setColour (juce::Slider::trackColourId,                CoggColours::knobTrack);
    setColour (juce::Slider::backgroundColourId,           CoggColours::knobTrack);
    setColour (juce::Slider::textBoxTextColourId,          CoggColours::textDim);
    setColour (juce::Slider::textBoxBackgroundColourId,    juce::Colour (0xff141414));
    setColour (juce::Slider::textBoxOutlineColourId,       CoggColours::divider);
    setColour (juce::Label::textColourId,                  CoggColours::textDim);
}

void CoggLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                         int x, int y, int w, int h,
                                         float sliderPos,
                                         float startAngle, float endAngle,
                                         juce::Slider& slider)
{
//    startAngle = startAngle + 2 * juce::MathConstants<float>::halfPi;
//    endAngle = endAngle + 2 * juce::MathConstants<float>::halfPi;
    const float hpi = juce::MathConstants<float>::halfPi;
    startAngle -= hpi;
    endAngle -= hpi;
    const float cx    = x + w * 0.5f;
    const float cy    = y + h * 0.5f;
    const float r     = juce::jmin (w, h) * 0.5f - 5.0f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    
    const bool isGrind = (slider.getName() == "GRIND");

    if (isGrind)
    {
        // White filled body — clearly visible inside dark gear
        g.setColour (juce::Colours::white);
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);

        // Thick orange arc
        juce::Path track, fill;
        track.addCentredArc (cx, cy, r + 3.0f, r + 3.0f, 0.0f, startAngle+hpi, endAngle+hpi, true);
        fill .addCentredArc (cx, cy, r + 3.0f, r + 3.0f, 0.0f, startAngle+hpi, angle+hpi,    true);
        g.setColour (CoggColours::gearDark);
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (CoggColours::accent);
        g.strokePath (fill,  juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Dark pointer line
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
// Editor
//==============================================================================
CoggAudioEditor::CoggAudioEditor (
    CoggAudioProcessor& p)
    : AudioProcessorEditor (p),
      audioProcessor (p),
      gritAtt    (p.apvts, "harmonics",  gritSlider),
      metalAtt   (p.apvts, "convMix",    metalSlider),
      impactAtt  (p.apvts, "impact",     impactSlider),
      grindAtt   (p.apvts, "grind",      grindSlider),
      upAtt      (p.apvts, "pitchUp",    upFader),
      downAtt    (p.apvts, "pitchDown",  downFader),
      mixAtt     (p.apvts, "mix",        mixFader)
{
    setLookAndFeel (&laf);

    setupKnob (gritSlider,    gritLabel,    "GRIT");
    setupKnob (metalSlider,   metalLabel,   "METAL");
    setupKnob (impactSlider,  impactLabel,  "IMPACT");

    // Grind knob set up manually — added after gear so it renders on top
    grindSlider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    grindSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    grindSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                     juce::MathConstants<float>::pi * 2.75f, true);
    grindSlider.setName ("GRIND");
    grindLabel.setText ("GRIND", juce::dontSendNotification);
    grindLabel.setFont (juce::Font (9.5f).boldened());
    grindLabel.setColour (juce::Label::textColourId, CoggColours::accent);
    grindLabel.setJustificationType (juce::Justification::centred);

    setupFader (upFader,   upLabel,   "UP");
    setupFader (downFader, downLabel, "DOWN");
    setupFader (mixFader,  mixLabel,  "MIX");

    addAndMakeVisible (gear);
    addAndMakeVisible (scope);
    addAndMakeVisible (grindSlider);  // add after gear so it renders on top
    addAndMakeVisible (grindLabel);

    setSize (560, 240);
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
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 14);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                           juce::MathConstants<float>::pi * 2.75f, true);
    s.addMouseListener (this, false);

    addAndMakeVisible (s);
    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::Font (9.5f).boldened());
    l.setColour (juce::Label::textColourId, CoggColours::textDim);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

void CoggAudioEditor::setupFader (juce::Slider& s, juce::Label& l,
                                                    const juce::String& text)
{
    s.setSliderStyle (juce::Slider::LinearVertical);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (s);
    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::Font (9.5f).boldened());
    l.setColour (juce::Label::textColourId, CoggColours::textDim);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

void CoggAudioEditor::timerCallback()
{
    const float grind   = audioProcessor.apvts.getRawParameterValue ("grind")    ->load();
    const float grit    = audioProcessor.apvts.getRawParameterValue ("harmonics")->load();
    const float grindNorm = grind;

    gear.setGrindValue (grindNorm);
    scope.setGrindValue (grindNorm);
    scope.setGritValue (grit);
    scope.setScatterValue (0.0f);

    audioProcessor.fillScopeBuffer (scope);
}

void CoggAudioEditor::paint (juce::Graphics& g)
{
    const int W = getWidth();
    const int H = getHeight();

    g.fillAll (CoggColours::bg);

    g.setColour (CoggColours::panel);
    g.fillRect (0, 0, 120, H);
    g.setColour (CoggColours::divider);
    g.drawVerticalLine (120, 0.0f, (float) H);

    g.setColour (CoggColours::panel);
    g.fillRect (W - 190, 0, 190, H);
    g.setColour (CoggColours::divider);
    g.drawVerticalLine (W - 190, 0.0f, (float) H);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (20.0f).boldened());
    g.drawText ("COGG", W - 186, 6, 182, 24, juce::Justification::centredRight);

    g.setColour (CoggColours::textDim);
    g.setFont (juce::Font (8.0f));
    g.drawText ("BY PLASMATIC", W - 186, 30, 182, 12, juce::Justification::centredRight);

    // Rivets
    const int rivetPositions[][2] = {
        {6,6},{W-10,6},{6,H-10},{W-10,H-10},
        {126,6},{126,H-10},{W-194,6},{W-194,H-10}
    };
    for (auto& rp : rivetPositions)
    {
        g.setColour (juce::Colour (0xff333333));
        g.fillEllipse ((float)rp[0]-3, (float)rp[1]-3, 6, 6);
        g.setColour (CoggColours::gearStroke);
        g.drawEllipse ((float)rp[0]-3, (float)rp[1]-3, 6, 6, 0.5f);
    }

    g.setColour (CoggColours::textDim);
    g.setFont (juce::Font (9.0f).boldened());
    g.drawText ("GRIND", 120, H / 2 + 28, 250, 14, juce::Justification::centred);
}

void CoggAudioEditor::resized()
{
    const int W = getWidth();
    const int H = getHeight();
    const int labelH = 14;

    // Left panel knobs — 3 stacked
    const int knobH = (H - 20) / 3;
    int ky = 10;
    for (auto pair : { std::make_pair (&gritSlider,   &gritLabel),
                       std::make_pair (&metalSlider,  &metalLabel),
                       std::make_pair (&impactSlider, &impactLabel) })
    {
        pair.second->setBounds (0, ky, 120, labelH);
        pair.first ->setBounds (10, ky + labelH, 100, knobH - labelH - 4);
        ky += knobH;
    }

    // Centre gear + grind knob
    const int gearSize = H - 20;
    const int gearX    = 120 + ((W - 310 - gearSize) / 2);
    gear.setBounds (gearX, 10, gearSize, gearSize);

    // Grind knob — larger, centred inside gear hole
    const int knobSize = (int) (gearSize * 0.52f);
    const int knobX    = gearX + (gearSize - knobSize) / 2;
    const int knobY    = 10   + (gearSize - knobSize) / 2;
    grindSlider.setBounds (knobX, knobY, knobSize, knobSize);
    grindLabel .setBounds (gearX, 10 + gearSize - 20, gearSize, 16);

    // Right panel
    const int rpX    = W - 188;
    const int rpW    = 184;
    const int scopeH = H / 2 - 10;
    scope.setBounds (rpX + 2, 46, rpW - 4, scopeH);

    const int faderAreaY = 46 + scopeH + 8;
    const int faderH     = H - faderAreaY - labelH - 8;
    const int faderW     = rpW / 3;
    int fx = rpX;
    for (auto pair : { std::make_pair (&upFader, &upLabel),
                       std::make_pair (&downFader, &downLabel),
                       std::make_pair (&mixFader, &mixLabel) })
    {
        pair.first ->setBounds (fx + 4,  faderAreaY, faderW - 8, faderH);
        pair.second->setBounds (fx,      faderAreaY + faderH + 2, faderW, labelH);
        fx += faderW;
    }
}
