#include "PluginEditor.h"
#include <random>

//==============================================================================
// Colour palette
//==============================================================================
namespace CoggColours
{
    const juce::Colour bg         { 0xff1a1a1a };
    const juce::Colour panel      { 0xff1e1e1e };
    const juce::Colour gearDark   { 0xff2e2e2e };
    const juce::Colour gearStroke { 0xff3d3d3d };
    const juce::Colour accent     { 0xffcc4400 };
    const juce::Colour scopeBg    { 0xff030d03 };
    const juce::Colour scopeGrid  { 0xff0d2a0d };
    const juce::Colour scopeLine  { 0xff39ff14 };
    const juce::Colour knobBody   { 0xff3a3a3a };
    const juce::Colour knobTrack  { 0xff252525 };
    const juce::Colour textDim    { 0xff777777 };
    const juce::Colour textBright { 0xffd0d0d0 };
    const juce::Colour divider    { 0xff2a2a2a };
}

//==============================================================================
// GearComponent
//==============================================================================
GearComponent::GearComponent()
{
    startTimerHz (60);
}

void GearComponent::drawGear (juce::Graphics& g, float cx, float cy,
                               float outerR, float innerR, int teeth, float angle)
{
    juce::Path gearPath;
    const float toothHalfArc = juce::MathConstants<float>::twoPi / (float)teeth * 0.3f;

    for (int i = 0; i < teeth; i++)
    {
        const float baseAngle = angle + (float)i / (float)teeth
                                * juce::MathConstants<float>::twoPi;
        const float a0 = baseAngle - toothHalfArc * 1.5f;
        const float a1 = baseAngle - toothHalfArc * 0.5f;
        const float a2 = baseAngle + toothHalfArc * 0.5f;
        const float a3 = baseAngle + toothHalfArc * 1.5f;

        auto pt = [&] (float r, float a) {
            return juce::Point<float> (cx + r * std::cos(a), cy + r * std::sin(a));
        };

        if (i == 0)
            gearPath.startNewSubPath (pt (innerR, a0));
        else
            gearPath.lineTo (pt (innerR, a0));

        gearPath.lineTo (pt (outerR, a1));
        gearPath.lineTo (pt (outerR, a2));
        gearPath.lineTo (pt (innerR, a3));
    }
    gearPath.closeSubPath();

    g.setColour (CoggColours::gearDark);
    g.fillPath (gearPath);
    g.setColour (CoggColours::gearStroke);
    g.strokePath (gearPath, juce::PathStrokeType (1.0f));
}

void GearComponent::paint (juce::Graphics& g)
{
    const float cx = getWidth()  * 0.5f;
    const float cy = getHeight() * 0.5f;
    const float outerR = std::min (cx, cy) - 2.0f;
    const float innerR = outerR * 0.72f;

    drawGear (g, cx, cy, outerR, innerR, 12, gearAngle);

    // Centre hole — the Grind knob sits visually inside this
    g.setColour (CoggColours::bg);
    g.fillEllipse (cx - innerR * 0.78f, cy - innerR * 0.78f,
                   innerR * 1.56f, innerR * 1.56f);
}

