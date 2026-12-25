#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

SeasonerAudioProcessor::SeasonerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout()),
      presetManager (apvts)
{
    seasonParam     = apvts.getRawParameterValue (kParamSeason);
    filterParam     = apvts.getRawParameterValue (kParamFilter);
    boostParam      = apvts.getRawParameterValue (kParamBoost);
    sparkleParam    = apvts.getRawParameterValue (kParamSparkle);
    saturationParam = apvts.getRawParameterValue (kParamSaturation);
    satModeParam    = apvts.getRawParameterValue (kParamSatMode);
    autoGainParam   = apvts.getRawParameterValue (kParamAutoGain);
    outputGainParam = apvts.getRawParameterValue (kParamOutputGain);

    for (size_t i = 0; i < 4; ++i)
    {
        lowHzParams[i]  = apvts.getRawParameterValue (kParamLowHz[i]);
        highHzParams[i] = apvts.getRawParameterValue (kParamHighHz[i]);
    }

    setLatencySamples (seasoner::SparkleProcessor::kLatencySamples);
}

juce::AudioProcessorValueTreeState::ParameterLayout SeasonerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kParamSeason, 1 },
        "Season",
        juce::StringArray { "Winter", "Autumn", "Spring", "Summer" },
        0));

    auto percentFormat = [] (float value, int) {
        return juce::String (juce::roundToInt (value)) + "%";
    };

    auto hzFormat = [] (float value, int) {
        return juce::String (juce::roundToInt (value)) + " Hz";
    };

    auto dbFormat = [] (float value, int) {
        return juce::String (value, 1) + " dB";
    };

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamFilter, 1 },
        "Filter",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentFormat)));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamBoost, 1 },
        "Boost",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentFormat)));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamSparkle, 1 },
        "Sparkle",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentFormat)));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamSaturation, 1 },
        "Saturation",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentFormat)));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kParamSatMode, 1 },
        "Saturation Mode",
        juce::StringArray { "Soft", "Tube" },
        0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { kParamAutoGain, 1 },
        "Auto Gain",
        true));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamOutputGain, 1 },
        "Output Gain",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (dbFormat)));

    for (size_t i = 0; i < 4; ++i)
    {
        const auto& info = seasoner::kSeasons[i];
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { kParamLowHz[i], 1 },
            juce::String (info.name) + " Low Hz",
            juce::NormalisableRange<float> (info.lowMinHz, info.lowMaxHz, 1.0f),
            info.defaultLowHz,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (hzFormat)));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { kParamHighHz[i], 1 },
            juce::String (info.name) + " High Hz",
            juce::NormalisableRange<float> (info.highMinHz, info.highMaxHz, 1.0f),
            info.defaultHighHz,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (hzFormat)));
    }

    return { params.begin(), params.end() };
}

const juce::String SeasonerAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool SeasonerAudioProcessor::acceptsMidi() const  { return false; }
bool SeasonerAudioProcessor::producesMidi() const { return false; }
bool SeasonerAudioProcessor::isMidiEffect() const { return false; }

double SeasonerAudioProcessor::getTailLengthSeconds() const
{
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    return static_cast<double> (seasoner::SparkleProcessor::kLatencySamples) / sr;
}

int SeasonerAudioProcessor::getNumPrograms()    { return 1; }
int SeasonerAudioProcessor::getCurrentProgram() { return 0; }
void SeasonerAudioProcessor::setCurrentProgram (int) {}
const juce::String SeasonerAudioProcessor::getProgramName (int) { return {}; }
void SeasonerAudioProcessor::changeProgramName (int, const juce::String&) {}

