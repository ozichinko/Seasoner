#include "PluginEditor.h"
#include <cmath>

namespace
{
constexpr int kBaseWidth = 380;
constexpr int kBaseHeight = 610;
} // namespace

void SeasonerKnobLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                                int x, int y, int width, int height,
                                                float sliderPosProportional,
                                                float rotaryStartAngle,
                                                float rotaryEndAngle,
                                                juce::Slider& slider)
{
    const bool enabled = slider.isEnabled();
    const float alpha = enabled ? 1.0f : 0.35f;
    const float diameter = static_cast<float> (std::min (width, height)) - 8.0f * uiScale;
    const float radius = std::max (6.0f, diameter * 0.5f);
    const float centreX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const float centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;

    // Outer recessed bezel
    g.setColour (juce::Colour (0xff15181d).withMultipliedAlpha (alpha));
    g.fillEllipse (centreX - radius - 2.0f * uiScale,
                   centreY - radius - 2.0f * uiScale,
                   diameter + 4.0f * uiScale,
                   diameter + 4.0f * uiScale);

    // Metallic gradient knob body
    juce::ColourGradient bodyGrad (juce::Colour (0xff5c626a).withMultipliedAlpha (alpha),
                                   centreX, centreY - radius,
                                   juce::Colour (0xff353940).withMultipliedAlpha (alpha),
                                   centreX, centreY + radius, false);
    g.setGradientFill (bodyGrad);
    g.fillEllipse (centreX - radius, centreY - radius, diameter, diameter);

    // Subtle inner rim
    g.setColour (juce::Colour (0xff7b828c).withAlpha (0.45f * alpha));
    g.drawEllipse (centreX - radius + 1.0f, centreY - radius + 1.0f, diameter - 2.0f, diameter - 2.0f, 1.1f * uiScale);

    // Active arc around outer edge
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    const auto iconProp = slider.getProperties().getWithDefault ("iconType", 0);
    const auto iconType = static_cast<IconType> (static_cast<int> (iconProp));

    if (enabled && ((iconType == IconType::Gain && std::abs (slider.getValue()) > 0.05)
                    || (iconType != IconType::Gain && sliderPosProportional > 0.005f)))
    {
        juce::Path arcPath;
        const float startAng = (iconType == IconType::Gain)
                                   ? (rotaryStartAngle + 0.5f * (rotaryEndAngle - rotaryStartAngle))
                                   : rotaryStartAngle;
        arcPath.addCentredArc (centreX, centreY, radius + 2.5f * uiScale, radius + 2.5f * uiScale,
                               0.0f, startAng, angle, true);
        g.setColour (accentColour.withAlpha (0.90f));
        g.strokePath (arcPath, juce::PathStrokeType (2.2f * uiScale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Inner icon matching the concept art
    const float iconSize = radius * 0.85f;
    drawKnobIcon (g,
                  iconType,
                  juce::Rectangle<float> (centreX - iconSize * 0.5f, centreY - iconSize * 0.5f, iconSize, iconSize),
                  enabled);

    // Crisp pointer tick near the perimeter
    const float sinA = std::sin (angle);
    const float cosA = -std::cos (angle);
    const float r0 = radius * 0.64f;
    const float r1 = radius * 0.92f;
    g.setColour (juce::Colours::white.withMultipliedAlpha (alpha));
    g.drawLine (centreX + r0 * sinA, centreY + r0 * cosA,
                centreX + r1 * sinA, centreY + r1 * cosA,
                2.4f * uiScale);

    // Hover/drag value readout pill
    if (enabled && slider.isMouseOverOrDragging())
    {
        juce::String text;
        if (iconType == IconType::Gain)
        {
            const double db = slider.getValue();
            text = (db >= 0.05 ? "+" : "") + juce::String (db, 1) + " dB";
        }
        else
        {
            text = juce::String (juce::roundToInt (slider.getValue())) + "%";
        }

        const float pillW = std::max (diameter * 0.95f, 44.0f * uiScale);
        const float pillH = 16.0f * uiScale;
        const auto pillRect = juce::Rectangle<float> (centreX - pillW * 0.5f, centreY - pillH * 0.5f, pillW, pillH);

        g.setColour (juce::Colour (0xff12151a).withAlpha (0.92f));
        g.fillRoundedRectangle (pillRect, 4.0f * uiScale);
        g.setColour (accentColour.withAlpha (0.85f));
        g.drawRoundedRectangle (pillRect, 4.0f * uiScale, 1.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (10.5f * uiScale, juce::Font::bold));
        g.drawText (text, pillRect, juce::Justification::centred, false);
    }
}

void SeasonerKnobLookAndFeel::drawKnobIcon (juce::Graphics& g,
                                            IconType icon,
                                            juce::Rectangle<float> r,
                                            bool enabled)
{
    const float alpha = enabled ? 0.92f : 0.35f;
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    const float cx = r.getCentreX(), cy = r.getCentreY();

    switch (icon)
    {
        case IconType::Filter:
        {
            // Funnel icon
            juce::Path p;
            p.startNewSubPath (x + w * 0.14f, y + h * 0.20f);
            p.lineTo (x + w * 0.86f, y + h * 0.20f);
            p.lineTo (x + w * 0.58f, y + h * 0.56f);
            p.lineTo (x + w * 0.58f, y + h * 0.86f);
            p.lineTo (x + w * 0.42f, y + h * 0.78f);
            p.lineTo (x + w * 0.42f, y + h * 0.56f);
            p.closeSubPath();
            g.setColour (juce::Colour (0xffd8dde4).withAlpha (alpha));
            g.strokePath (p, juce::PathStrokeType (1.7f));
            break;
        }
        case IconType::Boost:
        {
            // Upward arrow
            juce::Path p;
            p.startNewSubPath (cx, y + h * 0.14f);
            p.lineTo (x + w * 0.82f, y + h * 0.48f);
            p.lineTo (x + w * 0.62f, y + h * 0.48f);
            p.lineTo (x + w * 0.62f, y + h * 0.86f);
            p.lineTo (x + w * 0.38f, y + h * 0.86f);
            p.lineTo (x + w * 0.38f, y + h * 0.48f);
            p.lineTo (x + w * 0.18f, y + h * 0.48f);
            p.closeSubPath();
            g.setColour (juce::Colour (0xffe8ecf2).withAlpha (alpha));
            g.fillPath (p);
            break;
        }
        case IconType::Sparkle:
        {
            // 4-point sparkle stars
            auto drawStar = [&] (float sx, float sy, float sr) {
                juce::Path s;
                s.startNewSubPath (sx, sy - sr);
                s.quadraticTo (sx, sy, sx + sr, sy);
                s.quadraticTo (sx, sy, sx, sy + sr);
                s.quadraticTo (sx, sy, sx - sr, sy);
                s.quadraticTo (sx, sy, sx, sy - sr);
                s.closeSubPath();
                g.fillPath (s);
            };
            g.setColour (juce::Colour (0xffeef2f7).withAlpha (alpha));
            drawStar (cx - w * 0.08f, cy + h * 0.06f, w * 0.34f);
            drawStar (cx + w * 0.24f, cy - h * 0.22f, w * 0.18f);
            break;
        }
        case IconType::Saturate:
        {
            // Warm flame icon
            juce::Path outer;
            outer.startNewSubPath (cx, y + h * 0.10f);
            outer.cubicTo (x + w * 0.86f, y + h * 0.42f, x + w * 0.84f, y + h * 0.88f, cx, y + h * 0.90f);
            outer.cubicTo (x + w * 0.16f, y + h * 0.88f, x + w * 0.14f, y + h * 0.42f, cx, y + h * 0.10f);
            outer.closeSubPath();
            g.setColour (juce::Colour (0xfff07828).withAlpha (alpha));
            g.fillPath (outer);

            juce::Path inner;
            inner.startNewSubPath (cx, y + h * 0.40f);
            inner.cubicTo (x + w * 0.68f, y + h * 0.58f, x + w * 0.66f, y + h * 0.84f, cx, y + h * 0.86f);
            inner.cubicTo (x + w * 0.34f, y + h * 0.84f, x + w * 0.32f, y + h * 0.58f, cx, y + h * 0.40f);
            inner.closeSubPath();
            g.setColour (juce::Colour (0xffffd352).withAlpha (alpha));
            g.fillPath (inner);
            break;
        }
        case IconType::Gain:
        {
            // Speaker icon
            juce::Path spk;
            spk.startNewSubPath (x + w * 0.16f, y + h * 0.38f);
            spk.lineTo (x + w * 0.36f, y + h * 0.38f);
            spk.lineTo (x + w * 0.58f, y + h * 0.18f);
            spk.lineTo (x + w * 0.58f, y + h * 0.82f);
            spk.lineTo (x + w * 0.36f, y + h * 0.62f);
            spk.lineTo (x + w * 0.16f, y + h * 0.62f);
            spk.closeSubPath();
            g.setColour (juce::Colour (0xffe2e6ec).withAlpha (alpha));
            g.fillPath (spk);

            juce::Path wave;
            wave.addCentredArc (x + w * 0.58f, cy, w * 0.18f, h * 0.22f, 0.0f, 0.6f, 2.5f, true);
            g.strokePath (wave, juce::PathStrokeType (1.4f));
            break;
        }
    }
}

SeasonCardButton::SeasonCardButton (int seasonIdx, const seasoner::SeasonArtwork& art)
    : juce::Button (seasoner::kSeasons[static_cast<size_t> (seasonIdx)].name),
      seasonIndex (seasonIdx),
      artwork (art)
{
    setClickingTogglesState (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SeasonCardButton::paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    const bool isActive = getToggleState();
    const auto& info = seasoner::kSeasons[static_cast<size_t> (seasonIndex)];
    const auto accent = juce::Colour (info.accentArgb);
    const auto labelBg = juce::Colour (info.labelBgArgb);

    const auto full = getLocalBounds().toFloat();
    const auto card = full.reduced (4.0f * uiScale);
    const float corner = 6.0f * uiScale;

    // Glowing aura around active card matching concept art
    if (isActive)
    {
        for (int ring = 4; ring >= 1; --ring)
        {
            const float expand = static_cast<float> (ring) * 1.35f * uiScale;
            g.setColour (accent.withAlpha (0.14f * static_cast<float> (5 - ring) * 0.45f));
            g.drawRoundedRectangle (card.expanded (expand), corner + expand * 0.5f, 2.0f * uiScale);
        }
    }

    // Clip card body (illustration top + colored label bottom)
    {
        juce::Graphics::ScopedSaveState clipState (g);
        juce::Path clip;
        clip.addRoundedRectangle (card, corner);
        g.reduceClipRegion (clip);

        const float bannerH = card.getHeight() * 0.25f;
        const auto artRect = card.withTrimmedBottom (bannerH);
        const auto labelRect = card.withTop (artRect.getBottom());

        artwork.drawSeasonScene (g, seasonIndex, artRect);

        if (! isActive)
        {
            g.setColour (juce::Colours::black.withAlpha (shouldDrawButtonAsHighlighted ? 0.08f : 0.18f));
            g.fillRect (artRect);
        }

        // Colored season banner
        juce::Colour bannerCol = isActive ? labelBg : labelBg.withMultipliedSaturation (0.78f).darker (0.08f);
        if (shouldDrawButtonAsDown)
            bannerCol = bannerCol.darker (0.12f);

        g.setColour (bannerCol);
        g.fillRect (labelRect);

        g.setColour (juce::Colour (0xff14171c));
        g.drawHorizontalLine (juce::roundToInt (labelRect.getY()), card.getX(), card.getRight());

        g.setColour (juce::Colour (0xff16191e));
        g.setFont (juce::FontOptions (12.5f * uiScale, juce::Font::bold));
        g.drawText (info.name, labelRect, juce::Justification::centred, false);
    }

    // Card outline
    if (isActive)
    {
        g.setColour (accent.brighter (0.25f));
        g.drawRoundedRectangle (card, corner, 2.2f * uiScale);
    }
    else
    {
        g.setColour (juce::Colour (0xff15181d));
        g.drawRoundedRectangle (card, corner, 1.4f * uiScale);
    }
}

PillToggleButton::PillToggleButton (const juce::String& name,
                                    bool dualSideLabels,
                                    juce::String leftLbl,
                                    juce::String rightLbl)
    : juce::Button (name),
      twoLabels (dualSideLabels),
      leftText (std::move (leftLbl)),
      rightText (std::move (rightLbl))
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PillToggleButton::paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool)
{
    const bool isOn = getToggleState();
    const auto bounds = getLocalBounds().toFloat();

    if (twoLabels)
    {
        const float pillW = 28.0f * uiScale;
        const float pillH = 13.0f * uiScale;
        const float pillX = bounds.getCentreX() - pillW * 0.5f;
        const float pillY = bounds.getCentreY() - pillH * 0.5f;
        const auto pill = juce::Rectangle<float> (pillX, pillY, pillW, pillH);

        g.setColour (isOn ? juce::Colour (0xffe8853b).withAlpha (0.85f) : juce::Colour (0xff2b3038));
        g.fillRoundedRectangle (pill, pillH * 0.5f);
        g.setColour (juce::Colour (0xff14171b));
        g.drawRoundedRectangle (pill, pillH * 0.5f, 1.0f);

        const float knobD = pillH - 4.0f * uiScale;
        const float knobX = isOn ? (pill.getRight() - knobD - 2.0f * uiScale) : (pill.getX() + 2.0f * uiScale);
        g.setColour (juce::Colours::white);
        g.fillEllipse (knobX, pill.getCentreY() - knobD * 0.5f, knobD, knobD);

        g.setFont (juce::FontOptions (9.0f * uiScale, juce::Font::bold));
        g.setColour (! isOn ? juce::Colours::white : juce::Colour (0xff8c949e));
        g.drawText (leftText, juce::Rectangle<float> (bounds.getX(), bounds.getY(), pillX - bounds.getX() - 3.0f, bounds.getHeight()),
                    juce::Justification::centredRight, false);

        g.setColour (isOn ? juce::Colour (0xffffa252) : juce::Colour (0xff8c949e));
        g.drawText (rightText, juce::Rectangle<float> (pill.getRight() + 3.0f, bounds.getY(), bounds.getRight() - pill.getRight() - 3.0f, bounds.getHeight()),
                    juce::Justification::centredLeft, false);
    }
    else
    {
        const float h = bounds.getHeight() - 2.0f;
        const auto pill = bounds.reduced (1.0f);
        juce::Colour bg = isOn ? accentColour.withAlpha (0.85f) : juce::Colour (0xff2c3138);
        if (shouldDrawButtonAsHighlighted)
            bg = bg.brighter (0.10f);

        g.setColour (bg);
        g.fillRoundedRectangle (pill, h * 0.5f);
        g.setColour (juce::Colour (0xff13161a));
        g.drawRoundedRectangle (pill, h * 0.5f, 1.2f);

        const float knobD = h - 4.0f * uiScale;
        const float knobX = isOn ? (pill.getRight() - knobD - 2.0f * uiScale) : (pill.getX() + 2.0f * uiScale);
        g.setColour (juce::Colours::white);
        g.fillEllipse (knobX, pill.getCentreY() - knobD * 0.5f, knobD, knobD);
    }
}

InfoOverlay::InfoOverlay()
{
    closeButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a404a));
    closeButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    closeButton.onClick = [this] {
        if (onClose)
            onClose();
    };
    addAndMakeVisible (closeButton);
}

void InfoOverlay::paint (juce::Graphics& g)
{
    g.setColour (juce::Colours::black.withAlpha (0.68f));
    g.fillRect (getLocalBounds());

    g.setColour (juce::Colour (0xff232830));
    g.fillRoundedRectangle (cardBounds, 10.0f);
    g.setColour (juce::Colour (0xffe8853b));
    g.drawRoundedRectangle (cardBounds, 10.0f, 1.6f);

    auto inner = cardBounds.reduced (16.0f);
    g.setColour (juce::Colour (0xffe8853b));
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Seasoner", inner.removeFromTop (32.0f), juce::Justification::centred, false);

    g.setColour (juce::Colour (0xffe2e7ed));
    g.setFont (juce::FontOptions (15.0f));
    g.drawText ("Created by stillo", inner.removeFromTop (28.0f), juce::Justification::centred, false);

    g.setColour (juce::Colour (0xff9aa3ad));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Version 1.0.0", inner.removeFromTop (24.0f), juce::Justification::centred, false);
}

void InfoOverlay::resized()
{
    const float w = std::min (250.0f, static_cast<float> (getWidth()) * 0.72f);
    const float h = 152.0f;
    cardBounds = juce::Rectangle<float> ((static_cast<float> (getWidth()) - w) * 0.5f,
                                         (static_cast<float> (getHeight()) - h) * 0.5f,
                                         w, h);
    closeButton.setBounds (juce::roundToInt (cardBounds.getCentreX() - 36.0f),
                           juce::roundToInt (cardBounds.getBottom() - 38.0f),
                           72, 26);
}

void InfoOverlay::mouseUp (const juce::MouseEvent& e)
{
    if (! cardBounds.contains (e.position) && onClose)
        onClose();
}

SeasonerAudioProcessorEditor::SeasonerAudioProcessorEditor (SeasonerAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    artwork.reloadCustomImages();

    titleLabel.setText ("Seasoner", juce::dontSendNotification);
    titleLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe8853b));
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);

    auto styleHeaderBtn = [] (juce::TextButton& b) {
        b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4c525c));
        b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff5c636e));
        b.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        b.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    };

    styleHeaderBtn (prevPresetBtn);
    styleHeaderBtn (presetNameBtn);
    styleHeaderBtn (nextPresetBtn);
    styleHeaderBtn (infoBtn);

    prevPresetBtn.onClick = [this] {
        audioProcessor.getPresetManager().loadRelativePreset (-1);
        refreshPresetLabel();
    };
    nextPresetBtn.onClick = [this] {
        audioProcessor.getPresetManager().loadRelativePreset (1);
        refreshPresetLabel();
    };
    presetNameBtn.onClick = [this] { showPresetMenu(); };

    infoBtn.onClick = [this] {
        if (infoOverlay == nullptr)
        {
            infoOverlay = std::make_unique<InfoOverlay>();
            infoOverlay->onClose = [this] {
                removeChildComponent (infoOverlay.get());
                infoOverlay.reset();
            };
            addAndMakeVisible (infoOverlay.get());
            infoOverlay->setBounds (getLocalBounds());
        }
    };

    addAndMakeVisible (prevPresetBtn);
    addAndMakeVisible (presetNameBtn);
    addAndMakeVisible (nextPresetBtn);
    addAndMakeVisible (infoBtn);
    refreshPresetLabel();

    for (int i = 0; i < 4; ++i)
    {
        seasonButtons[static_cast<size_t> (i)] = std::make_unique<SeasonCardButton> (i, artwork);
        auto* btn = seasonButtons[static_cast<size_t> (i)].get();
        btn->onClick = [this, i] { selectSeason (i); };
        addAndMakeVisible (btn);
    }

    freqRangeBar.onRangeChanged = [this] (float lowHz, float highHz, bool isStart, bool isEnd) {
        auto& apvts = audioProcessor.getAPVTS();
        auto* lowP = apvts.getParameter (SeasonerAudioProcessor::kParamLowHz[static_cast<size_t> (currentSeason)]);
        auto* highP = apvts.getParameter (SeasonerAudioProcessor::kParamHighHz[static_cast<size_t> (currentSeason)]);

        if (isStart)
        {
            if (lowP != nullptr) lowP->beginChangeGesture();
            if (highP != nullptr) highP->beginChangeGesture();
        }
        if (lowP != nullptr)
            lowP->setValueNotifyingHost (lowP->convertTo0to1 (lowHz));
        if (highP != nullptr)
            highP->setValueNotifyingHost (highP->convertTo0to1 (highHz));
        if (isEnd)
        {
            if (lowP != nullptr) lowP->endChangeGesture();
            if (highP != nullptr) highP->endChangeGesture();
        }
    };

    freqRangeBar.onDoubleClickReset = [this] {
        auto& apvts = audioProcessor.getAPVTS();
        const auto& info = seasoner::kSeasons[static_cast<size_t> (currentSeason)];
        if (auto* lowP = apvts.getParameter (SeasonerAudioProcessor::kParamLowHz[static_cast<size_t> (currentSeason)]))
        {
            lowP->beginChangeGesture();
            lowP->setValueNotifyingHost (lowP->convertTo0to1 (info.defaultLowHz));
            lowP->endChangeGesture();
        }
        if (auto* highP = apvts.getParameter (SeasonerAudioProcessor::kParamHighHz[static_cast<size_t> (currentSeason)]))
        {
            highP->beginChangeGesture();
            highP->setValueNotifyingHost (highP->convertTo0to1 (info.defaultHighHz));
            highP->endChangeGesture();
        }
    };
    addAndMakeVisible (freqRangeBar);

    configureKnob (filterSlider,   filterLabel,   "FILTER",   SeasonerKnobLookAndFeel::IconType::Filter);
    configureKnob (boostSlider,    boostLabel,    "BOOST",    SeasonerKnobLookAndFeel::IconType::Boost);
    configureKnob (sparkleSlider,  sparkleLabel,  "SPARKLE",  SeasonerKnobLookAndFeel::IconType::Sparkle);
    configureKnob (saturateSlider, saturateLabel, "SATURATE", SeasonerKnobLookAndFeel::IconType::Saturate);
    configureKnob (gainSlider,     gainLabel,     "GAIN",     SeasonerKnobLookAndFeel::IconType::Gain, true);

    satModeToggle = std::make_unique<PillToggleButton> ("SatMode", true, "SOFT", "TUBE");
    satModeToggle->onClick = [this] {
        if (auto* param = audioProcessor.getAPVTS().getParameter (SeasonerAudioProcessor::kParamSatMode))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (satModeToggle->getToggleState() ? 1.0f : 0.0f);
            param->endChangeGesture();
        }
    };
    addAndMakeVisible (satModeToggle.get());

    autoGainToggle = std::make_unique<PillToggleButton> ("AutoGain", false);
    addAndMakeVisible (autoGainToggle.get());

    autoGainLabel.setText ("AUTO GAIN", juce::dontSendNotification);
    autoGainLabel.setColour (juce::Label::textColourId, juce::Colour (0xffd5dae0));
    autoGainLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (autoGainLabel);

    auto& apvts = audioProcessor.getAPVTS();
    filterAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, SeasonerAudioProcessor::kParamFilter, filterSlider);
    boostAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, SeasonerAudioProcessor::kParamBoost, boostSlider);
    sparkleAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, SeasonerAudioProcessor::kParamSparkle, sparkleSlider);
    saturateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, SeasonerAudioProcessor::kParamSaturation, saturateSlider);
    gainAttachment     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, SeasonerAudioProcessor::kParamOutputGain, gainSlider);
    autoGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, SeasonerAudioProcessor::kParamAutoGain, *autoGainToggle);

    apvts.addParameterListener (SeasonerAudioProcessor::kParamSeason, this);
    apvts.addParameterListener (SeasonerAudioProcessor::kParamSatMode, this);
    apvts.addParameterListener (SeasonerAudioProcessor::kParamAutoGain, this);
    for (size_t i = 0; i < 4; ++i)
    {
        apvts.addParameterListener (SeasonerAudioProcessor::kParamLowHz[i], this);
        apvts.addParameterListener (SeasonerAudioProcessor::kParamHighHz[i], this);
    }

    const int satModeVal = juce::roundToInt (apvts.getRawParameterValue (SeasonerAudioProcessor::kParamSatMode)->load());
    satModeToggle->setToggleState (satModeVal != 0, juce::dontSendNotification);

    const int initialSeason = juce::jlimit (0, 3, juce::roundToInt (apvts.getRawParameterValue (SeasonerAudioProcessor::kParamSeason)->load()));
    updateSeasonVisuals (initialSeason);
    updateAutoGainState();

    resizeConstrainer.setSizeLimits (320, 514, 760, 1220);
    resizeConstrainer.setFixedAspectRatio (static_cast<double> (kBaseWidth) / static_cast<double> (kBaseHeight));
    resizerCorner = std::make_unique<juce::ResizableCornerComponent> (this, &resizeConstrainer);
    addAndMakeVisible (resizerCorner.get());

    setResizable (true, true);
    setConstrainer (&resizeConstrainer);
    setSize (kBaseWidth, kBaseHeight);
}

