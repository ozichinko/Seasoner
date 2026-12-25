#pragma once

#include "FreqRangeBar.h"
#include "PluginProcessor.h"
#include "SeasonArtwork.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

class SeasonerKnobLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    enum class IconType { Filter, Boost, Sparkle, Saturate, Gain };

    void setAccentColour (juce::Colour c) noexcept { accentColour = c; }
    void setUiScale (float s) noexcept { uiScale = s; }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override;

private:
    static void drawKnobIcon (juce::Graphics& g, IconType icon, juce::Rectangle<float> r, bool enabled);

    juce::Colour accentColour { seasoner::kSeasons[0].accentArgb };
    float uiScale = 1.0f;
};

class SeasonCardButton final : public juce::Button
{
public:
    SeasonCardButton (int seasonIdx, const seasoner::SeasonArtwork& art);

    void setUiScale (float s) noexcept { uiScale = s; }
    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    int seasonIndex = 0;
    const seasoner::SeasonArtwork& artwork;
    float uiScale = 1.0f;
};

class PillToggleButton final : public juce::Button
{
public:
    PillToggleButton (const juce::String& name, bool dualSideLabels, juce::String leftLbl = {}, juce::String rightLbl = {});
    void setAccentColour (juce::Colour c) noexcept { accentColour = c; }
    void setUiScale (float s) noexcept { uiScale = s; }
    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    bool twoLabels = false;
    juce::String leftText;
    juce::String rightText;
    juce::Colour accentColour { 0xff4aa8f0 };
    float uiScale = 1.0f;
};

class InfoOverlay final : public juce::Component
{
public:
    std::function<void()> onClose;

    InfoOverlay();
    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    juce::TextButton closeButton { "OK" };
    juce::Rectangle<float> cardBounds;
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
    void updateSeasonVisuals (int activeSeasonIndex);
    void updateAutoGainState();
    void configureKnob (juce::Slider& slider,
                        juce::Label& label,
                        const juce::String& text,
                        SeasonerKnobLookAndFeel::IconType iconType,
                        bool isBipolarGain = false);

    void showPresetMenu();
    void savePresetAsync();
    void loadPresetAsync();
    void refreshPresetLabel();

    SeasonerAudioProcessor& audioProcessor;
    SeasonerKnobLookAndFeel lookAndFeel;
    seasoner::SeasonArtwork artwork;

    juce::Label titleLabel;
    juce::TextButton prevPresetBtn { "<" };
    juce::TextButton presetNameBtn { "Default" };
    juce::TextButton nextPresetBtn { ">" };
    juce::TextButton infoBtn { "Info" };

    std::array<std::unique_ptr<SeasonCardButton>, 4> seasonButtons;
    seasoner::FreqRangeBar freqRangeBar;

    juce::Slider filterSlider;
    juce::Slider boostSlider;
    juce::Slider sparkleSlider;
    juce::Slider saturateSlider;
    juce::Slider gainSlider;

    juce::Label filterLabel;
    juce::Label boostLabel;
    juce::Label sparkleLabel;
    juce::Label saturateLabel;
    juce::Label gainLabel;
    juce::Label autoGainLabel;

    std::unique_ptr<PillToggleButton> satModeToggle;
    std::unique_ptr<PillToggleButton> autoGainToggle;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> filterAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> boostAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sparkleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> saturateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAttachment;

    std::unique_ptr<juce::ResizableCornerComponent> resizerCorner;
    juce::ComponentBoundsConstrainer resizeConstrainer;
    std::unique_ptr<InfoOverlay> infoOverlay;
    std::unique_ptr<juce::FileChooser> fileChooser;

    int currentSeason = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeasonerAudioProcessorEditor)
};
