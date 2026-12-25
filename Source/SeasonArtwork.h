#pragma once

#include "dsp/SeasonConfig.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>

namespace seasoner
{

/**
 * Loads custom user images from Documents/Seasoner/Assets/<season>.(png|jpg|jpeg)
 * when present, and falls back to crisp vector-drawn seasonal scenes matching the
 * Seasoner concept layout so every season has a clean illustration out of the box.
 */
class SeasonArtwork
{
public:
    void reloadCustomImages()
    {
        const auto assetsDir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                   .getChildFile ("Seasoner")
                                   .getChildFile ("Assets");

        static constexpr std::array<const char*, 4> names {{ "winter", "autumn", "spring", "summer" }};
        static constexpr std::array<const char*, 3> exts  {{ ".png", ".jpg", ".jpeg" }};

        for (size_t i = 0; i < 4; ++i)
        {
            customImages[i] = {};
            for (const auto* ext : exts)
            {
                const auto f = assetsDir.getChildFile (juce::String (names[i]) + ext);
                if (f.existsAsFile())
                {
                    auto img = juce::ImageFileFormat::loadFrom (f);
                    if (img.isValid())
                    {
                        customImages[i] = img;
                        break;
                    }
                }
            }
        }
    }

    void drawSeasonScene (juce::Graphics& g, int seasonIndex, juce::Rectangle<float> area) const
    {
        const size_t idx = static_cast<size_t> (juce::jlimit (0, 3, seasonIndex));
        if (customImages[idx].isValid())
        {
            g.drawImageWithin (customImages[idx],
                               juce::roundToInt (area.getX()),
                               juce::roundToInt (area.getY()),
                               juce::roundToInt (area.getWidth()),
                               juce::roundToInt (area.getHeight()),
                               juce::RectanglePlacement::fillDestination);
            return;
        }

        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (area.toNearestInt());

        switch (seasonIndex)
        {
            case 0: drawWinter (g, area); break;
            case 1: drawAutumn (g, area); break;
            case 2: drawSpring (g, area); break;
            case 3: drawSummer (g, area); break;
            default: break;
        }
    }

private:
    static void drawWinter (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcde4f7), x, y,
                                                 juce::Colour (0xffeef6fc), x, y + h, false));
        g.fillRect (r);

        // Snow ground
        g.setColour (juce::Colour (0xfff8fbff));
        g.fillEllipse (x - w * 0.1f, y + h * 0.68f, w * 1.2f, h * 0.5f);
        g.setColour (juce::Colour (0xff8da9c4));
        g.drawHorizontalLine (juce::roundToInt (y + h * 0.78f), x, x + w);

        // Cozy cabin on the right
        const float cx = x + w * 0.56f;
        const float cy = y + h * 0.42f;
        const float cw = w * 0.30f;
        const float ch = h * 0.35f;

        g.setColour (juce::Colour (0xff8a5a3b));
        g.fillRect (cx, cy + ch * 0.30f, cw, ch * 0.70f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawRect (cx, cy + ch * 0.30f, cw, ch * 0.70f, 1.5f);

        // Cabin roof with snow
        juce::Path roof;
        roof.startNewSubPath (cx - cw * 0.12f, cy + ch * 0.34f);
        roof.lineTo (cx + cw * 0.5f, cy - ch * 0.05f);
        roof.lineTo (cx + cw * 1.12f, cy + ch * 0.34f);
        roof.closeSubPath();
        g.setColour (juce::Colour (0xfff4f8fc));
        g.fillPath (roof);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.strokePath (roof, juce::PathStrokeType (1.5f));

        // Glowing cabin window
        g.setColour (juce::Colour (0xffffd36b));
        g.fillRect (cx + cw * 0.55f, cy + ch * 0.52f, cw * 0.26f, ch * 0.26f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawRect (cx + cw * 0.55f, cy + ch * 0.52f, cw * 0.26f, ch * 0.26f, 1.2f);

        // Snowman on the left
        const float sx = x + w * 0.29f;
        const float r1 = h * 0.16f;
        const float r2 = h * 0.12f;
        const float r3 = h * 0.09f;

        auto drawSnowball = [&] (float cxp, float cyp, float rad) {
            g.setColour (juce::Colours::white);
            g.fillEllipse (cxp - rad, cyp - rad, rad * 2.0f, rad * 2.0f);
            g.setColour (juce::Colour (0xff2b2b2b));
            g.drawEllipse (cxp - rad, cyp - rad, rad * 2.0f, rad * 2.0f, 1.5f);
        };

        drawSnowball (sx, y + h * 0.70f, r1);
        drawSnowball (sx, y + h * 0.49f, r2);
        drawSnowball (sx, y + h * 0.32f, r3);

        // Scarf + Top Hat
        g.setColour (juce::Colour (0xff3c8cd4));
        g.fillRoundedRectangle (sx - r2 * 0.8f, y + h * 0.39f, r2 * 1.6f, h * 0.06f, 2.0f);
        g.setColour (juce::Colour (0xff22252a));
        g.fillRect (sx - r3 * 0.75f, y + h * 0.14f, r3 * 1.5f, h * 0.11f);
        g.fillRect (sx - r3 * 1.15f, y + h * 0.23f, r3 * 2.3f, h * 0.03f);

        // Carrot nose
        g.setColour (juce::Colour (0xffff7b29));
        g.fillEllipse (sx - 1.0f, y + h * 0.31f, w * 0.05f, h * 0.03f);

        // Snowflakes
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        const std::array<juce::Point<float>, 7> flakes {{
            { 0.12f, 0.18f }, { 0.42f, 0.15f }, { 0.75f, 0.18f }, { 0.90f, 0.32f },
            { 0.16f, 0.48f }, { 0.48f, 0.36f }, { 0.88f, 0.62f }
        }};
        for (auto f : flakes)
            g.fillEllipse (x + f.x * w, y + f.y * h, 4.0f, 4.0f);
    }

    static void drawAutumn (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6dba8), x, y,
                                                 juce::Colour (0xffecc07c), x, y + h, false));
        g.fillRect (r);

        // Warm golden ground
        g.setColour (juce::Colour (0xffd49a58));
        g.fillRect (x, y + h * 0.74f, w, h * 0.26f);

        // Tree trunk & foliage on left-top / right-top
        g.setColour (juce::Colour (0xff7a4928));
        g.fillRect (x + w * 0.68f, y + h * 0.30f, w * 0.11f, h * 0.48f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawRect (x + w * 0.68f, y + h * 0.30f, w * 0.11f, h * 0.48f, 1.4f);

        auto drawCanopy = [&] (float cx, float cy, float rx, float ry, juce::Colour col) {
            g.setColour (col);
            g.fillEllipse (cx - rx, cy - ry, rx * 2.0f, ry * 2.0f);
            g.setColour (juce::Colour (0xff2b2b2b));
            g.drawEllipse (cx - rx, cy - ry, rx * 2.0f, ry * 2.0f, 1.3f);
        };
        drawCanopy (x + w * 0.70f, y + h * 0.16f, w * 0.22f, h * 0.22f, juce::Colour (0xffcc6228));
        drawCanopy (x + w * 0.86f, y + h * 0.24f, w * 0.16f, h * 0.18f, juce::Colour (0xffe38332));

        // Pumpkin on right foreground
        const float px = x + w * 0.68f;
        const float py = y + h * 0.68f;
        const float prx = w * 0.13f;
        const float pry = h * 0.16f;
        g.setColour (juce::Colour (0xff4e7a2b));
        g.fillRect (px - 3.0f, py - pry - h * 0.06f, 6.0f, h * 0.08f);
        g.setColour (juce::Colour (0xffef7421));
        g.fillEllipse (px - prx, py - pry, prx * 2.0f, pry * 2.0f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawEllipse (px - prx, py - pry, prx * 2.0f, pry * 2.0f, 1.5f);
        g.drawEllipse (px - prx * 0.45f, py - pry, prx * 0.9f, pry * 2.0f, 1.1f);

        // Blowing leaves
        const std::array<juce::Point<float>, 6> leaves {{
            { 0.18f, 0.28f }, { 0.34f, 0.42f }, { 0.48f, 0.22f },
            { 0.25f, 0.62f }, { 0.44f, 0.58f }, { 0.15f, 0.80f }
        }};
        for (size_t i = 0; i < leaves.size(); ++i)
        {
            g.setColour ((i % 2 == 0) ? juce::Colour (0xffd95c22) : juce::Colour (0xffb8461c));
            g.fillEllipse (x + leaves[i].x * w, y + leaves[i].y * h, 9.0f, 5.5f);
        }
    }

    static void drawSpring (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd2eefc), x, y,
                                                 juce::Colour (0xffeaf8ff), x, y + h, false));
        g.fillRect (r);

        // Green hill
        g.setColour (juce::Colour (0xff76c46c));
        g.fillEllipse (x - w * 0.15f, y + h * 0.66f, w * 1.3f, h * 0.55f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawHorizontalLine (juce::roundToInt (y + h * 0.78f), x, x + w);

        // Flowers on left
        auto drawFlower = [&] (float fx, float fy, juce::Colour petal) {
            g.setColour (juce::Colour (0xff3c8a3e));
            g.drawLine (fx, fy, fx, y + h * 0.80f, 2.2f);
            g.setColour (petal);
            for (int a = 0; a < 5; ++a)
            {
                const float ang = static_cast<float> (a) * juce::MathConstants<float>::twoPi / 5.0f;
                g.fillEllipse (fx + std::cos (ang) * 5.0f - 4.0f, fy + std::sin (ang) * 5.0f - 4.0f, 8.0f, 8.0f);
            }
            g.setColour (juce::Colour (0xffffd747));
            g.fillEllipse (fx - 3.5f, fy - 3.5f, 7.0f, 7.0f);
        };
        drawFlower (x + w * 0.16f, y + h * 0.52f, juce::Colour (0xfff06488));
        drawFlower (x + w * 0.30f, y + h * 0.58f, juce::Colour (0xffaa74e8));

        // Center sprout
        const float sx = x + w * 0.50f;
        g.setColour (juce::Colour (0xff3c8a3e));
        g.drawLine (sx, y + h * 0.64f, sx, y + h * 0.80f, 2.5f);
        g.fillEllipse (sx - 10.0f, y + h * 0.58f, 10.0f, 6.0f);
        g.fillEllipse (sx, y + h * 0.58f, 10.0f, 6.0f);

        // Watering can on right
        const float wx = x + w * 0.66f;
        const float wy = y + h * 0.36f;
        g.setColour (juce::Colour (0xff8da8bd));
        g.fillRoundedRectangle (wx, wy, w * 0.22f, h * 0.22f, 4.0f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawRoundedRectangle (wx, wy, w * 0.22f, h * 0.22f, 4.0f, 1.4f);
        g.drawLine (wx, wy + h * 0.12f, wx - w * 0.10f, wy + h * 0.18f, 3.0f);

        // Water drops
        g.setColour (juce::Colour (0xff4eb7f0));
        g.fillEllipse (wx - w * 0.13f, wy + h * 0.22f, 4.0f, 6.0f);
        g.fillEllipse (wx - w * 0.16f, wy + h * 0.29f, 4.0f, 6.0f);

        // Cute little bird above
        const float bx = x + w * 0.42f;
        const float by = y + h * 0.22f;
        g.setColour (juce::Colour (0xffd49f68));
        g.fillEllipse (bx, by, 14.0f, 10.0f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawEllipse (bx, by, 14.0f, 10.0f, 1.2f);
    }

    static void drawSummer (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcdefff), x, y,
                                                 juce::Colour (0xfffaf6db), x, y + h * 0.65f, false));
        g.fillRect (r);

        // Sun
        g.setColour (juce::Colour (0xffffdc47));
        g.fillEllipse (x + w * 0.12f, y + h * 0.12f, h * 0.22f, h * 0.22f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawEllipse (x + w * 0.12f, y + h * 0.12f, h * 0.22f, h * 0.22f, 1.2f);

        // Ocean
        g.setColour (juce::Colour (0xff3aa7d6));
        g.fillRect (x, y + h * 0.56f, w, h * 0.20f);

        // Sandy beach
        g.setColour (juce::Colour (0xfff2d79c));
        g.fillEllipse (x - w * 0.1f, y + h * 0.68f, w * 1.2f, h * 0.50f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.drawHorizontalLine (juce::roundToInt (y + h * 0.56f), x, x + w);

        // Beach umbrella on right
        const float ux = x + w * 0.70f;
        const float uy = y + h * 0.28f;
        g.setColour (juce::Colour (0xff785134));
        g.drawLine (ux, uy + h * 0.10f, ux - w * 0.04f, y + h * 0.78f, 3.0f);

        juce::Path canopy;
        canopy.addPieSegment (ux - w * 0.18f, uy, w * 0.36f, h * 0.36f,
                              -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, 0.0f);
        g.setColour (juce::Colour (0xffe84838));
        g.fillPath (canopy);
        g.setColour (juce::Colour (0xffffd54a));
        juce::Path stripe;
        stripe.addPieSegment (ux - w * 0.18f, uy, w * 0.36f, h * 0.36f, -0.55f, 0.55f, 0.0f);
        g.fillPath (stripe);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.strokePath (canopy, juce::PathStrokeType (1.4f));
    }

    std::array<juce::Image, 4> customImages;
};

} // namespace seasoner