SeasonerAudioProcessorEditor::~SeasonerAudioProcessorEditor()
{
    auto& apvts = audioProcessor.getAPVTS();
    apvts.removeParameterListener (SeasonerAudioProcessor::kParamSeason, this);
    apvts.removeParameterListener (SeasonerAudioProcessor::kParamSatMode, this);
    apvts.removeParameterListener (SeasonerAudioProcessor::kParamAutoGain, this);
    for (size_t i = 0; i < 4; ++i)
    {
        apvts.removeParameterListener (SeasonerAudioProcessor::kParamLowHz[i], this);
        apvts.removeParameterListener (SeasonerAudioProcessor::kParamHighHz[i], this);
    }

    filterSlider.setLookAndFeel (nullptr);
    boostSlider.setLookAndFeel (nullptr);
    sparkleSlider.setLookAndFeel (nullptr);
    saturateSlider.setLookAndFeel (nullptr);
    gainSlider.setLookAndFeel (nullptr);
}

void SeasonerAudioProcessorEditor::configureKnob (juce::Slider& slider,
                                                  juce::Label& label,
                                                  const juce::String& text,
                                                  SeasonerKnobLookAndFeel::IconType iconType,
                                                  bool isBipolarGain)
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setDoubleClickReturnValue (true, 0.0);
    slider.getProperties().set ("iconType", static_cast<int> (iconType));
    slider.setLookAndFeel (&lookAndFeel);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f,
                                true);
    juce::ignoreUnused (isBipolarGain);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, juce::Colour (0xffd8dde4));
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
    auto safeThis = juce::Component::SafePointer<SeasonerAudioProcessorEditor> (this);

    if (parameterID == SeasonerAudioProcessor::kParamSeason)
    {
        const int idx = juce::jlimit (0, 3, juce::roundToInt (newValue));
        juce::MessageManager::callAsync ([safeThis, idx] {
            if (safeThis != nullptr)
                safeThis->updateSeasonVisuals (idx);
        });
    }
    else if (parameterID == SeasonerAudioProcessor::kParamSatMode)
    {
        const bool isTube = newValue >= 0.5f;
        juce::MessageManager::callAsync ([safeThis, isTube] {
            if (safeThis != nullptr && safeThis->satModeToggle != nullptr)
                safeThis->satModeToggle->setToggleState (isTube, juce::dontSendNotification);
        });
    }
    else if (parameterID == SeasonerAudioProcessor::kParamAutoGain)
    {
        juce::MessageManager::callAsync ([safeThis] {
            if (safeThis != nullptr)
                safeThis->updateAutoGainState();
        });
    }
    else
    {
        juce::MessageManager::callAsync ([safeThis] {
            if (safeThis != nullptr)
                safeThis->updateSeasonVisuals (safeThis->currentSeason);
        });
    }
}

