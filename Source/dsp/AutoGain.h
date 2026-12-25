#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace seasoner
{

/**
 * Perceived-loudness Auto Gain matcher with manual Gain fallback.
 *
 * - When Auto Gain is ON and processing knobs are active, matches K-weighted
 *   perceived loudness between time-aligned dry input and processed output
 *   within +/-12 dB without pumping, gated below -55 dB.
 * - When all processing knobs are at 0%, target gain is forced to 0.0 dB.
 * - When Auto Gain is OFF, smoothly applies the manual output Gain (-12 to +12 dB).
 */
class AutoGain
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        const size_t chCount = static_cast<size_t> (std::max (1, numChannels));
        inFilters.assign (chCount, KWeightFilter {});
        outFilters.assign (chCount, KWeightFilter {});

        updateKWeightingCoeffs (sampleRate);

        rmsAlpha = std::exp (-1.0 / (0.350 * sampleRate));
        gainAlpha = std::exp (-1.0 / (0.450 * sampleRate));
        manualAlpha = std::exp (-1.0 / (0.020 * sampleRate));
        maxSlewPerSample = 12.0 / sampleRate;

        reset();
    }

    void reset()
    {
        for (auto& f : inFilters)
            f.reset();
        for (auto& f : outFilters)
            f.reset();

        powerIn = 0.0;
        powerOut = 0.0;
        targetGainDb = 0.0;
        currentGainDb = 0.0;
    }

    void processBlock (const juce::AudioBuffer<float>& alignedInput,
                       juce::AudioBuffer<float>& output,
                       bool autoGainEnabled,
                       float manualGainDb,
                       bool allControlsZero) noexcept
    {
        const int numSamples = output.getNumSamples();
        const int numChannels = std::min ({
            alignedInput.getNumChannels(),
            output.getNumChannels(),
            static_cast<int> (inFilters.size())
        });

        if (numSamples == 0 || numChannels == 0)
            return;

        const double invChannels = 1.0 / static_cast<double> (numChannels);
        const double clampedManualDb = juce::jlimit (-12.0, 12.0, static_cast<double> (manualGainDb));

        for (int s = 0; s < numSamples; ++s)
        {
            double instInPower = 0.0;
            double instOutPower = 0.0;

            for (int c = 0; c < numChannels; ++c)
            {
                const double xIn = static_cast<double> (alignedInput.getSample (c, s));
                const double xOut = static_cast<double> (output.getSample (c, s));

                const double kIn = inFilters[static_cast<size_t> (c)].process (xIn);
                const double kOut = outFilters[static_cast<size_t> (c)].process (xOut);

                instInPower += kIn * kIn;
                instOutPower += kOut * kOut;
            }

            instInPower *= invChannels;
            instOutPower *= invChannels;

            powerIn = rmsAlpha * powerIn + (1.0 - rmsAlpha) * instInPower;
            powerOut = rmsAlpha * powerOut + (1.0 - rmsAlpha) * instOutPower;

            if (autoGainEnabled)
            {
                if (allControlsZero)
                {
                    targetGainDb = 0.0;
                }
                else
                {
                    const double inDb = 10.0 * std::log10 (powerIn + 1.0e-12);
                    const double outDb = 10.0 * std::log10 (powerOut + 1.0e-12);

                    if (inDb > -55.0 && outDb > -65.0)
                    {
                        const double gateWeight = juce::jlimit (0.0, 1.0, (inDb + 55.0) / 10.0);
                        const double rawDiffDb = juce::jlimit (-12.0, 12.0, inDb - outDb);
                        targetGainDb = rawDiffDb * gateWeight;
                    }
                }

                const double expStep = (1.0 - gainAlpha) * (targetGainDb - currentGainDb);
                const double limitedStep = juce::jlimit (-maxSlewPerSample, maxSlewPerSample, expStep);
                currentGainDb = juce::jlimit (-12.0, 12.0, currentGainDb + limitedStep);
            }
            else
            {
                targetGainDb = clampedManualDb;
                currentGainDb = manualAlpha * currentGainDb + (1.0 - manualAlpha) * clampedManualDb;
            }

            const float linearGain = static_cast<float> (std::pow (10.0, currentGainDb * 0.05));
            for (int c = 0; c < numChannels; ++c)
                output.setSample (c, s, output.getSample (c, s) * linearGain);
        }
    }

private:
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void reset() noexcept { z1 = 0.0; z2 = 0.0; }

        inline double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    struct KWeightFilter
    {
        Biquad shelf;
        Biquad highPass;

        void reset() noexcept
        {
            shelf.reset();
            highPass.reset();
        }

        inline double process (double x) noexcept
        {
            return highPass.process (shelf.process (x));
        }
    };

    void updateKWeightingCoeffs (double fs)
    {
        constexpr double pi = juce::MathConstants<double>::pi;

        const double f1 = 1681.974450955533;
        const double gDb = 3.999843853973347;
        const double q1 = 0.7071752369554196;
        const double k1 = std::tan (pi * std::min (f1, 0.45 * fs) / fs);
        const double vh = std::pow (10.0, gDb / 20.0);
        const double vb = std::pow (vh, 0.4996667741545416);
        const double a0_1 = 1.0 + k1 / q1 + k1 * k1;

        Biquad shelfCoeffs;
        shelfCoeffs.b0 = (vh + vb * k1 / q1 + k1 * k1) / a0_1;
        shelfCoeffs.b1 = 2.0 * (k1 * k1 - vh) / a0_1;
        shelfCoeffs.b2 = (vh - vb * k1 / q1 + k1 * k1) / a0_1;
        shelfCoeffs.a1 = 2.0 * (k1 * k1 - 1.0) / a0_1;
        shelfCoeffs.a2 = (1.0 - k1 / q1 + k1 * k1) / a0_1;

        const double f2 = 38.13547087602444;
        const double q2 = 0.5003270373238773;
        const double k2 = std::tan (pi * std::min (f2, 0.45 * fs) / fs);
        const double a0_2 = 1.0 + k2 / q2 + k2 * k2;

        Biquad hpCoeffs;
        hpCoeffs.b0 = 1.0 / a0_2;
        hpCoeffs.b1 = -2.0 / a0_2;
        hpCoeffs.b2 = 1.0 / a0_2;
        hpCoeffs.a1 = 2.0 * (k2 * k2 - 1.0) / a0_2;
        hpCoeffs.a2 = (1.0 - k2 / q2 + k2 * k2) / a0_2;

        for (auto& f : inFilters)
        {
            f.shelf = shelfCoeffs;
            f.highPass = hpCoeffs;
        }
        for (auto& f : outFilters)
        {
            f.shelf = shelfCoeffs;
            f.highPass = hpCoeffs;
        }
    }

    double rmsAlpha = 0.9999;
    double gainAlpha = 0.9999;
    double manualAlpha = 0.999;
    double maxSlewPerSample = 0.0002;

    double powerIn = 0.0;
    double powerOut = 0.0;
    double targetGainDb = 0.0;
    double currentGainDb = 0.0;

    std::vector<KWeightFilter> inFilters;
    std::vector<KWeightFilter> outFilters;
};

} // namespace seasoner
