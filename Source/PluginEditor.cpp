#include "PluginEditor.h"
#include <cmath>

namespace
{
// Richer fill colors so white text remains crisp and high-contrast when a season is active
juce::Colour getSeasonButtonFill (int seasonIndex)
{
    switch (seasonIndex)
    {
        case 0: return juce::Colour (0xff2b7eb8); // Winter - icy blue
        case 1: return juce::Colour (0xffcc6828); // Autumn - warm orange
        case 2: return juce::Colour (0xff3a8f45); // Spring - fresh green
        case 3: return juce::Colour (0xffc99718); // Summer - sunny gold
        default: return juce::Colour (0xff7d7d7d);
    }
}
} // namespace

void SeasonerLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                            int x, int y, int width, int height,
                                            float sliderPosProportional,
                                            float rotaryStartAngle,
                                            float rotaryEndAngle,
                                            juce::Slider& slider)
{
    const float diameter = static_cast<float> (std::min (width, height)) - 8.0f;
    const float radius = diameter * 0.5f;
    const float centreX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const float centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;

    // Solid dark-grey knob body matching reference layout
    g.setColour (juce::Colour (0xff484848));
    g.fillEllipse (centreX - radius, centreY - radius, diameter, diameter);

    // Subtle season-colored outer progress arc when knob > 0%
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    if (sliderPosProportional > 0.005f)
    {
        juce::Path arcPath;
        arcPath.addCentredArc (centreX, centreY, radius + 2.5f, radius + 2.5f,
                               0.0f, rotaryStartAngle, angle, true);
        g.setColour (accentColour.withAlpha (0.85f));
        g.strokePath (arcPath, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Crisp white radial pointer line
    const float innerR = radius * 0.36f;
    const float outerR = radius * 0.86f;
    const float sinA = std::sin (angle);
    const float cosA = -std::cos (angle);

    g.setColour (juce::Colours::white);
    g.drawLine (centreX + innerR * sinA,
                centreY + innerR * cosA,
                centreX + outerR * sinA,
                centreY + outerR * cosA,
                3.0f);

    // Show clean percentage readout inside knob while hovering or dragging
    if (slider.isMouseOverOrDragging())
    {
        g.setColour (juce::Colours::white.withAlpha (0.88f));
        g.setFont (juce::FontOptions (12.0f));
        const int pct = juce::roundToInt (slider.getValue());
        g.drawText (juce::String (pct) + "%",
                    juce::Rectangle<float> (centreX - radius, centreY - 8.0f, diameter, 16.0f),
                    juce::Justification::centred, false);
    }
}

SeasonButton::SeasonButton (const juce::String& text, juce::Colour seasonColour)
    : juce::TextButton (text), activeColour (seasonColour)
{
    setClickingTogglesState (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SeasonButton::paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    const bool isActive = getToggleState();
    auto bounds = getLocalBounds().toFloat();

    juce::Colour fill = isActive ? activeColour : juce::Colour (0xff7d7d7d);
    if (shouldDrawButtonAsDown)
        fill = fill.darker (0.14f);
    else if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter (0.08f);

    g.setColour (fill);
    g.fillRect (bounds);

    if (isActive)
    {
        g.setColour (juce::Colours::white.withAlpha (0.70f));
        g.drawRect (bounds.reduced (1.0f), 2.0f);
    }

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (23.0f));
    g.drawText (getButtonText(), bounds, juce::Justification::centred, false);
}

SeasonerAudioProcessorEditor::SeasonerAudioProcessorEditor (SeasonerAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    for (int i = 0; i < 4; ++i)
    {
        seasonButtons[static_cast<size_t> (i)] = std::make_unique<SeasonButton> (
            seasoner::kSeasons[static_cast<size_t> (i)].name,
            getSeasonButtonFill (i));
        auto* btn = seasonButtons[static_cast<size_t> (i)].get();
        btn->onClick = [this, i] { selectSeason (i); };
        addAndMakeVisible (btn);
    }

    configureKnob (boostSlider,      boostLabel,      "Boost");
    configureKnob (saturationSlider, saturationLabel, "Saturate");
    configureKnob (sparkleSlider,    sparkleLabel,    "Sparkle");

    auto& apvts = audioProcessor.getAPVTS();
    boostAttachment      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, SeasonerAudioProcessor::kParamBoost, boostSlider);
    saturationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, SeasonerAudioProcessor::kParamSaturation, saturationSlider);
    sparkleAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, SeasonerAudioProcessor::kParamSparkle, sparkleSlider);

    apvts.addParameterListener (SeasonerAudioProcessor::kParamSeason, this);

    const int initialSeason = juce::jlimit (0, 3, juce::roundToInt (apvts.getRawParameterValue (SeasonerAudioProcessor::kParamSeason)->load()));
    updateSeasonButtons (initialSeason);

    setSize (330, 500);
}