void SeasonerAudioProcessorEditor::updateSeasonVisuals (int activeSeasonIndex)
{
    currentSeason = juce::jlimit (0, 3, activeSeasonIndex);
    for (int i = 0; i < 4; ++i)
        if (seasonButtons[static_cast<size_t> (i)] != nullptr)
            seasonButtons[static_cast<size_t> (i)]->setToggleState (i == currentSeason, juce::dontSendNotification);

    const auto accent = juce::Colour (seasoner::kSeasons[static_cast<size_t> (currentSeason)].accentArgb);
    lookAndFeel.setAccentColour (accent);
    if (autoGainToggle != nullptr)
        autoGainToggle->setAccentColour (accent);

    auto& apvts = audioProcessor.getAPVTS();
    const float lowHz = apvts.getRawParameterValue (SeasonerAudioProcessor::kParamLowHz[static_cast<size_t> (currentSeason)])->load();
    const float highHz = apvts.getRawParameterValue (SeasonerAudioProcessor::kParamHighHz[static_cast<size_t> (currentSeason)])->load();
    freqRangeBar.setSeasonAndRange (currentSeason, lowHz, highHz);

    repaint();
}

void SeasonerAudioProcessorEditor::updateAutoGainState()
{
    const bool autoOn = audioProcessor.getAPVTS().getRawParameterValue (SeasonerAudioProcessor::kParamAutoGain)->load() >= 0.5f;
    gainSlider.setEnabled (! autoOn);
    gainLabel.setAlpha (autoOn ? 0.45f : 1.0f);
    repaint();
}

