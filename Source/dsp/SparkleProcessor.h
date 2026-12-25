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
 * Uses a 4096-point Hann overlap-add STFT (1024-sample hop, 75% overlap,
 * constant latency = 4095 samples) for high frequency resolution across all
 * seasons including Winter (20-500 Hz).
 *
 * For each bin in the active season's adjustable [lowHz, highHz] range:
 * - Estimates the local spectral baseline (30th percentile over an adaptive
 *   neighborhood window) so adjacent harmonics never mask each other while
 *   broadband noise remains near baseline.
 * - Detects local tonal peaks above -105 dBFS and scores prominence (>2.5 dB
 *   above baseline, saturating at ~8.5 dB).
 * - Applies temporal persistence smoothing and boosts only existing tonal
 *   peaks (and immediate main-lobe skirts) by up to +8.0 dB at 100%,
 *   enhancing existing harmonics without generating new ones.
 */
class SparkleProcessor
{
public:
    static constexpr int kFftOrder = 12;
    static constexpr int kFftSize = 1 << kFftOrder; // 4096
    static constexpr int kHopSize = kFftSize / 4;   // 1024 (75% overlap)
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
        currentSampleRate = std::max (8000.0, sampleRate);
        const size_t chCount = static_cast<size_t> (std::max (1, numChannels));
        channels.assign (chCount, ChannelState {});

        const double hopRate = currentSampleRate / static_cast<double> (kHopSize);
        attackCoeff = 1.0f - static_cast<float> (std::exp (-1.0 / (0.035 * hopRate)));
        releaseCoeff = 1.0f - static_cast<float> (std::exp (-1.0 / (0.140 * hopRate)));

        amountSmoothed.reset (currentSampleRate, 0.020);
        amountSmoothed.setCurrentAndTargetValue (0.0f);

        reset();
    }

    void reset()
    {
        for (auto& ch : channels)
            ch.reset();
    }

    void setFrequencyRange (float lowHz, float highHz) noexcept
    {
        activeLowHz = lowHz;
        activeHighHz = std::max (lowHz + 10.0f, highHz);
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
            constexpr float invNorm = 1.0f / (static_cast<float> (kFftSize) * 0.25f);

            for (int k = 0; k < kNumBins; ++k)
            {
                const float re = ch.fftWork[static_cast<size_t> (2 * k)];
                const float im = ch.fftWork[static_cast<size_t> (2 * k + 1)];
                const float mag = std::hypot (re, im) * invNorm;
                ch.magDb[static_cast<size_t> (k)] = 20.0f * std::log10 (mag + 1.0e-7f);
            }

            const float binHz = static_cast<float> (currentSampleRate) / static_cast<float> (kFftSize);
            const int minBin = std::max (2, static_cast<int> (std::floor ((activeLowHz * 0.80f) / binHz)));
            const int maxBin = std::min (kNumBins - 3, static_cast<int> (std::ceil ((activeHighHz * 1.20f) / binHz)));

            ch.peakScore.fill (0.0f);

            // Up to 36 surrounding bins for local spectral baseline (30th percentile)
            std::array<float, 36> neighbors {};
            for (int k = minBin; k <= maxBin; ++k)
            {
                const float centerDb = ch.magDb[static_cast<size_t> (k)];
                if (centerDb < -105.0f)
                    continue;

                const float prevDb = ch.magDb[static_cast<size_t> (k - 1)];
                const float nextDb = ch.magDb[static_cast<size_t> (k + 1)];

                // Must be a local spectral peak (allowing flat 2-bin peaks between bins)
                if (centerDb < prevDb || centerDb < nextDb || (centerDb == prevDb && centerDb == nextDb))
                    continue;

                // Frequency-adaptive window so both low fundamentals and high harmonics separate cleanly
                const int halfWin = juce::jlimit (6, 18, static_cast<int> (std::lround (static_cast<float> (k) * 0.25f)));
                int nCount = 0;

                for (int offset = -halfWin; offset <= -2; ++offset)
                {
                    const int idx = k + offset;
                    if (idx >= 1 && nCount < 36)
                        neighbors[static_cast<size_t> (nCount++)] = ch.magDb[static_cast<size_t> (idx)];
                }
                for (int offset = 2; offset <= halfWin; ++offset)
                {
                    const int idx = k + offset;
                    if (idx < kNumBins - 1 && nCount < 36)
                        neighbors[static_cast<size_t> (nCount++)] = ch.magDb[static_cast<size_t> (idx)];
                }

                if (nCount < 4)
                    continue;

                // 30th percentile ignores neighboring harmonic spikes and tracks the local valley/noise floor
                const int pIdx = std::max (0, (nCount * 3) / 10);
                auto pIt = neighbors.begin() + pIdx;
                std::nth_element (neighbors.begin(), pIt, neighbors.begin() + nCount);
                const float baselineDb = *pIt;

                // Prominence above local spectral floor: 2.5 dB onset -> 8.5 dB full confidence
                const float prominenceDb = centerDb - baselineDb;
                const float confidence = juce::jlimit (0.0f, 1.0f, (prominenceDb - 2.5f) / 6.0f);

                if (confidence > 0.0f)
                {
                    ch.peakScore[static_cast<size_t> (k)] = std::max (ch.peakScore[static_cast<size_t> (k)], confidence);
                    ch.peakScore[static_cast<size_t> (k - 1)] = std::max (ch.peakScore[static_cast<size_t> (k - 1)], confidence * 0.78f);
                    ch.peakScore[static_cast<size_t> (k + 1)] = std::max (ch.peakScore[static_cast<size_t> (k + 1)], confidence * 0.78f);
                    if (k >= 3)
                        ch.peakScore[static_cast<size_t> (k - 2)] = std::max (ch.peakScore[static_cast<size_t> (k - 2)], confidence * 0.35f);
                    if (k <= kNumBins - 4)
                        ch.peakScore[static_cast<size_t> (k + 2)] = std::max (ch.peakScore[static_cast<size_t> (k + 2)], confidence * 0.35f);
                }
            }

            // Temporal persistence smoothing + linear gain boost up to +8.0 dB at 100%
            for (int k = 1; k < kNumBins - 1; ++k)
            {
                const float target = ch.peakScore[static_cast<size_t> (k)];
                float& state = ch.smoothedScore[static_cast<size_t> (k)];
                const float coeff = (target > state) ? attackCoeff : releaseCoeff;
                state += coeff * (target - state);

                if (state > 1.0e-4f)
                {
                    const float boostDb = amount * 8.0f * state;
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
    float activeLowHz = 20.0f;
    float activeHighHz = 250.0f;
    float attackCoeff = 0.45f;
    float releaseCoeff = 0.12f;
};

} // namespace seasoner
