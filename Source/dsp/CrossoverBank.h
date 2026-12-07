#pragma once

#include "SeasonConfig.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace seasoner
{

/**
 * Phase-matched 4th-order Linkwitz-Riley (LR4) crossover network.
 *
 * Splits the signal at 20, 250, 800, 3000, and 15000 Hz into 6 complementary
 * sub-bands (<20, Winter, Autumn, Spring, Summer, >15000) with second-order
 * all-pass phase compensation so that summing all bands yields a flat 0 dB
 * magnitude response.
 *
 * Season switching smoothly crossfades the 4 season weights over 20 ms to
 * prevent clicks or filter-state discontinuities.
 */
class CrossoverBank
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        channels.assign (static_cast<size_t> (std::max (1, numChannels)), ChannelState {});

        updateCoefficients (sampleRate);
        reset();

        for (int i = 0; i < 4; ++i)
        {
            seasonWeights[static_cast<size_t> (i)].reset (sampleRate, 0.020);
            seasonWeights[static_cast<size_t> (i)].setCurrentAndTargetValue (i == activeSeason ? 1.0f : 0.0f);
        }
    }

    void reset()
    {
        for (auto& ch : channels)
            ch.reset();
    }

    void setActiveSeason (int seasonIndex)
    {
        const int clamped = juce::jlimit (0, 3, seasonIndex);
        if (clamped == activeSeason)
            return;

        activeSeason = clamped;
        for (int i = 0; i < 4; ++i)
            seasonWeights[static_cast<size_t> (i)].setTargetValue (i == activeSeason ? 1.0f : 0.0f);
    }

    /**
     * Processes one sample for the given channel and outputs the active
     * selected band and everything outside that band.
     */
    inline void processSample (int channel,
                               float input,
                               float& outSelected,
                               float& outOutside,
                               const std::array<float, 4>& weights) noexcept
    {
        auto& ch = channels[static_cast<size_t> (channel)];
        const double x = static_cast<double> (input);

        // Level 1: split at 800 Hz -> L (<800) and H (>800)
        const double l800 = ch.lp800.process (x);
        const double h800 = ch.hp800.process (x);

        // Phase-align L and H across the 4 other crossover frequencies
        const double lAligned = ch.ap15000_L.process (ch.ap3000_L.process (l800));
        const double hAligned = ch.ap250_H.process (ch.ap20_H.process (h800));

        // Level 2 (Low side): split at 250 Hz -> (<250) and Autumn (250-800)
        const double l250 = ch.lp250.process (lAligned);
        const double autumn = ch.ap20_Autumn.process (ch.hp250.process (lAligned));

        // Level 3 (Low side): split at 20 Hz -> Sub (<20) and Winter (20-250)
        const double sub = ch.lp20.process (l250);
        const double winter = ch.hp20.process (l250);

        // Level 2 (High side): split at 3000 Hz -> Spring (800-3000) and (>3000)
        const double spring = ch.ap15000_Spring.process (ch.lp3000.process (hAligned));
        const double h3000 = ch.hp3000.process (hAligned);

        // Level 3 (High side): split at 15000 Hz -> Summer (3000-15000) and Air (>15000)
        const double summer = ch.lp15000.process (h3000);
        const double air = ch.hp15000.process (h3000);

        const float fSub = static_cast<float> (sub);
        const float fAir = static_cast<float> (air);
        const std::array<float, 4> bands {{
            static_cast<float> (winter),
            static_cast<float> (autumn),
            static_cast<float> (spring),
            static_cast<float> (summer)
        }};

        float selected = 0.0f;
        float outside = fSub + fAir;
        for (size_t i = 0; i < 4; ++i)
        {
            const float w = weights[i];
            selected += w * bands[i];
            outside += (1.0f - w) * bands[i];
        }

        outSelected = selected;
        outOutside = outside;
    }

    /**
     * Processes a full block into separate selected and outside buffers.
     * Supports mono and stereo without allocating on the audio thread.
     */
    void processBlock (const juce::AudioBuffer<float>& input,
                       juce::AudioBuffer<float>& selectedBuffer,
                       juce::AudioBuffer<float>& outsideBuffer) noexcept
    {
        const int numChannels = std::min (input.getNumChannels(), static_cast<int> (channels.size()));
        const int numSamples = input.getNumSamples();

        for (int s = 0; s < numSamples; ++s)
        {
            std::array<float, 4> w {{
                seasonWeights[0].getNextValue(),
                seasonWeights[1].getNextValue(),
                seasonWeights[2].getNextValue(),
                seasonWeights[3].getNextValue()
            }};

            for (int c = 0; c < numChannels; ++c)
            {
                float sel = 0.0f;
                float out = 0.0f;
                processSample (c, input.getSample (c, s), sel, out, w);
                selectedBuffer.setSample (c, s, sel);
                outsideBuffer.setSample (c, s, out);
            }
        }
    }