void SeasonerAudioProcessorEditor::refreshPresetLabel()
{
    presetNameBtn.setButtonText (audioProcessor.getPresetManager().getCurrentPresetName());

    auto& apvts = audioProcessor.getAPVTS();
    const int seasonVal = juce::jlimit (0, 3, juce::roundToInt (apvts.getRawParameterValue (SeasonerAudioProcessor::kParamSeason)->load()));
    const int satModeVal = juce::roundToInt (apvts.getRawParameterValue (SeasonerAudioProcessor::kParamSatMode)->load());
    if (satModeToggle != nullptr)
        satModeToggle->setToggleState (satModeVal != 0, juce::dontSendNotification);

    updateSeasonVisuals (seasonVal);
    updateAutoGainState();
}

void SeasonerAudioProcessorEditor::showPresetMenu()
{
    auto& pm = audioProcessor.getPresetManager();
    pm.refreshPresetList();

    juce::PopupMenu menu;
    menu.addItem (1, "Save Preset...");
    menu.addItem (2, "Load Preset...");
    menu.addItem (3, "Reset to Default");

    const auto& files = pm.getPresetFiles();
    if (! files.empty())
    {
        menu.addSeparator();
        for (size_t i = 0; i < files.size(); ++i)
        {
            const auto name = files[i].getFileNameWithoutExtension();
            const bool isCurrent = (name == pm.getCurrentPresetName());
            menu.addItem (100 + static_cast<int> (i), name, true, isCurrent);
        }
    }

    auto safeThis = juce::Component::SafePointer<SeasonerAudioProcessorEditor> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetNameBtn),
                        [safeThis] (int result) {
                            if (safeThis == nullptr || result == 0)
                                return;

                            if (result == 1)
                                safeThis->savePresetAsync();
                            else if (result == 2)
                                safeThis->loadPresetAsync();
                            else if (result == 3)
                            {
                                safeThis->audioProcessor.getPresetManager().resetToDefault();
                                safeThis->refreshPresetLabel();
                            }
                            else if (result >= 100)
                            {
                                const size_t idx = static_cast<size_t> (result - 100);
                                const auto& list = safeThis->audioProcessor.getPresetManager().getPresetFiles();
                                if (idx < list.size())
                                {
                                    safeThis->audioProcessor.getPresetManager().loadPresetFromFile (list[idx]);
                                    safeThis->refreshPresetLabel();
                                }
                            }
                        });
}

