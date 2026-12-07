#pragma once

#include "SeasonConfig.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace seasoner
{

/**
 * Real-time STFT harmonic peak enhancer ("Sparkle").
 *
 * Analyzes the selected band via overlap-add STFT (2048-point Hann window,
 * 512-sample hop), estimates each bin's local spectral noise floor via a
 * neighborhood median (excluding the peak main lobe), detects tonal harmonic
 * peaks protruding above that noise floor, and boosts only those existing
 * peaks by up to +4 dB using linear spectral multiplication (no new harmonics
 * are generated).
 *
 * Adds constant latency of (fftSize - 1) samples = 2047 samples.
 */
class SparkleProcessor
{
public:
    static constexpr int kFftOrder = 11;
    static constexpr int kFftSize = 1 << kFftOrder; // 2048
    static constexpr int kHopSize = kFftSize / 4;   // 512 (75% overlap)
    static constexpr int kNumBins = kFftSize / 2 + 1;
    static constexpr int kLatencySamples = kFftSize - 1;

    SparkleProcessor() : fft (kFftOrder)
    {
        for (int i = 0; i < kFftSize; ++i)
        {
            const float phase = juce::MathConstants<float>::twoPi * static_cast<float> (i)
                                / static_cast<float> (kFftSize);
            hannWindow[static_cast<size_t> (i)] = 0.5f * (1.0f - std::cos (phase));
        }
    }

    void prepare (double sampleRate, int numChannels)
    {
        currentSampleRate = sampleRate;
        const size_t chCount = static_cast<size_t> (std::max (1, numChannels));
        channels.assign (chCount, ChannelState {});

        // Frame-rate smoothing coefficients (hop rate = sampleRate / kHopSize)
        const double hopRate = sampleRate / static_cast<double> (kHopSize);
        attackCoeff = 1.0f - static_cast<float> (std::exp (-1.0 / (0.025 * hopRate)));
        releaseCoeff = 1.0f - static_cast<float> (std::exp (-1.0 / (0.120 * hopRate)));

        amountSmoothed.reset (sampleRate, 0.020);
        amountSmoothed.setCurrentAndTargetValue (0.0f);

        reset();
    }

    void reset()
    {
        for (auto& ch : channels)
            ch.reset();
    }

    void setSeason (int seasonIndex) noexcept
    {
        activeSeason = juce::jlimit (0, 3, seasonIndex);
    }

    void setAmount (float normalizedAmount)
    {
        amountSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, normalizedAmount));
    }

    int getLatencySamples() const noexcept
    {
        return kLatencySamples;
    }

    void processBlock (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = std::min (buffer.getNumChannels(), static_cast<int> (channels.size()));
        if (numSamples == 0 || numChannels == 0)
            return;

        for (int s = 0; s < numSamples; ++s)
        {
            const float amount = amountSmoothed.getNextValue();

            for (int c = 0; c < numChannels; ++c)
            {
                auto& ch = channels[static_cast<size_t> (c)];
                const float x = buffer.getSample (c, s);

                ch.inRing[static_cast<size_t> (ch.inWritePos)] = x;
                ch.inWritePos = (ch.inWritePos + 1) & kRingMask;
                ++ch.hopCounter;

                if (ch.hopCounter >= kHopSize)
                {
                    ch.hopCounter = 0;
                    processFrame (ch, amount);
                }

                const float y = ch.outRing[static_cast<size_t> (ch.outReadPos)];
                ch.outRing[static_cast<size_t> (ch.outReadPos)] = 0.0f;
                ch.outReadPos = (ch.outReadPos + 1) & kRingMask;

                buffer.setSample (c, s, y);
            }
        }
    }

