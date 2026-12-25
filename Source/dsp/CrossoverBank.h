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
 * Dynamic phase-matched 4th-order Linkwitz-Riley (LR4) band splitter using
 * Topology-Preserving Transform State Variable Filters (TPT SVF).
 *
 * Why TPT SVF + dual A/B slots:
 * - TPT SVF stays unconditionally stable and click-free while dragging the
 *   FREQ RANGE handles in real time.
 * - Switching seasons crossfades smoothly between Slot A and Slot B over 25 ms
 *   so jumping between distant frequency bands never causes sweeps or clicks.
 * - Summing selected + outside yields AP2(low) * AP2(high) * input (exact 0 dB
 *   flat magnitude response at all frequencies).
 * - When Filter > 0%, an extra cascaded LR4 band-pass steepens the selected
 *   band smoothly from 24 dB/oct up to 48 dB/oct at 100%.
 */
class CrossoverBank
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        fs = std::max (8000.0, sampleRate);
        const size_t chCount = static_cast<size_t> (std::max (1, numChannels));
        channels.assign (chCount, ChannelState {});

        lowHzSmoothed.reset (fs, 0.025);
        highHzSmoothed.reset (fs, 0.025);
        lowHzSmoothed.setCurrentAndTargetValue (currentLowHz);
        highHzSmoothed.setCurrentAndTargetValue (currentHighHz);

        slotBlendSmoothed.reset (fs, 0.025);
        slotBlendSmoothed.setCurrentAndTargetValue (0.0f); // 0 = Slot A, 1 = Slot B
        activeSlot = 0;

        steepBlendSmoothed.reset (fs, 0.020);
        steepBlendSmoothed.setCurrentAndTargetValue (0.0f);

        slotLowHz = { currentLowHz, currentLowHz };
        slotHighHz = { currentHighHz, currentHighHz };

        reset();
    }

    void reset()
    {
        for (auto& ch : channels)
            ch.reset();
    }

    void setBand (int seasonIndex, float lowHz, float highHz)
    {
        const int clampedSeason = juce::jlimit (0, 3, seasonIndex);
        const float safeLow = juce::jlimit (15.0f, static_cast<float> (0.42 * fs), lowHz);
        const float safeHigh = juce::jlimit (safeLow + 20.0f, static_cast<float> (0.45 * fs), highHz);

        if (clampedSeason != activeSeason)
        {
            // Crossfade to the other splitter slot so season switching never sweeps filters
            activeSeason = clampedSeason;
            activeSlot = 1 - activeSlot;

            for (auto& ch : channels)
                ch.slots[static_cast<size_t> (activeSlot)].reset();

            slotLowHz[static_cast<size_t> (activeSlot)] = safeLow;
            slotHighHz[static_cast<size_t> (activeSlot)] = safeHigh;
            lowHzSmoothed.setCurrentAndTargetValue (safeLow);
            highHzSmoothed.setCurrentAndTargetValue (safeHigh);

            slotBlendSmoothed.setTargetValue (activeSlot == 0 ? 0.0f : 1.0f);
        }
        else
        {
            lowHzSmoothed.setTargetValue (safeLow);
            highHzSmoothed.setTargetValue (safeHigh);
        }

        currentLowHz = safeLow;
        currentHighHz = safeHigh;
    }

    void setSteepFilterAmount (float normalizedFilter)
    {
        // Gradually engage extra 24 dB/oct steepness from 40% to 100% Filter
        const float steep = juce::jlimit (0.0f, 1.0f, (normalizedFilter - 0.40f) / 0.60f);
        steepBlendSmoothed.setTargetValue (steep);
    }

    void processBlock (const juce::AudioBuffer<float>& input,
                       juce::AudioBuffer<float>& selectedBuffer,
                       juce::AudioBuffer<float>& outsideBuffer) noexcept
    {
        const int numChannels = std::min ({
            input.getNumChannels(),
            selectedBuffer.getNumChannels(),
            outsideBuffer.getNumChannels(),
            static_cast<int> (channels.size())
        });
        const int numSamples = input.getNumSamples();
        if (numChannels <= 0 || numSamples <= 0)
            return;

        for (int s = 0; s < numSamples; ++s)
        {
            const float activeLow = lowHzSmoothed.getNextValue();
            const float activeHigh = highHzSmoothed.getNextValue();
            slotLowHz[static_cast<size_t> (activeSlot)] = activeLow;
            slotHighHz[static_cast<size_t> (activeSlot)] = activeHigh;

            const float blendB = slotBlendSmoothed.getNextValue();
            const float steepBlend = steepBlendSmoothed.getNextValue();

            const bool runA = blendB < 0.9999f;
            const bool runB = blendB > 0.0001f;

            const auto coeffsA = runA ? computeCoeffs (slotLowHz[0], slotHighHz[0]) : PairCoeffs {};
            const auto coeffsB = runB ? computeCoeffs (slotLowHz[1], slotHighHz[1]) : PairCoeffs {};

            for (int c = 0; c < numChannels; ++c)
            {
                const float x = input.getSample (c, s);
                auto& ch = channels[static_cast<size_t> (c)];

                float selA = 0.0f, outA = 0.0f;
                float selB = 0.0f, outB = 0.0f;

                if (runA)
                    ch.slots[0].processSample (x, coeffsA, steepBlend, selA, outA);
                if (runB)
                    ch.slots[1].processSample (x, coeffsB, steepBlend, selB, outB);

                const float sel = selA * (1.0f - blendB) + selB * blendB;
                const float out = outA * (1.0f - blendB) + outB * blendB;

                selectedBuffer.setSample (c, s, sel);
                outsideBuffer.setSample (c, s, out);
            }
        }
    }