void SeasonerAudioProcessorEditor::savePresetAsync()
{
    auto dir = audioProcessor.getPresetManager().getPresetsDirectory();
    fileChooser = std::make_unique<juce::FileChooser> ("Save Seasoner Preset", dir, "*.seasoner");

    auto safeThis = juce::Component::SafePointer<SeasonerAudioProcessorEditor> (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& fc) {
                                  if (safeThis == nullptr)
                                      return;
                                  const auto f = fc.getResult();
                                  if (f != juce::File {})
                                  {
                                      safeThis->audioProcessor.getPresetManager().savePresetToFile (f);
                                      safeThis->refreshPresetLabel();
                                  }
                              });
}

void SeasonerAudioProcessorEditor::loadPresetAsync()
{
    auto dir = audioProcessor.getPresetManager().getPresetsDirectory();
    fileChooser = std::make_unique<juce::FileChooser> ("Load Seasoner Preset", dir, "*.seasoner;*.xml");

    auto safeThis = juce::Component::SafePointer<SeasonerAudioProcessorEditor> (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& fc) {
                                  if (safeThis == nullptr)
                                      return;
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile())
                                  {
                                      safeThis->audioProcessor.getPresetManager().loadPresetFromFile (f);
                                      safeThis->refreshPresetLabel();
                                  }
                              });
}

