#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <vector>

namespace seasoner
{

/**
 * Manages saving and loading Seasoner presets (.seasoner XML files) in
 * Documents/Seasoner/Presets and cycling through saved presets.
 */
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state)
        : apvts (state)
    {
        presetsDir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                         .getChildFile ("Seasoner")
                         .getChildFile ("Presets");
        presetsDir.createDirectory();
        refreshPresetList();
    }

    const juce::File& getPresetsDirectory() const noexcept { return presetsDir; }
    const juce::String& getCurrentPresetName() const noexcept { return currentPresetName; }

    void refreshPresetList()
    {
        presetFiles.clear();
        if (! presetsDir.isDirectory())
            return;

        auto found = presetsDir.findChildFiles (juce::File::findFiles, false, "*.seasoner;*.xml");
        found.sort();
        for (const auto& f : found)
            presetFiles.push_back (f);
    }

    const std::vector<juce::File>& getPresetFiles() const noexcept { return presetFiles; }

    bool savePresetToFile (const juce::File& targetFile)
    {
        auto file = targetFile.hasFileExtension (".seasoner;.xml")
                        ? targetFile
                        : targetFile.withFileExtension (".seasoner");

        file.getParentDirectory().createDirectory();

        auto state = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml (state.createXml());
        if (xml == nullptr)
            return false;

        xml->setAttribute ("presetName", file.getFileNameWithoutExtension());
        if (! xml->writeTo (file))
            return false;

        currentPresetName = file.getFileNameWithoutExtension();
        refreshPresetList();
        return true;
    }

    bool loadPresetFromFile (const juce::File& file)
    {
        if (! file.existsAsFile())
            return false;

        std::unique_ptr<juce::XmlElement> xml (juce::XmlDocument::parse (file));
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
            return false;

        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        currentPresetName = file.getFileNameWithoutExtension();
        refreshPresetList();
        return true;
    }

    void resetToDefault()
    {
        for (auto* param : apvts.processor.getParameters())
        {
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                ranged->setValueNotifyingHost (ranged->getDefaultValue());
        }
        currentPresetName = "Default";
    }

    void loadRelativePreset (int delta)
    {
        refreshPresetList();
        if (presetFiles.empty())
            return;

        int currentIndex = -1;
        for (size_t i = 0; i < presetFiles.size(); ++i)
        {
            if (presetFiles[i].getFileNameWithoutExtension() == currentPresetName)
            {
                currentIndex = static_cast<int> (i);
                break;
            }
        }

        const int count = static_cast<int> (presetFiles.size());
        int nextIndex = 0;
        if (currentIndex < 0)
            nextIndex = (delta >= 0) ? 0 : (count - 1);
        else
            nextIndex = (currentIndex + delta + count) % count;

        loadPresetFromFile (presetFiles[static_cast<size_t> (nextIndex)]);
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::File presetsDir;
    std::vector<juce::File> presetFiles;
    juce::String currentPresetName { "Default" };
};

} // namespace seasoner