//==============================================================================
// ScopeComponent
//==============================================================================
ScopeComponent::ScopeComponent()
{
    scopeBuf.fill (0.0f);
    startTimerHz (30);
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

    // Background
    g.setColour (CoggColours::scopeBg);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);

    // Graticule
    g.setColour (CoggColours::scopeGrid);
    const int cols = 8, rows = 4;
    for (int i = 1; i < cols; i++)
        g.drawVerticalLine   (i * W / cols, 0, (float)H);
    for (int i = 1; i < rows; i++)
        g.drawHorizontalLine (i * H / rows, 0, (float)W);
    // Centre cross brighter
    g.setColour (CoggColours::scopeGrid.brighter (0.4f));
    g.drawVerticalLine   (W / 2, 0, (float)H);
    g.drawHorizontalLine (H / 2, 0, (float)W);

    // Waveform
    std::uniform_real_distribution<float> noiseDist (-1.0f, 1.0f);
    juce::Path wave;
    bool first = true;

    for (int x = 0; x < W; x++)
    {
        const int idx = (writePos + x * kScopeSize / W) % kScopeSize;
        float s = scopeBuf[idx];

        // Visually exaggerate the effect of params if no real audio
        s += std::sin ((float)x * 0.15f + (float)writePos * 0.02f) * 0.15f;
        s += noiseDist (rng) * scatterValue * 0.08f;

        const float py = (float)H * 0.5f - s * (float)H * 0.4f;
        if (first) { wave.startNewSubPath ((float)x, py); first = false; }
        else        wave.lineTo ((float)x, py);
    }

    g.setColour (CoggColours::scopeLine);
    g.strokePath (wave, juce::PathStrokeType (1.5f));

    // Phosphor bloom — second pass, thicker + dimmer
    g.setColour (CoggColours::scopeLine.withAlpha (0.15f));
    g.strokePath (wave, juce::PathStrokeType (4.0f));

    // Border
    g.setColour (CoggColours::scopeGrid.brighter (0.3f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 3.0f, 0.5f);
}

//==============================================================================
// CoggLookAndFeel
//==============================================================================
CoggLookAndFeel::CoggLookAndFeel()
{
    setColour (juce::Slider::rotarySliderFillColourId,    CoggColours::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, CoggColours::knobTrack);
    setColour (juce::Slider::thumbColourId,               CoggColours::accent);
    setColour (juce::Slider::trackColourId,               CoggColours::knobTrack);
    setColour (juce::Slider::backgroundColourId,          CoggColours::knobTrack);
    setColour (juce::Slider::textBoxTextColourId,         CoggColours::textDim);
    setColour (juce::Slider::textBoxBackgroundColourId,   juce::Colour (0xff141414));
    setColour (juce::Slider::textBoxOutlineColourId,      CoggColours::divider);
    setColour (juce::Label::textColourId,                 CoggColours::textDim);
}

void CoggLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                         int x, int y, int w, int h,
                                         float sliderPos,
                                         float startAngle, float endAngle,
                                         juce::Slider&)
{
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    const float r  = std::min (w, h) * 0.5f - 5.0f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Track arc
    juce::Path track;
    track.addCentredArc (cx, cy, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (CoggColours::knobTrack);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));

    // Fill arc
    juce::Path fill;
    fill.addCentredArc (cx, cy, r, r, 0.0f, startAngle, angle, true);
    g.setColour (CoggColours::accent);
    g.strokePath (fill, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));

    // Knob body
    g.setColour (CoggColours::knobBody);
    g.fillEllipse (cx - r * 0.68f, cy - r * 0.68f, r * 1.36f, r * 1.36f);
    g.setColour (CoggColours::knobTrack);
    g.drawEllipse (cx - r * 0.68f, cy - r * 0.68f, r * 1.36f, r * 1.36f, 1.0f);

    // Pointer line
    const float px = cx + std::cos (angle) * r * 0.52f;
    const float py = cy + std::sin (angle) * r * 0.52f;
    g.setColour (CoggColours::textBright);
    g.drawLine (cx, cy, px, py, 2.0f);
}

void CoggLookAndFeel::drawLinearSlider (juce::Graphics& g,
                                         int x, int y, int w, int h,
                                         float sliderPos, float /*minPos*/, float /*maxPos*/,
                                         juce::Slider::SliderStyle style, juce::Slider&)
{
    // Vertical fader
    const float trackW  = 5.0f;
    const float thumbW  = 18.0f;
    const float thumbH  = 9.0f;
    const float cx = x + w * 0.5f;

    // Track
    g.setColour (CoggColours::knobTrack);
    g.fillRoundedRectangle (cx - trackW * 0.5f, (float)y, trackW, (float)h, 2.0f);

    // Fill above thumb (accent)
    g.setColour (CoggColours::accent.withAlpha (0.5f));
    g.fillRoundedRectangle (cx - trackW * 0.5f, sliderPos, trackW,
                            (float)(y + h) - sliderPos, 2.0f);

    // Thumb
    g.setColour (CoggColours::knobBody);
    g.fillRoundedRectangle (cx - thumbW * 0.5f, sliderPos - thumbH * 0.5f,
                            thumbW, thumbH, 2.0f);
    g.setColour (CoggColours::gearStroke);
    g.drawRoundedRectangle (cx - thumbW * 0.5f, sliderPos - thumbH * 0.5f,
                            thumbW, thumbH, 2.0f, 1.0f);
    // Grip lines
    g.setColour (CoggColours::textDim);
    for (int i = -1; i <= 1; i++)
        g.drawHorizontalLine ((int)(sliderPos + i * 2.5f),
                              cx - thumbW * 0.3f, cx + thumbW * 0.3f);
}