void SeasonerAudioProcessorEditor::paint (juce::Graphics& g)
{
    const float w = static_cast<float> (getWidth());
    const float h = static_cast<float> (getHeight());
    const float scale = w / static_cast<float> (kBaseWidth);

    // Main dark slate background
    g.fillAll (juce::Colour (0xff262b33));

    // Top header strip
    const float headerH = 44.0f * scale;
    g.setColour (juce::Colour (0xff21252c));
    g.fillRect (0.0f, 0.0f, w, headerH);

    // Subtle divider below season cards and around FREQ RANGE band
    const float cardsBottom = 314.0f * scale;
    const float freqBottom = 388.0f * scale;
    const float bottomBarY = h - 54.0f * scale;

    g.setColour (juce::Colour (0xff21252c));
    g.fillRect (0.0f, cardsBottom, w, freqBottom - cardsBottom);
    g.fillRect (0.0f, bottomBarY, w, h - bottomBarY);

    g.setColour (juce::Colour (0xff15181d));
    g.drawHorizontalLine (juce::roundToInt (headerH), 0.0f, w);
    g.drawHorizontalLine (juce::roundToInt (cardsBottom), 0.0f, w);
    g.drawHorizontalLine (juce::roundToInt (freqBottom), 0.0f, w);
    g.drawHorizontalLine (juce::roundToInt (bottomBarY), 0.0f, w);
}

