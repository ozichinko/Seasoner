#pragma once

#include "dsp/AutoGain.h"
#include "dsp/CrossoverBank.h"
#include "dsp/Saturator.h"
#include "dsp/SeasonConfig.h"
#include "dsp/SparkleProcessor.h"
#include "PresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>

class SeasonerAudioProcessor final : public juce::AudioProcessor
{
public:
    SeasonerAudioProcessor();
    ~SeasonerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    seasoner::PresetManager& getPresetManager() noexcept { return presetManager; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static constexpr const char* kParamSeason     = "season";
    static constexpr const char* kParamFilter     = "filter";
    static constexpr const char* kParamBoost      = "boost";
    static constexpr const char* kParamSparkle    = "sparkle";
    static constexpr const char* kParamSaturation = "saturation";
    static constexpr const char* kParamSatMode    = "satMode";
    static constexpr const char* kParamAutoGain   = "autoGain";
    static constexpr const char* kParamOutputGain = "outputGain";

    static constexpr std::array<const char*, 4> kParamLowHz {{
        "winterLow", "autumnLow", "springLow", "summerLow"
    }};
    static constexpr std::array<const char*, 4> kParamHighHz {{
        "winterHigh", "autumnHigh", "springHigh", "summerHigh"
    }};

private:
    struct FixedDelayLine
    {
        void prepare (int numChannels, int delaySamples)
        {
            delay = std::max (0, delaySamples);
            const int bufLen = delay + 1;
            buffers.assign (static_cast<size_t> (std::max (1, numChannels)),
                            std::vector<float> (static_cast<size_t> (bufLen), 0.0f));
            writePos = 0;
        }

        void reset()
        {
            for (auto& ch : buffers)
                std::fill (ch.begin(), ch.end(), 0.0f);
            writePos = 0;
        }

        void processBlock (const juce::AudioBuffer<float>& src, juce::AudioBuffer<float>& dst) noexcept
        {
            const int numSamples = src.getNumSamples();
            const int numChannels = std::min ({ src.getNumChannels(), dst.getNumChannels(), static_cast<int> (buffers.size()) });
            if (numSamples == 0 || numChannels == 0)
                return;

            if (delay == 0)
            {
                for (int c = 0; c < numChannels; ++c)
                    dst.copyFrom (c, 0, src, c, 0, numSamples);
                return;
            }

            const int bufLen = delay + 1;
            for (int s = 0; s < numSamples; ++s)
            {
                const int readPos = (writePos - delay + bufLen) % bufLen;
                for (int c = 0; c < numChannels; ++c)
                {
                    auto& ring = buffers[static_cast<size_t> (c)];
                    const float inSample = src.getSample (c, s);
                    ring[static_cast<size_t> (writePos)] = inSample;
                    dst.setSample (c, s, ring[static_cast<size_t> (readPos)]);
                }
                writePos = (writePos + 1) % bufLen;
            }
        }

        int delay = 0;
        int writePos = 0;
        std::vector<std::vector<float>> buffers;
    };

    juce::AudioProcessorValueTreeState apvts;
    seasoner::PresetManager presetManager;

    std::atomic<float>* seasonParam     = nullptr;
    std::atomic<float>* filterParam     = nullptr;
    std::atomic<float>* boostParam      = nullptr;
    std::atomic<float>* sparkleParam    = nullptr;
    std::atomic<float>* saturationParam = nullptr;
    std::atomic<float>* satModeParam    = nullptr;
    std::atomic<float>* autoGainParam   = nullptr;
    std::atomic<float>* outputGainParam = nullptr;

    std::array<std::atomic<float>*, 4> lowHzParams {};
    std::array<std::atomic<float>*, 4> highHzParams {};

    seasoner::CrossoverBank crossover;
    seasoner::Saturator saturator;
    seasoner::SparkleProcessor sparkle;
    seasoner::AutoGain autoGain;

    FixedDelayLine dryInputDelay;
    FixedDelayLine outsideDelay;

    juce::AudioBuffer<float> selectedBuffer;
    juce::AudioBuffer<float> outsideBuffer;
    juce::AudioBuffer<float> alignedInputBuffer;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bandGainDbSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outsideBoostDbSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outsideFilterLinSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> wetMixSmoothed;

    int preparedBlockSize = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeasonerAudioProcessor)
};