SeasonerAudioProcessorEditor::~SeasonerAudioProcessorEditor()
{
    audioProcessor.getAPVTS().removeParameterListener (SeasonerAudioProcessor::kParamSeason, this);
    boostSlider.setLookAndFeel (nullptr);
    saturationSlider.setLookAndFeel (nullptr);
    sparkleSlider.setLookAndFeel (nullptr);
}

void SeasonerAudioProcessorEditor::configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& text)
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setDoubleClickReturnValue (true, 0.0);
    slider.setLookAndFeel (&lookAndFeel);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f,
                                true);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, juce::Colours::white);
    label.setFont (juce::FontOptions (21.0f));
    addAndMakeVisible (label);
}

void SeasonerAudioProcessorEditor::selectSeason (int seasonIndex)
{
    if (auto* param = audioProcessor.getAPVTS().getParameter (SeasonerAudioProcessor::kParamSeason))
    {
        const float normalized = param->convertTo0to1 (static_cast<float> (seasonIndex));
        param->beginChangeGesture();
        param->setValueNotifyingHost (normalized);
        param->endChangeGesture();
    }
}

void SeasonerAudioProcessorEditor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == SeasonerAudioProcessor::kParamSeason)
    {
        const int idx = juce::jlimit (0, 3, juce::roundToInt (newValue));
        juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer<SeasonerAudioProcessorEditor> (this), idx] {
            if (safeThis != nullptr)
                safeThis->updateSeasonButtons (idx);
        });
    }
}

void SeasonerAudioProcessorEditor::updateSeasonButtons (int activeSeasonIndex)
{
    currentSeason = juce::jlimit (0, 3, activeSeasonIndex);
    for (int i = 0; i < 4; ++i)
        seasonButtons[static_cast<size_t> (i)]->setToggleState (i == currentSeason, juce::dontSendNotification);

    lookAndFeel.setAccentColour (juce::Colour (seasoner::kSeasons[static_cast<size_t> (currentSeason)].colorArgb));
    repaint();
}

void SeasonerAudioProcessorEditor::paint (juce::Graphics& g)
{
    const int topHeight = juce::roundToInt (static_cast<float> (getHeight()) * 0.56f);

    // Top half: dark grey behind the 2x2 season grid
    g.setColour (juce::Colour (0xff444444));
    g.fillRect (0, 0, getWidth(), topHeight);

    // Bottom half: pure black behind the three knobs
    g.setColour (juce::Colours::black);
    g.fillRect (0, topHeight, getWidth(), getHeight() - topHeight);
}

void SeasonerAudioProcessorEditor::resized()
{
    if (seasonButtons[0] == nullptr || seasonButtons[1] == nullptr
        || seasonButtons[2] == nullptr || seasonButtons[3] == nullptr)
        return;

    const int w = getWidth();
    const int h = getHeight();
    const int topHeight = juce::roundToInt (static_cast<float> (h) * 0.56f);

    // 2x2 season grid matching reference image:
    // Top-Left: Winter (0), Top-Right: Autumn (1)
    // Bottom-Left: Summer (3), Bottom-Right: Spring (2)
    constexpr int pad = 12;
    constexpr int gap = 12;
    const int btnW = (w - 2 * pad - gap) / 2;
    const int btnH = (topHeight - 2 * pad - gap) / 2;

    seasonButtons[0]->setBounds (pad,             pad,            btnW, btnH); // Winter
    seasonButtons[1]->setBounds (pad + btnW + gap, pad,            btnW, btnH); // Autumn
    seasonButtons[3]->setBounds (pad,             pad + btnH + gap, btnW, btnH); // Summer
    seasonButtons[2]->setBounds (pad + btnW + gap, pad + btnH + gap, btnW, btnH); // Spring

    // Bottom section: 3 rotary knobs in triangle layout (center "Saturate" higher)
    const int knobSize = 96;
    const int labelH = 26;
    const int sideY = topHeight + 38;
    const int centerY = topHeight + 12;
    const int leftX = 18;
    const int rightX = w - 18 - knobSize;
    const int centerX = (w - knobSize) / 2;

    boostSlider.setBounds      (leftX,   sideY,   knobSize, knobSize);
    boostLabel.setBounds       (leftX - 6, sideY + knobSize + 4, knobSize + 12, labelH);

    saturationSlider.setBounds (centerX, centerY, knobSize, knobSize);
    saturationLabel.setBounds  (centerX - 8, centerY + knobSize + 4, knobSize + 16, labelH);

    sparkleSlider.setBounds    (rightX,  sideY,   knobSize, knobSize);
    sparkleLabel.setBounds     (rightX - 6, sideY + knobSize + 4, knobSize + 12, labelH);
}
