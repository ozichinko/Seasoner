#pragma once

#include "dsp/SeasonConfig.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>
#include <functional>

namespace seasoner
{

/**
 * Interactive "FREQ RANGE" bar with two draggable bracket handles ([ and ]).
 *
 * - Displays seasonal gradient colors matching the Seasoner design.
 * - Shows live Hz values while dragging.
 * - Double-clicking resets the active season's low & high bounds to defaults.
 */
class FreqRangeBar final : public juce::Component
{
public:
    std::function<void (float lowHz, float highHz, bool isGestureStart, bool isGestureEnd)> onRangeChanged;
    std::function<void()> onDoubleClickReset;

    void setSeasonAndRange (int seasonIndex, float lowHz, float highHz)
    {
        season = juce::jlimit (0, 3, seasonIndex);
        const auto& info = kSeasons[static_cast<size_t> (season)];
        currentLowHz = juce::jlimit (info.lowMinHz, info.lowMaxHz, lowHz);
        currentHighHz = juce::jlimit (info.highMinHz, info.highMaxHz, highHz);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float trackH = std::max (18.0f, bounds.getHeight() * 0.50f);
        const float trackY = bounds.getBottom() - trackH - 4.0f;
        const auto trackRect = juce::Rectangle<float> (bounds.getX() + 4.0f, trackY, bounds.getWidth() - 8.0f, trackH);

        // Title "FREQ RANGE"
        g.setColour (juce::Colour (0xffd5dae0));
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText ("FREQ RANGE",
                    juce::Rectangle<float> (bounds.getX(), bounds.getY(), bounds.getWidth(), trackY - bounds.getY() - 2.0f),
                    juce::Justification::centred, false);

        // Seasonal horizontal color gradient matching the concept art
        juce::ColourGradient grad = makeSeasonGradient (season, trackRect);
        {
            juce::Graphics::ScopedSaveState clipState (g);
            juce::Path clipPath;
            clipPath.addRoundedRectangle (trackRect, 4.0f);
            g.reduceClipRegion (clipPath);

            g.setGradientFill (grad);
            g.fillRect (trackRect);

            const float lowX = lowHzToX (trackRect, currentLowHz);
            const float highX = highHzToX (trackRect, currentHighHz);

            // Subtle dark shading outside the selected [low .. high] bracket range
            g.setColour (juce::Colours::black.withAlpha (0.38f));
            g.fillRect (trackRect.getX(), trackRect.getY(), lowX - trackRect.getX(), trackRect.getHeight());
            g.fillRect (highX, trackRect.getY(), trackRect.getRight() - highX, trackRect.getHeight());
        }

        // Outer track border
        g.setColour (juce::Colour (0xff1a1d21));
        g.drawRoundedRectangle (trackRect, 4.0f, 1.6f);

        const float lowX = lowHzToX (trackRect, currentLowHz);
        const float highX = highHzToX (trackRect, currentHighHz);

        drawBracketHandle (g, lowX, trackRect, true, dragTarget == DragTarget::Low || hoverTarget == DragTarget::Low);
        drawBracketHandle (g, highX, trackRect, false, dragTarget == DragTarget::High || hoverTarget == DragTarget::High);

        // Show live Hz values while dragging
        if (dragTarget != DragTarget::None)
        {
            const float targetX = (dragTarget == DragTarget::Low) ? lowX : highX;
            const float valHz = (dragTarget == DragTarget::Low) ? currentLowHz : currentHighHz;
            const juce::String text = juce::String (juce::roundToInt (valHz)) + " Hz";

            const float pillW = 62.0f;
            const float pillH = 18.0f;
            const float pillX = juce::jlimit (bounds.getX(), bounds.getRight() - pillW, targetX - pillW * 0.5f);
            const float pillY = bounds.getY();

            g.setColour (juce::Colour (0xff171a1f).withAlpha (0.94f));
            g.fillRoundedRectangle (pillX, pillY, pillW, pillH, 4.0f);
            g.setColour (juce::Colour (kSeasons[static_cast<size_t> (season)].accentArgb));
            g.drawRoundedRectangle (pillX, pillY, pillW, pillH, 4.0f, 1.0f);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (text, juce::Rectangle<float> (pillX, pillY, pillW, pillH), juce::Justification::centred, false);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto target = hitTestHandle (e.position);
        if (target != hoverTarget)
        {
            hoverTarget = target;
            setMouseCursor (hoverTarget != DragTarget::None
                                ? juce::MouseCursor::LeftRightResizeCursor
                                : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (dragTarget == DragTarget::None && hoverTarget != DragTarget::None)
        {
            hoverTarget = DragTarget::None;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown())
        {
            dragTarget = hitTestHandle (e.position);
            if (dragTarget == DragTarget::None)
            {
                const auto track = getTrackRect();
                const float lowX = lowHzToX (track, currentLowHz);
                const float highX = highHzToX (track, currentHighHz);
                dragTarget = (std::abs (e.position.x - lowX) <= std::abs (e.position.x - highX))
                                 ? DragTarget::Low
                                 : DragTarget::High;
            }

            if (onRangeChanged)
                onRangeChanged (currentLowHz, currentHighHz, true, false);
            updateFromMouseX (e.position.x);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragTarget != DragTarget::None)
            updateFromMouseX (e.position.x);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragTarget != DragTarget::None)
        {
            if (onRangeChanged)
                onRangeChanged (currentLowHz, currentHighHz, false, true);
            dragTarget = DragTarget::None;
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        dragTarget = DragTarget::None;
        if (onDoubleClickReset)
            onDoubleClickReset();
    }

private:
    enum class DragTarget { None, Low, High };

    static constexpr float kLowNormMin  = 0.14f;
    static constexpr float kLowNormMax  = 0.44f;
    static constexpr float kHighNormMin = 0.56f;
    static constexpr float kHighNormMax = 0.88f;

    juce::Rectangle<float> getTrackRect() const noexcept
    {
        const auto bounds = getLocalBounds().toFloat();
        const float trackH = std::max (18.0f, bounds.getHeight() * 0.50f);
        const float trackY = bounds.getBottom() - trackH - 4.0f;
        return { bounds.getX() + 4.0f, trackY, bounds.getWidth() - 8.0f, trackH };
    }

    float lowHzToX (const juce::Rectangle<float>& track, float hz) const noexcept
    {
        const auto& info = kSeasons[static_cast<size_t> (season)];
        const float t = juce::jlimit (0.0f, 1.0f, (hz - info.lowMinHz) / (info.lowMaxHz - info.lowMinHz));
        const float norm = kLowNormMin + t * (kLowNormMax - kLowNormMin);
        return track.getX() + norm * track.getWidth();
    }

    float highHzToX (const juce::Rectangle<float>& track, float hz) const noexcept
    {
        const auto& info = kSeasons[static_cast<size_t> (season)];
        const float t = juce::jlimit (0.0f, 1.0f, (hz - info.highMinHz) / (info.highMaxHz - info.highMinHz));
        const float norm = kHighNormMin + t * (kHighNormMax - kHighNormMin);
        return track.getX() + norm * track.getWidth();
    }

    DragTarget hitTestHandle (juce::Point<float> p) const noexcept
    {
        const auto track = getTrackRect();
        const float lowX = lowHzToX (track, currentLowHz);
        const float highX = highHzToX (track, currentHighHz);
        const float dLow = std::abs (p.x - lowX);
        const float dHigh = std::abs (p.x - highX);
        if (dLow < 16.0f && dLow <= dHigh)
            return DragTarget::Low;
        if (dHigh < 16.0f)
            return DragTarget::High;
        return DragTarget::None;
    }

    void updateFromMouseX (float mouseX)
    {
        const auto track = getTrackRect();
        const auto& info = kSeasons[static_cast<size_t> (season)];
        const float norm = (mouseX - track.getX()) / std::max (1.0f, track.getWidth());

        if (dragTarget == DragTarget::Low)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (norm - kLowNormMin) / (kLowNormMax - kLowNormMin));
            currentLowHz = std::round (info.lowMinHz + t * (info.lowMaxHz - info.lowMinHz));
        }
        else if (dragTarget == DragTarget::High)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (norm - kHighNormMin) / (kHighNormMax - kHighNormMin));
            currentHighHz = std::round (info.highMinHz + t * (info.highMaxHz - info.highMinHz));
        }