void SeasonerAudioProcessorEditor::resized()
{
    if (seasonButtons[0] == nullptr || seasonButtons[1] == nullptr
        || seasonButtons[2] == nullptr || seasonButtons[3] == nullptr)
        return;

    const float w = static_cast<float> (getWidth());
    const float h = static_cast<float> (getHeight());
    const float s = w / static_cast<float> (kBaseWidth);

    lookAndFeel.setUiScale (s);
    if (satModeToggle != nullptr) satModeToggle->setUiScale (s);
    if (autoGainToggle != nullptr) autoGainToggle->setUiScale (s);
    for (auto& btn : seasonButtons)
        btn->setUiScale (s);

    // Header
    const int headerH = juce::roundToInt (44.0f * s);
    titleLabel.setFont (juce::FontOptions (23.0f * s, juce::Font::bold));
    titleLabel.setBounds (juce::roundToInt (14.0f * s), 0, juce::roundToInt (136.0f * s), headerH);

    const int btnH = juce::roundToInt (22.0f * s);
    const int btnY = (headerH - btnH) / 2;
    const int infoW = juce::roundToInt (38.0f * s);
    const int arrowW = juce::roundToInt (22.0f * s);
    const int presetW = juce::roundToInt (108.0f * s);
    const int rightPad = juce::roundToInt (12.0f * s);

    int rx = getWidth() - rightPad - infoW;
    infoBtn.setBounds (rx, btnY, infoW, btnH);
    rx -= juce::roundToInt (8.0f * s) + arrowW;
    nextPresetBtn.setBounds (rx, btnY, arrowW, btnH);
    rx -= presetW;
    presetNameBtn.setBounds (rx, btnY, presetW, btnH);
    rx -= arrowW;
    prevPresetBtn.setBounds (rx, btnY, arrowW, btnH);

    // 2x2 Season Grid:
    // Top-Left: Winter (0), Top-Right: Autumn (1)
    // Bottom-Left: Spring (2), Bottom-Right: Summer (3)
    const int gridX = juce::roundToInt (12.0f * s);
    const int gridY = headerH + juce::roundToInt (10.0f * s);
    const int gridGap = juce::roundToInt (8.0f * s);
    const int cardW = (getWidth() - 2 * gridX - gridGap) / 2;
    const int cardH = juce::roundToInt (120.0f * s);

    seasonButtons[0]->setBounds (gridX,                  gridY,                  cardW, cardH); // Winter
    seasonButtons[1]->setBounds (gridX + cardW + gridGap, gridY,                  cardW, cardH); // Autumn
    seasonButtons[2]->setBounds (gridX,                  gridY + cardH + gridGap, cardW, cardH); // Spring
    seasonButtons[3]->setBounds (gridX + cardW + gridGap, gridY + cardH + gridGap, cardW, cardH); // Summer

    // FREQ RANGE bar
    const int freqY = juce::roundToInt (320.0f * s);
    const int freqH = juce::roundToInt (60.0f * s);
    freqRangeBar.setBounds (juce::roundToInt (14.0f * s), freqY, getWidth() - juce::roundToInt (28.0f * s), freqH);

    // 4 Knobs row: FILTER, BOOST, SPARKLE, SATURATE
    const int knobSize = juce::roundToInt (66.0f * s);
    const int knobY = juce::roundToInt (412.0f * s);
    const int labelY = knobY + knobSize + juce::roundToInt (4.0f * s);
    const int labelH = juce::roundToInt (18.0f * s);
    const int colMargin = juce::roundToInt (16.0f * s);
    const int colW = (getWidth() - 2 * colMargin) / 4;

    auto placeKnob = [&] (int col, juce::Slider& sl, juce::Label& lb) {
        const int cx = colMargin + col * colW + colW / 2;
        sl.setBounds (cx - knobSize / 2, knobY, knobSize, knobSize);
        lb.setFont (juce::FontOptions (11.0f * s, juce::Font::bold));
        lb.setBounds (cx - colW / 2, labelY, colW, labelH);
    };

    placeKnob (0, filterSlider,   filterLabel);
    placeKnob (1, boostSlider,    boostLabel);
    placeKnob (2, sparkleSlider,  sparkleLabel);
    placeKnob (3, saturateSlider, saturateLabel);

    if (satModeToggle != nullptr)
    {
        const int satCx = colMargin + 3 * colW + colW / 2;
        const int togW = juce::roundToInt (86.0f * s);
        const int togH = juce::roundToInt (18.0f * s);
        satModeToggle->setBounds (satCx - togW / 2, labelY + labelH + juce::roundToInt (4.0f * s), togW, togH);
    }

    // Bottom Gain & Auto Gain bar + Resize corner
    const int barH = juce::roundToInt (54.0f * s);
    const int barY = getHeight() - barH;
    const int gainSize = juce::roundToInt (36.0f * s);
    const int gainX = juce::roundToInt (16.0f * s);
    const int gainY = barY + (barH - gainSize) / 2;

    gainSlider.setBounds (gainX, gainY, gainSize, gainSize);
    gainLabel.setFont (juce::FontOptions (11.5f * s, juce::Font::bold));
    gainLabel.setBounds (gainX + gainSize + juce::roundToInt (6.0f * s),
                         barY,
                         juce::roundToInt (42.0f * s),
                         barH);

    if (autoGainToggle != nullptr)
    {
        const int agX = gainX + gainSize + juce::roundToInt (54.0f * s);
        const int agW = juce::roundToInt (38.0f * s);
        const int agH = juce::roundToInt (20.0f * s);
        autoGainToggle->setBounds (agX, barY + (barH - agH) / 2, agW, agH);

        autoGainLabel.setFont (juce::FontOptions (11.5f * s, juce::Font::bold));
        autoGainLabel.setBounds (agX + agW + juce::roundToInt (8.0f * s),
                                 barY,
                                 juce::roundToInt (90.0f * s),
                                 barH);
    }

    if (resizerCorner != nullptr)
    {
        const int grip = juce::roundToInt (16.0f * s);
        resizerCorner->setBounds (getWidth() - grip - 2, getHeight() - grip - 2, grip, grip);
    }

    if (infoOverlay != nullptr)
        infoOverlay->setBounds (getLocalBounds());
}