bool SeasonerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void SeasonerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numChannels = std::max (1, std::max (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    preparedBlockSize = std::max (64, samplesPerBlock);

    const int seasonIdx = juce::jlimit (0, 3, static_cast<int> (std::lround (seasonParam->load())));
    crossover.setBand (seasonIdx,
                       lowHzParams[static_cast<size_t> (seasonIdx)]->load(),
                       highHzParams[static_cast<size_t> (seasonIdx)]->load());

    crossover.prepare (sampleRate, numChannels);
    saturator.prepare (sampleRate, preparedBlockSize, numChannels);
    sparkle.prepare (sampleRate, numChannels);
    autoGain.prepare (sampleRate, numChannels);

    const int sparkleLatency = sparkle.getLatencySamples();
    dryInputDelay.prepare (numChannels, sparkleLatency);
    outsideDelay.prepare (numChannels, sparkleLatency);
    setLatencySamples (sparkleLatency);

    selectedBuffer.setSize (numChannels, preparedBlockSize, false, true, true);
    outsideBuffer.setSize (numChannels, preparedBlockSize, false, true, true);
    alignedInputBuffer.setSize (numChannels, preparedBlockSize, false, true, true);

    bandGainDbSmoothed.reset (sampleRate, 0.020);
    bandGainDbSmoothed.setCurrentAndTargetValue (0.0f);
    outsideBoostDbSmoothed.reset (sampleRate, 0.020);
    outsideBoostDbSmoothed.setCurrentAndTargetValue (0.0f);
    outsideFilterLinSmoothed.reset (sampleRate, 0.020);
    outsideFilterLinSmoothed.setCurrentAndTargetValue (1.0f);
    wetMixSmoothed.reset (sampleRate, 0.020);
    wetMixSmoothed.setCurrentAndTargetValue (0.0f);
}

void SeasonerAudioProcessor::releaseResources()
{
    crossover.reset();
    saturator.reset();
    sparkle.reset();
    autoGain.reset();
    dryInputDelay.reset();
    outsideDelay.reset();
}

void SeasonerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    const int numChannels = std::min ({
        totalNumInputChannels,
        totalNumOutputChannels,
        buffer.getNumChannels(),
        selectedBuffer.getNumChannels()
    });
    const int totalSamples = buffer.getNumSamples();
    if (numChannels <= 0 || totalSamples <= 0 || preparedBlockSize <= 0)
        return;

    const int seasonIdx      = juce::jlimit (0, 3, static_cast<int> (std::lround (seasonParam->load())));
    const float activeLowHz  = lowHzParams[static_cast<size_t> (seasonIdx)]->load();
    const float activeHighHz = highHzParams[static_cast<size_t> (seasonIdx)]->load();

    const float filterPct  = filterParam->load();
    const float boostPct   = boostParam->load();
    const float sparklePct = sparkleParam->load();
    const float satPct     = saturationParam->load();
    const int satMode      = static_cast<int> (std::lround (satModeParam->load()));
    const bool autoGainOn  = autoGainParam->load() >= 0.5f;
    const float manualDb   = outputGainParam->load();

    crossover.setBand (seasonIdx, activeLowHz, activeHighHz);
    crossover.setSteepFilterAmount (filterPct * 0.01f);

    saturator.setAmount (satPct * 0.01f);
    saturator.setMode (satMode);

    sparkle.setFrequencyRange (activeLowHz, activeHighHz);
    sparkle.setAmount (sparklePct * 0.01f);

    // Boost curve:
    // 0-70%: selected band rises 0 -> +5 dB, outside stays 0 dB
    // 70-100%: selected band stays +5 dB, outside drops 0 -> -6 dB
    const float b = juce::jlimit (0.0f, 1.0f, boostPct * 0.01f);
    float targetBandDb = 0.0f;
    float targetOutsideBoostDb = 0.0f;
    if (b <= 0.70f)
    {
        targetBandDb = (b / 0.70f) * 5.0f;
        targetOutsideBoostDb = 0.0f;
    }
    else
    {
        targetBandDb = 5.0f;
        targetOutsideBoostDb = -6.0f * ((b - 0.70f) / 0.30f);
    }

    // Filter curve on outside frequencies:
    // 0% -> 1.0 (0 dB); 0..95% -> smooth -36 dB taper; 95..100% -> fades cleanly to 0.0
    const float f = juce::jlimit (0.0f, 1.0f, filterPct * 0.01f);
    const float filterDb = -36.0f * juce::jlimit (0.0f, 1.0f, f / 0.95f);
    const float filterTail = juce::jlimit (0.0f, 1.0f, (1.0f - f) / 0.05f);
    const float targetOutsideFilterLin = (f >= 0.999f) ? 0.0f : std::pow (10.0f, filterDb * 0.05f) * filterTail;

    bandGainDbSmoothed.setTargetValue (targetBandDb);
    outsideBoostDbSmoothed.setTargetValue (targetOutsideBoostDb);
    outsideFilterLinSmoothed.setTargetValue (targetOutsideFilterLin);

    const bool anyProcessingActive = (filterPct > 0.01f || boostPct > 0.01f || sparklePct > 0.01f || satPct > 0.01f);
    wetMixSmoothed.setTargetValue (anyProcessingActive ? 1.0f : 0.0f);

    const bool allControlsZero = (! anyProcessingActive)
                                 && ! wetMixSmoothed.isSmoothing()
                                 && ! bandGainDbSmoothed.isSmoothing()
                                 && ! outsideBoostDbSmoothed.isSmoothing()
                                 && ! outsideFilterLinSmoothed.isSmoothing();

    int offset = 0;
    while (offset < totalSamples)
    {
        const int chunkSamples = std::min (preparedBlockSize, totalSamples - offset);

        juce::AudioBuffer<float> chunkView (buffer.getArrayOfWritePointers(), numChannels, offset, chunkSamples);
        juce::AudioBuffer<float> selView (selectedBuffer.getArrayOfWritePointers(), numChannels, 0, chunkSamples);
        juce::AudioBuffer<float> outView (outsideBuffer.getArrayOfWritePointers(), numChannels, 0, chunkSamples);
        juce::AudioBuffer<float> dryView (alignedInputBuffer.getArrayOfWritePointers(), numChannels, 0, chunkSamples);

        // 1. Time-align dry input (zero phase shift for true 0 dB bypass and loudness matching)
        dryInputDelay.processBlock (chunkView, dryView);

        // 2. Split signal dynamically into [lowHz..highHz] and outside
        crossover.processBlock (chunkView, selView, outView);

        // 3. Keep outside band sample-aligned with Sparkle STFT latency
        outsideDelay.processBlock (outView, outView);

        // 4. Process selected band with oversampled Saturation and STFT Sparkle
        saturator.processBlock (selView);
        sparkle.processBlock (selView);

        // 5. Recombine with smoothed Filter + Boost gains and true dry-bypass crossfade
        for (int s = 0; s < chunkSamples; ++s)
        {
            const float bandLin = std::pow (10.0f, bandGainDbSmoothed.getNextValue() * 0.05f);
            const float outBoostLin = std::pow (10.0f, outsideBoostDbSmoothed.getNextValue() * 0.05f);
            const float outFilterLin = outsideFilterLinSmoothed.getNextValue();
            const float totalOutLin = outBoostLin * outFilterLin;
            const float wetMix = wetMixSmoothed.getNextValue();

            for (int c = 0; c < numChannels; ++c)
            {
                const float dry = dryView.getSample (c, s);
                const float processed = selView.getSample (c, s) * bandLin
                                      + outView.getSample (c, s) * totalOutLin;
                chunkView.setSample (c, s, dry + wetMix * (processed - dry));
            }
        }

        // 6. Auto Gain (or manual Output Gain when Auto Gain is OFF)
        autoGain.processBlock (dryView, chunkView, autoGainOn, manualDb, allControlsZero);

        offset += chunkSamples;
    }
}

bool SeasonerAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* SeasonerAudioProcessor::createEditor()
{
    return new SeasonerAudioProcessorEditor (*this);
}

void SeasonerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void SeasonerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SeasonerAudioProcessor();
}
