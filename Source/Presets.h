#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace hg
{
struct PresetInfo
{
    juce::String name, category;
    bool isFactory = true;
    int factoryIndex = -1;
    juce::File file;
};

class PresetManager : public juce::ChangeBroadcaster
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    static const juce::StringArray& categories();
    static juce::File userPresetFolder();
    /** <app data>/<company>/<product>; copies the folder of the old company spelling on first use. */
    static juce::File userDataFolder();
    /** Copies `oldFolder` to `newFolder` if only the old one exists. Returns true if it copied. */
    static bool migrateFolder (const juce::File& oldFolder, const juce::File& newFolder);

    int getNumFactory() const;
    juce::Array<PresetInfo> getAllPresets() const;   // factory first, then user (sorted)

    void loadFactory (int index);
    void load (const PresetInfo& info);
    bool saveUser (const juce::String& name, const juce::String& category);
    void step (int delta);                             // prev/next over the full list

    juce::String getCurrentName() const     { return currentName; }
    juce::String getCurrentCategory() const { return currentCategory; }
    bool isCurrentUser() const              { return currentIsUser; }
    int  getCurrentFactoryIndex() const     { return currentFactory; }

    // used by state save/restore
    void setCurrent (const juce::String& name, const juce::String& category, bool user, int factoryIdx);

    std::function<void()> onStateLoaded;   // e.g. to refresh non-parameter state (sequencer pattern)

private:
    void resetToDefaults();
    void applyPresetXml (const juce::XmlElement& presetXml);   // parameters + sequencer pattern

    struct Embedded { juce::String name, category; std::unique_ptr<juce::XmlElement> xml; };
    std::vector<Embedded> embedded;                            // factory presets from Presets/*.hgpreset
    juce::AudioProcessorValueTreeState& apvts;
    juce::String currentName { "Init" }, currentCategory { "OTHER" };
    bool currentIsUser = false;
    int currentFactory = 0;
};
} // namespace hg