        if (onRangeChanged)
            onRangeChanged (currentLowHz, currentHighHz, false, false);
        repaint();
    }

    static juce::ColourGradient makeSeasonGradient (int s, const juce::Rectangle<float>& r)
    {
        juce::ColourGradient grad (juce::Colours::black, r.getX(), r.getY(),
                                   juce::Colours::white, r.getRight(), r.getY(), false);
        switch (s)
        {
            case 0: // Winter: black -> blue -> orange
                grad = juce::ColourGradient (juce::Colour (0xff090b0f), r.getX(), r.getY(),
                                             juce::Colour (0xffd66f2b), r.getRight(), r.getY(), false);
                grad.addColour (0.22, juce::Colour (0xff2779cb));
                grad.addColour (0.65, juce::Colour (0xff4ba7f2));
                break;
            case 1: // Autumn: blue -> orange -> green
                grad = juce::ColourGradient (juce::Colour (0xff4995df), r.getX(), r.getY(),
                                             juce::Colour (0xff4eb05b), r.getRight(), r.getY(), false);
                grad.addColour (0.48, juce::Colour (0xffe87729));
                break;
            case 2: // Spring: orange -> green -> gold
                grad = juce::ColourGradient (juce::Colour (0xffd86e28), r.getX(), r.getY(),
                                             juce::Colour (0xffeccf48), r.getRight(), r.getY(), false);
                grad.addColour (0.48, juce::Colour (0xff52bd62));
                break;
            case 3: // Summer: green -> yellow -> white
            default:
                grad = juce::ColourGradient (juce::Colour (0xff4db35c), r.getX(), r.getY(),
                                             juce::Colour (0xfffafafa), r.getRight(), r.getY(), false);
                grad.addColour (0.52, juce::Colour (0xfff4be2e));
                break;
        }
        return grad;
    }

    static void drawBracketHandle (juce::Graphics& g,
                                   float xCenter,
                                   const juce::Rectangle<float>& track,
                                   bool isLeftBracket,
                                   bool isHighlighted)
    {
        const float top = track.getY() - 3.5f;
        const float bot = track.getBottom() + 3.5f;
        const float arm = 6.5f;
        const float thickness = 4.2f;
        const float dir = isLeftBracket ? 1.0f : -1.0f;

        juce::Path p;
        p.startNewSubPath (xCenter + dir * arm, top);
        p.lineTo (xCenter, top);
        p.lineTo (xCenter, bot);
        p.lineTo (xCenter + dir * arm, bot);

        // Dark outline for contrast
        g.setColour (juce::Colour (0xff15181c));
        g.strokePath (p, juce::PathStrokeType (thickness + 2.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));

        // Metallic silver bracket fill
        g.setColour (isHighlighted ? juce::Colours::white : juce::Colour (0xffcfd5dc));
        g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    }

    int season = 0;
    float currentLowHz = 20.0f;
    float currentHighHz = 250.0f;
    DragTarget dragTarget = DragTarget::None;
    DragTarget hoverTarget = DragTarget::None;
};

} // namespace seasoner
