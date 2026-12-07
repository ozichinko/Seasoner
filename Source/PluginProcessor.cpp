#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

SeasonerAudioProcessor::SeasonerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    seasonParam     = apvts.getRawParameterValue (kParamSeason);
    boostParam      = apvts.getRawParameterValue (kParamBoost);
    saturationParam = apvts.getRawParameterValue (kParamSaturation);
    sparkleParam    = apvts.getRawParameterValue (kParamSparkle);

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

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamBoost, 1 },
        "Boost",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentFormat)));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamSaturation, 1 },
        "Saturation",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentFormat)));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamSparkle, 1 },
        "Sparkle",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentFormat)));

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
    outsideGainDbSmoothed.reset (sampleRate, 0.020);
    outsideGainDbSmoothed.setCurrentAndTargetValue (0.0f);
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

    const int seasonIdx    = static_cast<int> (std::lround (seasonParam->load()));
    const float boostPct   = boostParam->load();
    const float satPct     = saturationParam->load();
    const float sparklePct = sparkleParam->load();

    crossover.setActiveSeason (seasonIdx);
    saturator.setAmount (satPct * 0.01f);
    sparkle.setSeason (seasonIdx);
    sparkle.setAmount (sparklePct * 0.01f);

    // Boost curve:
    // 0-70%: selected band rises 0 -> +5 dB, outside stays 0 dB
    // 70-100%: selected band stays +5 dB, outside drops 0 -> -6 dB
    const float b = juce::jlimit (0.0f, 1.0f, boostPct * 0.01f);
    float targetBandDb = 0.0f;
    float targetOutsideDb = 0.0f;
    if (b <= 0.70f)
    {
        targetBandDb = (b / 0.70f) * 5.0f;
        targetOutsideDb = 0.0f;
    }
    else
    {
        targetBandDb = 5.0f;
        targetOutsideDb = -6.0f * ((b - 0.70f) / 0.30f);
    }

    bandGainDbSmoothed.setTargetValue (targetBandDb);
    outsideGainDbSmoothed.setTargetValue (targetOutsideDb);

    const bool allControlsZero = (boostPct <= 0.01f && satPct <= 0.01f && sparklePct <= 0.01f)
                                 && ! bandGainDbSmoothed.isSmoothing()
                                 && ! outsideGainDbSmoothed.isSmoothing();

    // Process in chunks bounded by preparedBlockSize so we never allocate on the audio thread
    int offset = 0;
    while (offset < totalSamples)
    {
        const int chunkSamples = std::min (preparedBlockSize, totalSamples - offset);

        juce::AudioBuffer<float> chunkView (buffer.getArrayOfWritePointers(), numChannels, offset, chunkSamples);
        juce::AudioBuffer<float> selView (selectedBuffer.getArrayOfWritePointers(), numChannels, 0, chunkSamples);
        juce::AudioBuffer<float> outView (outsideBuffer.getArrayOfWritePointers(), numChannels, 0, chunkSamples);
        juce::AudioBuffer<float> dryView (alignedInputBuffer.getArrayOfWritePointers(), numChannels, 0, chunkSamples);

        // 1. Time-align dry input for perceived loudness comparison
        dryInputDelay.processBlock (chunkView, dryView);

        // 2. Split signal into selected band and outside band
        crossover.processBlock (chunkView, selView, outView);

        // 3. Keep outside band sample-aligned with Sparkle STFT latency
        outsideDelay.processBlock (outView, outView);

        // 4. Apply oversampled saturation and harmonic peak sparkle to selected band only
        saturator.processBlock (selView);
        sparkle.processBlock (selView);

        // 5. Apply smoothed Boost gains and recombine bands
        for (int s = 0; s < chunkSamples; ++s)
        {
            const float bandLin = std::pow (10.0f, bandGainDbSmoothed.getNextValue() * 0.05f);
            const float outLin  = std::pow (10.0f, outsideGainDbSmoothed.getNextValue() * 0.05f);

            for (int c = 0; c < numChannels; ++c)
            {
                const float combined = selView.getSample (c, s) * bandLin
                                     + outView.getSample (c, s) * outLin;
                chunkView.setSample (c, s, combined);
            }
        }

        // 6. Smooth perceived-loudness Auto Gain (gated against silence/noise, +/-12 dB)
        autoGain.processBlock (dryView, chunkView, allControlsZero);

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
