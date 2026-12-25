#pragma once

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace seasoner
{

/**
 * Oversampled saturator for the selected band with Soft and Tube modes.
 *
 * Uses 4x polyphase IIR oversampling to suppress aliasing.
 * - Soft (0): clean, symmetric soft saturation (odd harmonics only).
 * - Tube (1): warm asymmetric triode-style saturation with rich even harmonics.
 */
class Saturator
{
public:
    enum class Mode : int
    {
        Soft = 0,
        Tube = 1
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        const size_t chCount = static_cast<size_t> (std::max (1, numChannels));
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            chCount,
            2, // 4x oversampling
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
            true);

        oversampling->initProcessing (static_cast<size_t> (std::max (1, maxBlockSize)));

        amountSmoothed.reset (sampleRate, 0.020);
        amountSmoothed.setCurrentAndTargetValue (0.0f);

        tubeBlendSmoothed.reset (sampleRate, 0.020);
        tubeBlendSmoothed.setCurrentAndTargetValue (0.0f);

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

    void setMode (int modeIndex)
    {
        tubeBlendSmoothed.setTargetValue (modeIndex == static_cast<int> (Mode::Tube) ? 1.0f : 0.0f);
    }

    void processBlock (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = std::min (buffer.getNumChannels(), static_cast<int> (dcState.size()));
        if (numSamples == 0 || numChannels == 0 || oversampling == nullptr)
            return;

        if (! amountSmoothed.isSmoothing() && amountSmoothed.getCurrentValue() <= 1.0e-5f)
            return;

        const float startAmt = amountSmoothed.getCurrentValue();
        amountSmoothed.skip (numSamples);
        const float endAmt = amountSmoothed.getCurrentValue();

        const float startTube = tubeBlendSmoothed.getCurrentValue();
        tubeBlendSmoothed.skip (numSamples);
        const float endTube = tubeBlendSmoothed.getCurrentValue();

        juce::dsp::AudioBlock<float> block (buffer);
        auto osBlock = oversampling->processSamplesUp (block);
        const size_t osSamples = osBlock.getNumSamples();
        const float invOsSamples = osSamples > 1 ? 1.0f / static_cast<float> (osSamples - 1) : 0.0f;

        for (size_t i = 0; i < osSamples; ++i)
        {
            const float t = static_cast<float> (i) * invOsSamples;
            const float amt = startAmt + (endAmt - startAmt) * t;
            if (amt <= 1.0e-5f)
                continue;

            const float tubeBlend = startTube + (endTube - startTube) * t;
            const float wet = juce::jlimit (0.0f, 1.0f, amt * 10.0f);
            const float curved = amt * amt * 0.45f + amt * 0.55f;

            // Soft mode: lighter, cleaner drive
            const float softDrive = 1.0f + curved * 3.8f;
            const float softNorm = 1.0f / std::tanh (softDrive * 0.78f);

            // Tube mode: warmer drive with even-harmonic bias
            const float tubeDrive = 1.25f + curved * 5.6f;
            const float tubeNorm = 1.0f / std::tanh (tubeDrive * 0.70f);
            const float asym = 0.28f * (0.45f + 0.55f * (1.0f - 0.35f * curved));

            for (int c = 0; c < numChannels; ++c)
            {
                float* chPtr = osBlock.getChannelPointer (static_cast<size_t> (c));
                const float x = chPtr[i];

                // Soft: symmetric clean saturation
                const float softShaped = std::tanh (softDrive * x) * softNorm;

                // Tube: asymmetric triode curve for rich even harmonics
                const float xTube = x + asym * (x * x) / (1.0f + 0.8f * std::abs (x));
                const float tCore = std::tanh (tubeDrive * xTube) * tubeNorm;
                const float rCore = (tubeDrive * xTube) / (1.0f + 0.65f * std::abs (tubeDrive * xTube)) * (0.85f * tubeNorm);
                const float tubeShaped = 0.72f * tCore + 0.28f * rCore;

                const float shaped = softShaped + tubeBlend * (tubeShaped - softShaped);
                chPtr[i] = x + wet * (shaped - x);
            }
        }

        oversampling->processSamplesDown (block);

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
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tubeBlendSmoothed;
    std::vector<DcBlocker> dcState;
    float dcAlpha = 0.9985f;
};

} // namespace seasoner