private:
    static constexpr int kRingSize = kFftSize * 2;
    static constexpr int kRingMask = kRingSize - 1;

    struct ChannelState
    {
        std::array<float, kRingSize> inRing {};
        std::array<float, kRingSize> outRing {};
        std::array<float, kFftSize * 2> fftWork {};
        std::array<float, kNumBins> magDb {};
        std::array<float, kNumBins> peakScore {};
        std::array<float, kNumBins> smoothedScore {};

        int inWritePos = kFftSize;
        int outReadPos = 0;
        int hopCounter = 0;

        void reset() noexcept
        {
            inRing.fill (0.0f);
            outRing.fill (0.0f);
            fftWork.fill (0.0f);
            magDb.fill (-120.0f);
            peakScore.fill (0.0f);
            smoothedScore.fill (0.0f);
            inWritePos = kFftSize;
            outReadPos = 0;
            hopCounter = 0;
        }
    };

    void processFrame (ChannelState& ch, float amount) noexcept
    {
        // Copy last kFftSize samples and apply Hann analysis window
        int readIdx = (ch.inWritePos - kFftSize) & kRingMask;
        for (int i = 0; i < kFftSize; ++i)
        {
            ch.fftWork[static_cast<size_t> (i)] = ch.inRing[static_cast<size_t> (readIdx)] * hannWindow[static_cast<size_t> (i)];
            readIdx = (readIdx + 1) & kRingMask;
        }
        std::fill (ch.fftWork.begin() + kFftSize, ch.fftWork.end(), 0.0f);

        fft.performRealOnlyForwardTransform (ch.fftWork.data(), true);

        if (amount > 1.0e-5f)
        {
            // Normalize bin magnitude so 0 dBFS sine sits near 0 dB
            constexpr float invNorm = 1.0f / (static_cast<float> (kFftSize) * 0.25f);

            for (int k = 0; k < kNumBins; ++k)
            {
                const float re = ch.fftWork[static_cast<size_t> (2 * k)];
                const float im = ch.fftWork[static_cast<size_t> (2 * k + 1)];
                const float mag = std::hypot (re, im) * invNorm;
                ch.magDb[static_cast<size_t> (k)] = 20.0f * std::log10 (mag + 1.0e-6f);
            }

            const auto& season = kSeasons[static_cast<size_t> (activeSeason)];
            const float binHz = static_cast<float> (currentSampleRate) / static_cast<float> (kFftSize);
            const int minBin = std::max (2, static_cast<int> (std::floor ((season.lowHz * 0.75f) / binHz)));
            const int maxBin = std::min (kNumBins - 3, static_cast<int> (std::ceil ((season.highHz * 1.25f) / binHz)));

            ch.peakScore.fill (0.0f);

            // Detect tonal harmonic peaks protruding above local neighborhood median
            std::array<float, 14> neighbors {};
            for (int k = minBin; k <= maxBin; ++k)
            {
                const float centerDb = ch.magDb[static_cast<size_t> (k)];
                if (centerDb < -75.0f)
                    continue;

                // Must be a strict local spectral peak
                if (centerDb <= ch.magDb[static_cast<size_t> (k - 1)]
                    || centerDb <= ch.magDb[static_cast<size_t> (k + 1)])
                    continue;

                // Gather up to 14 surrounding bins excluding the +/- 2 bin Hann main lobe
                int nCount = 0;
                for (int offset = -9; offset <= -3; ++offset)
                {
                    const int idx = k + offset;
                    if (idx >= 1)
                        neighbors[static_cast<size_t> (nCount++)] = ch.magDb[static_cast<size_t> (idx)];
                }
                for (int offset = 3; offset <= 9; ++offset)
                {
                    const int idx = k + offset;
                    if (idx < kNumBins - 1)
                        neighbors[static_cast<size_t> (nCount++)] = ch.magDb[static_cast<size_t> (idx)];
                }

                if (nCount < 4)
                    continue;

                auto midIt = neighbors.begin() + (nCount / 2);
                std::nth_element (neighbors.begin(), midIt, neighbors.begin() + nCount);
                const float noiseFloorDb = *midIt;

                // Prominence above local noise floor: 6 dB onset -> 14 dB full harmonic confidence
                const float prominenceDb = centerDb - noiseFloorDb;
                const float confidence = juce::jlimit (0.0f, 1.0f, (prominenceDb - 6.0f) / 8.0f);

                if (confidence > 0.0f)
                {
                    ch.peakScore[static_cast<size_t> (k)] = std::max (ch.peakScore[static_cast<size_t> (k)], confidence);
                    // Preserve Hann main-lobe symmetry across immediate side bins
                    ch.peakScore[static_cast<size_t> (k - 1)] = std::max (ch.peakScore[static_cast<size_t> (k - 1)], confidence * 0.65f);
                    ch.peakScore[static_cast<size_t> (k + 1)] = std::max (ch.peakScore[static_cast<size_t> (k + 1)], confidence * 0.65f);
                }
            }

            // Smooth peak weights across frames and apply up to +4 dB strictly to harmonic bins
            for (int k = 1; k < kNumBins - 1; ++k)
            {
                const float target = ch.peakScore[static_cast<size_t> (k)];
                float& state = ch.smoothedScore[static_cast<size_t> (k)];
                const float coeff = (target > state) ? attackCoeff : releaseCoeff;
                state += coeff * (target - state);

                if (state > 1.0e-4f)
                {
                    const float boostDb = amount * 4.0f * state;
                    const float linGain = std::pow (10.0f, boostDb * 0.05f);
                    ch.fftWork[static_cast<size_t> (2 * k)] *= linGain;
                    ch.fftWork[static_cast<size_t> (2 * k + 1)] *= linGain;
                }
            }
        }
        else
        {
            for (auto& s : ch.smoothedScore)
                s *= (1.0f - releaseCoeff);
        }

        fft.performRealOnlyInverseTransform (ch.fftWork.data());

        // Overlap-add synthesis with Hann window and exact 75%-overlap COLA scaling (1 / 1.5)
        constexpr float colaNorm = 1.0f / 1.5f;
        int outIdx = ch.outReadPos;
        for (int i = 0; i < kFftSize; ++i)
        {
            ch.outRing[static_cast<size_t> (outIdx)] +=
                ch.fftWork[static_cast<size_t> (i)] * hannWindow[static_cast<size_t> (i)] * colaNorm;
            outIdx = (outIdx + 1) & kRingMask;
        }
    }

    juce::dsp::FFT fft;
    std::array<float, kFftSize> hannWindow {};
    std::vector<ChannelState> channels;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> amountSmoothed;

    double currentSampleRate = 44100.0;
    int activeSeason = 0;
    float attackCoeff = 0.35f;
    float releaseCoeff = 0.08f;
};

} // namespace seasoner
