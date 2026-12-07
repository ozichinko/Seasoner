#pragma once

#include "PluginProcessor.h"
#include "dsp/SeasonConfig.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

class SeasonerLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void setAccentColour (juce::Colour c) noexcept { accentColour = c; }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider&) override;

private:
    juce::Colour accentColour { seasoner::kSeasons[0].colorArgb };
};

class SeasonButton final : public juce::TextButton
{
public:
    SeasonButton (const juce::String& text, juce::Colour seasonColour);
    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    juce::Colour activeColour;
};

class SeasonerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit SeasonerAudioProcessorEditor (SeasonerAudioProcessor&);
    ~SeasonerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void selectSeason (int seasonIndex);
    void updateSeasonButtons (int activeSeasonIndex);
    void configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& text);

    SeasonerAudioProcessor& audioProcessor;
    SeasonerLookAndFeel lookAndFeel;

    std::array<std::unique_ptr<SeasonButton>, 4> seasonButtons;

    juce::Slider boostSlider;
    juce::Slider saturationSlider;
    juce::Slider sparkleSlider;

    juce::Label boostLabel;
    juce::Label saturationLabel;
    juce::Label sparkleLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> boostAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> saturationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sparkleAttachment;

    int currentSeason = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeasonerAudioProcessorEditor)
};