//==============================================================================
// Editor
//==============================================================================
IndustrialMetallizerAudioEditor::IndustrialMetallizerAudioEditor (
    IndustrialMetallizerAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p),
      gritAtt    (p.apvts, "harmonics",  gritSlider),
      scatterAtt (p.apvts, "scatter",    scatterSlider),
      metalAtt   (p.apvts, "convMix",    metalSlider),
      grindAtt   (p.apvts, "drive",      grindSlider),
      upAtt      (p.apvts, "pitchUp",    upFader),
      downAtt    (p.apvts, "pitchDown",  downFader),
      mixAtt     (p.apvts, "mix",        mixFader)
{
    setLookAndFeel (&laf);

    setupKnob (gritSlider,     gritLabel,    "GRIT");
    setupKnob (scatterSlider,  scatterLabel, "SCATTER");
    setupKnob (metalSlider,    metalLabel,   "METAL");
    setupKnob (grindSlider,    grindLabel,   "GRIND");

    setupFader (upFader,   upLabel,   "UP");
    setupFader (downFader, downLabel, "DOWN");
    setupFader (mixFader,  mixLabel,  "MIX");

    addAndMakeVisible (gear);
    addAndMakeVisible (scope);

    // Grind knob sits on top of (inside) the gear visually
    grindSlider.setAlpha (0.0f);   // hide default bg — we draw it ourselves
    grindLabel.setVisible (false); // label is painted in paint()

    setSize (560, 240);
    startTimerHz (30);
}

IndustrialMetallizerAudioEditor::~IndustrialMetallizerAudioEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void IndustrialMetallizerAudioEditor::setupKnob (juce::Slider& s, juce::Label& l,
                                                   const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 14);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::Font (juce::FontOptions ("Courier New", 9.0f, juce::Font::bold)));
    l.setColour (juce::Label::textColourId, CoggColours::textDim);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

void IndustrialMetallizerAudioEditor::setupFader (juce::Slider& s, juce::Label& l,
                                                    const juce::String& text)
{
    s.setSliderStyle (juce::Slider::LinearVertical);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::Font (juce::FontOptions ("Courier New", 9.0f, juce::Font::bold)));
    l.setColour (juce::Label::textColourId, CoggColours::textDim);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

//==============================================================================
void IndustrialMetallizerAudioEditor::timerCallback()
{
    // Read live param values and push to sub-components
    const float grind   = audioProcessor.apvts.getRawParameterValue ("drive")    ->load();
    const float grit    = audioProcessor.apvts.getRawParameterValue ("harmonics")->load();
    const float scatter = audioProcessor.apvts.getRawParameterValue ("scatter")  ->load();

    // Normalise drive (1–40) to 0–1 for the gear speed
    const float grindNorm = (grind - 1.0f) / 39.0f;

    gear.setGrindValue (grindNorm);
    scope.setGrindValue (grindNorm);
    scope.setGritValue (grit);
    scope.setScatterValue (scatter);

    // Push latest output samples to scope
    // (processor fills a small ring buffer we read here)
    audioProcessor.fillScopeBuffer (scope);
}

