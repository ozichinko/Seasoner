#pragma once

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace seasoner
{

/**
 * Oversampled soft-to-light-distortion processor for the selected band.
 *
 * Uses 4x polyphase IIR oversampling to suppress aliasing.
 * At 0% amount it bypasses cleanly; low values produce soft warm saturation
 * with gentle even-harmonic character, progressing smoothly to controlled light
 * distortion at high values without harshness.
 */
class Saturator
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        const size_t chCount = static_cast<size_t> (std::max (1, numChannels));
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            chCount,
            2, // 2^2 = 4x oversampling
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
            true);

        oversampling->initProcessing (static_cast<size_t> (std::max (1, maxBlockSize)));

        amountSmoothed.reset (sampleRate, 0.020);
        amountSmoothed.setCurrentAndTargetValue (0.0f);

        // 10 Hz DC blocker after asymmetric shaping
        dcAlpha = std::exp (-2.0f * juce::MathConstants<float>::pi * 10.0f / static_cast<float> (sampleRate));
        dcState.assign (chCount, DcBlocker {});
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        for (auto& d : dcState)
            d.reset();
    }

    void setAmount (float normalizedAmount)
    {
        amountSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, normalizedAmount));
    }

    void processBlock (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = std::min (buffer.getNumChannels(), static_cast<int> (dcState.size()));
        if (numSamples == 0 || numChannels == 0 || oversampling == nullptr)
            return;

        // If completely at zero and not ramping, bypass cleanly
        if (! amountSmoothed.isSmoothing() && amountSmoothed.getCurrentValue() <= 1.0e-5f)
            return;

        // Advance smoother once per sample into a small curve or sample-by-sample inside oversampling?
        // To stay allocation-free and smooth per-sample across the block, compute start/end values
        // and interpolate across the oversampled block.
        const float startAmt = amountSmoothed.getCurrentValue();
        amountSmoothed.skip (numSamples);
        const float endAmt = amountSmoothed.getCurrentValue();

        juce::dsp::AudioBlock<float> block (buffer);
        auto osBlock = oversampling->processSamplesUp (block);
        const size_t osSamples = osBlock.getNumSamples();
        const float invOsSamples = osSamples > 1 ? 1.0f / static_cast<float> (osSamples - 1) : 0.0f;

        for (size_t i = 0; i < osSamples; ++i)
        {
            const float amt = startAmt + (endAmt - startAmt) * (static_cast<float> (i) * invOsSamples);
            if (amt <= 1.0e-5f)
                continue;

            // Smoothly ramp wet blend in over 0..10% so 0->1% transitions cleanly
            const float wet = juce::jlimit (0.0f, 1.0f, amt * 10.0f);

            // Drive goes from 1.2 (gentle warmth) up to 6.5 (light distortion)
            const float curved = amt * amt * 0.45f + amt * 0.55f;
            const float drive = 1.2f + curved * 5.3f;

            // Subtle asymmetry at low-mid drive for warm 2nd harmonic
            const float asym = 0.16f * (1.0f - 0.5f * curved);

            // Soft level compensation so driving harder stays balanced
            const float norm = 1.0f / std::tanh (drive * 0.72f);

            for (int c = 0; c < numChannels; ++c)
            {
                float* chPtr = osBlock.getChannelPointer (static_cast<size_t> (c));
                const float x = chPtr[i];

                const float xBiased = x + asym * (x * x) / (1.0f + std::abs (x));
                // Soft tanh core blended with a slightly smoother rational soft clip
                const float t = std::tanh (drive * xBiased) * norm;
                const float r = (drive * xBiased) / (1.0f + 0.65f * std::abs (drive * xBiased)) * (0.85f * norm);
                const float shaped = 0.75f * t + 0.25f * r;

                chPtr[i] = x + wet * (shaped - x);
            }
        }

        oversampling->processSamplesDown (block);

        // Remove any residual sub-10 Hz DC offset from asymmetric waveshaping
        for (int c = 0; c < numChannels; ++c)
        {
            float* data = buffer.getWritePointer (c);
            auto& dc = dcState[static_cast<size_t> (c)];
            for (int s = 0; s < numSamples; ++s)
                data[s] = dc.process (data[s], dcAlpha);
        }
    }

private:
    struct DcBlocker
    {
        float xPrev = 0.0f;
        float yPrev = 0.0f;

        void reset() noexcept { xPrev = 0.0f; yPrev = 0.0f; }

        inline float process (float x, float alpha) noexcept
        {
            const float y = x - xPrev + alpha * yPrev;
            xPrev = x;
            yPrev = y;
            return y;
        }
    };

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> amountSmoothed;
    std::vector<DcBlocker> dcState;
    float dcAlpha = 0.9985f;
};

} // namespace seasoner