private:
    struct BiquadCoeffs
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;

        static BiquadCoeffs makeButterworthLP (double fs, double fc)
        {
            const double safeFc = std::min (fc, 0.45 * fs);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeFc / fs;
            const double cosW0 = std::cos (w0);
            const double alpha = std::sin (w0) / juce::MathConstants<double>::sqrt2;
            const double a0 = 1.0 + alpha;

            return {
                (1.0 - cosW0) * 0.5 / a0,
                (1.0 - cosW0) / a0,
                (1.0 - cosW0) * 0.5 / a0,
                (-2.0 * cosW0) / a0,
                (1.0 - alpha) / a0
            };
        }

        static BiquadCoeffs makeButterworthHP (double fs, double fc)
        {
            const double safeFc = std::min (fc, 0.45 * fs);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeFc / fs;
            const double cosW0 = std::cos (w0);
            const double alpha = std::sin (w0) / juce::MathConstants<double>::sqrt2;
            const double a0 = 1.0 + alpha;

            return {
                (1.0 + cosW0) * 0.5 / a0,
                -(1.0 + cosW0) / a0,
                (1.0 + cosW0) * 0.5 / a0,
                (-2.0 * cosW0) / a0,
                (1.0 - alpha) / a0
            };
        }

        static BiquadCoeffs makeButterworthAP (double fs, double fc)
        {
            const double safeFc = std::min (fc, 0.45 * fs);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeFc / fs;
            const double cosW0 = std::cos (w0);
            const double alpha = std::sin (w0) / juce::MathConstants<double>::sqrt2;
            const double a0 = 1.0 + alpha;

            return {
                (1.0 - alpha) / a0,
                (-2.0 * cosW0) / a0,
                (1.0 + alpha) / a0,
                (-2.0 * cosW0) / a0,
                (1.0 - alpha) / a0
            };
        }
    };

    struct Biquad
    {
        BiquadCoeffs coeffs;
        double z1 = 0.0;
        double z2 = 0.0;

        void reset() noexcept { z1 = 0.0; z2 = 0.0; }

        inline double process (double x) noexcept
        {
            const double y = coeffs.b0 * x + z1;
            z1 = coeffs.b1 * x - coeffs.a1 * y + z2;
            z2 = coeffs.b2 * x - coeffs.a2 * y;
            return y;
        }
    };

    struct LR4Filter
    {
        Biquad stage1;
        Biquad stage2;

        void setCoeffs (const BiquadCoeffs& c) noexcept
        {
            stage1.coeffs = c;
            stage2.coeffs = c;
        }

        void reset() noexcept
        {
            stage1.reset();
            stage2.reset();
        }

        inline double process (double x) noexcept
        {
            return stage2.process (stage1.process (x));
        }
    };

    struct ChannelState
    {
        LR4Filter lp800, hp800;
        LR4Filter lp250, hp250;
        LR4Filter lp20, hp20;
        LR4Filter lp3000, hp3000;
        LR4Filter lp15000, hp15000;

        Biquad ap3000_L, ap15000_L;
        Biquad ap20_H, ap250_H;
        Biquad ap20_Autumn;
        Biquad ap15000_Spring;

        void reset() noexcept
        {
            lp800.reset(); hp800.reset();
            lp250.reset(); hp250.reset();
            lp20.reset(); hp20.reset();
            lp3000.reset(); hp3000.reset();
            lp15000.reset(); hp15000.reset();
            ap3000_L.reset(); ap15000_L.reset();
            ap20_H.reset(); ap250_H.reset();
            ap20_Autumn.reset();
            ap15000_Spring.reset();
        }
    };

    void updateCoefficients (double fs)
    {
        const auto lp20 = BiquadCoeffs::makeButterworthLP (fs, 20.0);
        const auto hp20 = BiquadCoeffs::makeButterworthHP (fs, 20.0);
        const auto ap20 = BiquadCoeffs::makeButterworthAP (fs, 20.0);

        const auto lp250 = BiquadCoeffs::makeButterworthLP (fs, 250.0);
        const auto hp250 = BiquadCoeffs::makeButterworthHP (fs, 250.0);
        const auto ap250 = BiquadCoeffs::makeButterworthAP (fs, 250.0);

        const auto lp800 = BiquadCoeffs::makeButterworthLP (fs, 800.0);
        const auto hp800 = BiquadCoeffs::makeButterworthHP (fs, 800.0);

        const auto lp3000 = BiquadCoeffs::makeButterworthLP (fs, 3000.0);
        const auto hp3000 = BiquadCoeffs::makeButterworthHP (fs, 3000.0);
        const auto ap3000 = BiquadCoeffs::makeButterworthAP (fs, 3000.0);

        const auto lp15000 = BiquadCoeffs::makeButterworthLP (fs, 15000.0);
        const auto hp15000 = BiquadCoeffs::makeButterworthHP (fs, 15000.0);
        const auto ap15000 = BiquadCoeffs::makeButterworthAP (fs, 15000.0);

        for (auto& ch : channels)
        {
            ch.lp800.setCoeffs (lp800);
            ch.hp800.setCoeffs (hp800);
            ch.lp250.setCoeffs (lp250);
            ch.hp250.setCoeffs (hp250);
            ch.lp20.setCoeffs (lp20);
            ch.hp20.setCoeffs (hp20);
            ch.lp3000.setCoeffs (lp3000);
            ch.hp3000.setCoeffs (hp3000);
            ch.lp15000.setCoeffs (lp15000);
            ch.hp15000.setCoeffs (hp15000);

            ch.ap3000_L.coeffs = ap3000;
            ch.ap15000_L.coeffs = ap15000;
            ch.ap20_H.coeffs = ap20;
            ch.ap250_H.coeffs = ap250;
            ch.ap20_Autumn.coeffs = ap20;
            ch.ap15000_Spring.coeffs = ap15000;
        }
    }

    int activeSeason = 0;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 4> seasonWeights;
    std::vector<ChannelState> channels;
};

} // namespace seasoner