//==============================================================================
void IndustrialMetallizerAudioEditor::paint (juce::Graphics& g)
{
    const int W = getWidth(), H = getHeight();

    // Background
    g.fillAll (CoggColours::bg);

    // Left panel bg
    g.setColour (CoggColours::panel);
    g.fillRect (0, 0, 120, H);
    g.setColour (CoggColours::divider);
    g.drawVerticalLine (120, 0, (float)H);

    // Right panel bg
    g.setColour (CoggColours::panel);
    g.fillRect (W - 190, 0, 190, H);
    g.setColour (CoggColours::divider);
    g.drawVerticalLine (W - 190, 0, (float)H);

    // COGG logo top right
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions ("Courier New", 20.0f, juce::Font::bold)));
    g.drawText ("COGG", W - 186, 6, 182, 24, juce::Justification::centredRight);

    // MODEL label
    g.setColour (CoggColours::textDim);
    g.setFont (juce::Font (juce::FontOptions ("Courier New", 8.0f, juce::Font::plain)));
    g.drawText ("MODEL CG-74", W - 186, 30, 182, 12, juce::Justification::centredRight);

    // Rivets — corners
    const juce::Colour rivet { 0xff333333 };
    for (auto [rx, ry] : std::initializer_list<std::pair<int,int>> {
            {6,6}, {W-10,6}, {6,H-10}, {W-10,H-10},
            {126,6}, {126,H-10}, {W-194,6}, {W-194,H-10} })
    {
        g.setColour (rivet);
        g.fillEllipse ((float)rx-3, (float)ry-3, 6, 6);
        g.setColour (CoggColours::gearStroke);
        g.drawEllipse ((float)rx-3, (float)ry-3, 6, 6, 0.5f);
    }

    // GRIND label inside gear centre
    g.setColour (CoggColours::textDim);
    g.setFont (juce::Font (juce::FontOptions ("Courier New", 9.0f, juce::Font::bold)));
    g.drawText ("GRIND", 120, getHeight()/2 + 28, 250, 14, juce::Justification::centred);
}

void IndustrialMetallizerAudioEditor::resized()
{
    const int W = getWidth(), H = getHeight();
    const int labelH = 14;

    // ── Left panel: 3 knobs stacked ───────────────────────────────────────────
    const int knobH = (H - 20) / 3;
    int ky = 10;
    for (auto [s, l] : std::initializer_list<std::pair<juce::Slider*, juce::Label*>> {
            {&gritSlider, &gritLabel}, {&scatterSlider, &scatterLabel}, {&metalSlider, &metalLabel} })
    {
        l->setBounds (0, ky, 120, labelH);
        s->setBounds (10, ky + labelH, 100, knobH - labelH - 4);
        ky += knobH;
    }

    // ── Centre panel: gear + grind knob ───────────────────────────────────────
    const int gearSize = H - 20;
    const int gearX    = 120 + ((W - 310 - gearSize) / 2);
    gear.setBounds (gearX, 10, gearSize, gearSize);

    // Grind knob sits centred inside the gear hole
    const int knobSize = (int)(gearSize * 0.48f);
    const int knobX    = gearX + (gearSize - knobSize) / 2;
    const int knobY    = 10   + (gearSize - knobSize) / 2 - 8;
    grindSlider.setBounds (knobX, knobY, knobSize, knobSize);

    // ── Right panel: scope top, faders bottom ─────────────────────────────────
    const int rpX     = W - 188;
    const int rpW     = 184;
    const int scopeH  = H / 2 - 10;
    scope.setBounds (rpX + 2, 46, rpW - 4, scopeH);

    const int faderAreaY = 46 + scopeH + 8;
    const int faderH     = H - faderAreaY - labelH - 8;
    const int faderW     = rpW / 3;
    int fx = rpX;
    for (auto [s, l] : std::initializer_list<std::pair<juce::Slider*, juce::Label*>> {
            {&upFader, &upLabel}, {&downFader, &downLabel}, {&mixFader, &mixLabel} })
    {
        s->setBounds (fx + 4, faderAreaY, faderW - 8, faderH);
        l->setBounds (fx, faderAreaY + faderH + 2, faderW, labelH);
        fx += faderW;
    }
}