private:
    static constexpr double kSqrt2 = 1.41421356237309504880;

    struct SvfCoeffs
    {
        double a1 = 0.0;
        double a2 = 0.0;
        double a3 = 0.0;

        static SvfCoeffs makeButterworth (double fs, double fc) noexcept
        {
            const double safeFc = std::clamp (fc, 10.0, 0.45 * fs);
            const double g = std::tan (juce::MathConstants<double>::pi * safeFc / fs);
            const double a1 = 1.0 / (1.0 + g * (g + kSqrt2));
            const double a2 = g * a1;
            const double a3 = g * a2;
            return { a1, a2, a3 };
        }
    };

    struct PairCoeffs
    {
        SvfCoeffs low;
        SvfCoeffs high;
    };

    PairCoeffs computeCoeffs (float lowHz, float highHz) const noexcept
    {
        return {
            SvfCoeffs::makeButterworth (fs, static_cast<double> (lowHz)),
            SvfCoeffs::makeButterworth (fs, static_cast<double> (highHz))
        };
    }

    struct Svf
    {
        double ic1 = 0.0;
        double ic2 = 0.0;

        void reset() noexcept { ic1 = 0.0; ic2 = 0.0; }

        inline double processLP (double x, const SvfCoeffs& c) noexcept
        {
            const double v3 = x - ic2;
            const double v1 = c.a1 * ic1 + c.a2 * v3;
            const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;
            return v2;
        }

        inline double processHP (double x, const SvfCoeffs& c) noexcept
        {
            const double v3 = x - ic2;
            const double v1 = c.a1 * ic1 + c.a2 * v3;
            const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;
            return x - kSqrt2 * v1 - v2;
        }

        inline double processAP (double x, const SvfCoeffs& c) noexcept
        {
            const double v3 = x - ic2;
            const double v1 = c.a1 * ic1 + c.a2 * v3;
            const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;
            return x - 2.0 * kSqrt2 * v1;
        }
    };

    struct LR4LP
    {
        Svf s1, s2;
        void reset() noexcept { s1.reset(); s2.reset(); }
        inline double process (double x, const SvfCoeffs& c) noexcept { return s2.processLP (s1.processLP (x, c), c); }
    };

    struct LR4HP
    {
        Svf s1, s2;
        void reset() noexcept { s1.reset(); s2.reset(); }
        inline double process (double x, const SvfCoeffs& c) noexcept { return s2.processHP (s1.processHP (x, c), c); }
    };

    struct BandSlot
    {
        LR4LP lpHigh;
        LR4HP hpHigh;
        LR4LP lpLow;
        LR4HP hpLow;
        Svf apLow;

        // Extra cascaded LR4 stages to steepen selected band at high Filter values (48 dB/oct)
        LR4LP steepLpHigh;
        LR4HP steepHpLow;

        void reset() noexcept
        {
            lpHigh.reset();
            hpHigh.reset();
            lpLow.reset();
            hpLow.reset();
            apLow.reset();
            steepLpHigh.reset();
            steepHpLow.reset();
        }

        inline void processSample (float input,
                                   const PairCoeffs& c,
                                   float steepBlend,
                                   float& outSelected,
                                   float& outOutside) noexcept
        {
            const double x = static_cast<double> (input);

            const double belowHigh = lpHigh.process (x, c.high);
            const double aboveHigh = hpHigh.process (x, c.high);

            const double belowLow = lpLow.process (belowHigh, c.low);
            const double selected24 = hpLow.process (belowHigh, c.low);
            const double aboveHighAligned = apLow.processAP (aboveHigh, c.low);

            // Always run steep stages so fading them in is click-free
            const double selected48 = steepHpLow.process (steepLpHigh.process (selected24, c.high), c.low);
            const double finalSel = selected24 + static_cast<double> (steepBlend) * (selected48 - selected24);

            outSelected = static_cast<float> (finalSel);
            outOutside = static_cast<float> (belowLow + aboveHighAligned);
        }
    };

    struct ChannelState
    {
        std::array<BandSlot, 2> slots;

        void reset() noexcept
        {
            slots[0].reset();
            slots[1].reset();
        }
    };

    double fs = 44100.0;
    int activeSeason = 0;
    int activeSlot = 0;
    float currentLowHz = 20.0f;
    float currentHighHz = 250.0f;

    std::array<float, 2> slotLowHz { 20.0f, 20.0f };
    std::array<float, 2> slotHighHz { 250.0f, 250.0f };

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> lowHzSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> highHzSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> slotBlendSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> steepBlendSmoothed;

    std::vector<ChannelState> channels;
};

} // namespace seasoner
