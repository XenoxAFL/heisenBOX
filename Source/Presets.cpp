#include "Presets.h"
#include "Params.h"
#include "BinaryData.h"

namespace hg
{
namespace
{
    struct FactoryPreset
    {
        const char* name;
        const char* category;
        std::vector<std::pair<const char*, float>> values;   // plain (denormalised) values
        const char* seq = nullptr;                             // optional step pattern "trig,reps,pitch,rev;..."
    };

    float len (double samples)      { return map::lengthNormFromSamples (samples); }
    float lenDiv (const char* d)    { return map::divNorm<15> (map::findLengthDiv (d)); }
    float hz (double h)             { return map::rateNormFromHz (h); }
    float rateDiv (const char* d)   { return map::divNorm<14> (map::findRateDiv (d)); }

    // direction: 0 Fwd, 1 Rev, 2 Bounce, 3 Random | filterType: 0 Off, 1 LP, 2 BP, 3 HP
    const std::vector<FactoryPreset>& factory()
    {
        using namespace pid;
        static const std::vector<FactoryPreset> list {
            { "Init", "OTHER", {} },

            { "Downsampler", "LO-FI",
              { { length, len (1) }, { repeats, 4 }, { offset, 400 }, { xfade, 0 } } },
            { "Crunch Hold", "LO-FI",
              { { length, len (3) }, { repeats, 3 }, { offset, 300 }, { xfade, 0 }, { filterType, 1 }, { cutoff, 6500 }, { resonance, 20 } } },
            { "Telephone Grit", "LO-FI",
              { { length, len (2) }, { repeats, 6 }, { offset, 600 }, { xfade, 0 }, { filterType, 2 }, { cutoff, 1400 }, { resonance, 45 } } },

            { "Timestretch 1/2", "STRETCH",
              { { length, len (3000) }, { repeats, 2 }, { offset, 100 }, { xfade, 60 }, { window, 4.0f } } },
            { "Timestretch 1/4", "STRETCH",
              { { length, len (2500) }, { repeats, 4 }, { offset, 100 }, { xfade, 70 }, { window, 6.0f } } },
            { "Tape Rewind", "STRETCH",
              { { length, len (2000) }, { repeats, 1 }, { offset, -100 }, { direction, 1 }, { xfade, 60 }, { window, 3.0f } } },

            { "Octave Up", "PITCH",
              { { length, len (1800) }, { offset, 100 }, { pitch, 12 }, { xfade, 70 } } },
            { "Octave Down", "PITCH",
              { { length, len (3000) }, { offset, 100 }, { pitch, -12 }, { xfade, 70 } } },
            { "Detuned Fifth", "PITCH",
              { { length, len (2200) }, { offset, 100 }, { pitch, 7 }, { xfade, 80 }, { randomize, 12 }, { mix, 50 } } },

            { "Stutter 1/16", "STUTTER",
              { { sync, 1 }, { length, lenDiv ("1/16") }, { repeats, 4 }, { offset, 100 }, { xfade, 6 } } },
            { "Roll 1/32", "STUTTER",
              { { sync, 1 }, { length, lenDiv ("1/32") }, { repeats, 8 }, { offset, 100 }, { xfade, 8 } } },
            { "Reverse Stutter", "STUTTER",
              { { sync, 1 }, { length, lenDiv ("1/8") }, { repeats, 2 }, { offset, 100 }, { direction, 1 }, { xfade, 10 } } },

            { "Bounce", "RHYTHM",
              { { sync, 1 }, { length, lenDiv ("1/8") }, { repeats, 2 }, { offset, 100 }, { direction, 2 }, { xfade, 8 } } },
            { "Gate Chop", "RHYTHM",
              { { sync, 1 }, { length, lenDiv ("1/16") }, { repeats, 1 }, { offset, 100 }, { xfade, 6 },
                { gateDepth, 100 }, { gateRate, rateDiv ("1/16") } } },
            { "Shuffle Beat", "RHYTHM",
              { { sync, 1 }, { length, lenDiv ("1/16") }, { repeats, 2 }, { offset, 100 }, { shuffle, 35 }, { xfade, 6 }, { window, 2.0f } } },

            { "Into The Matrix", "TEXTURE",
              { { length, len (900) }, { repeats, 3 }, { offset, 100 }, { pitchModDepth, 7 }, { pitchModRate, hz (0.4) },
                { shuffle, 30 }, { randomize, 25 }, { xfade, 40 }, { filterType, 2 }, { cutoff, 1800 }, { resonance, 55 },
                { lfoDepth, 60 }, { lfoRate, hz (0.25) } } },
            { "Grain Cloud", "TEXTURE",
              { { length, len (4500) }, { repeats, 1 }, { offset, 50 }, { shuffle, 85 }, { randomize, 45 }, { xfade, 100 }, { window, 5.0f } } },
            { "Reverse Swell", "TEXTURE",
              { { length, len (9000) }, { repeats, 1 }, { offset, 100 }, { direction, 1 }, { xfade, 100 }, { mix, 60 } } },
            { "Wobble Grains", "TEXTURE",
              { { length, len (1500) }, { offset, 100 }, { lenModDepth, 60 }, { lenModRate, hz (0.8) }, { xfade, 50 },
                { filterType, 1 }, { cutoff, 2500 }, { resonance, 35 }, { lfoDepth, 50 }, { lfoRate, hz (1.5) } } },

            // ---- modern cloud presets (shape: 0 Smooth, 1 Perc, 2 Swell, 3 Square | scale: 0 Off, 1 Chr, 2 Maj, 3 Min, 4 Pent, 5 5th, 6 Oct)
            { "Shimmer Cloud", "CLOUD",
              { { length, len (6000) }, { offset, 100 }, { pitch, 12 }, { density, 8 }, { spray, 250 }, { width, 80 },
                { scale, 6 }, { randomize, 20 }, { xfade, 100 }, { feedback, 55 }, { diffusion, 75 }, { mix, 55 } } },
            { "Pentatonic Rain", "CLOUD",
              { { length, len (2500) }, { offset, 100 }, { density, 6 }, { spray, 600 }, { width, 100 }, { randomize, 70 },
                { scale, 4 }, { shape, 1 }, { feedback, 25 }, { diffusion, 40 }, { window, 4.0f }, { mix, 70 } } },
            { "Frozen Choir", "CLOUD",
              { { length, len (8000) }, { offset, 30 }, { density, 10 }, { spray, 1200 }, { width, 100 }, { randomize, 15 },
                { scale, 2 }, { xfade, 100 }, { diffusion, 85 }, { feedback, 35 }, { window, 6.0f } } },
            { "Perc Spray", "CLOUD",
              { { length, len (1200) }, { offset, 100 }, { density, 4 }, { spray, 150 }, { width, 70 }, { shape, 1 }, { xfade, 20 } } },
            { "Swell Pad", "CLOUD",
              { { length, len (9000) }, { offset, 60 }, { density, 6 }, { spray, 400 }, { width, 90 }, { shape, 2 },
                { pitch, -12 }, { scale, 6 }, { diffusion, 60 }, { mix, 65 } } },
            { "Transient Stutter", "STUTTER",
              { { length, len (5000) }, { repeats, 4 }, { offset, 100 }, { xfade, 8 }, { transient, 60 } } },
            { "Feedback Cascade", "TEXTURE",
              { { length, len (3500) }, { offset, 100 }, { pitch, 7 }, { scale, 5 }, { density, 3 }, { width, 60 },
                { feedback, 70 }, { diffusion, 50 }, { filterType, 1 }, { cutoff, 5000 }, { mix, 50 } } },

            // ---- sequencer / modulation showcases (seq: "trig,reps,pitch,rev" per step)
            { "Seq Glitch", "RHYTHM",
              { { sync, 1 }, { length, lenDiv ("1/32") }, { repeats, 2 }, { offset, 100 }, { xfade, 6 }, { seqOn, 1 }, { seqRate, 1 } },
              "1,0,0,0;0,0,0,0;1,4,0,0;0,0,0,0;1,0,12,0;0,0,0,0;1,0,0,1;1,0,0,1;0,0,0,0;1,8,0,0;0,0,0,0;1,0,-12,0;1,2,0,0;0,0,0,0;1,4,7,1;1,8,12,0" },
            { "Seq Reverse Fill", "RHYTHM",
              { { sync, 1 }, { length, lenDiv ("1/16") }, { repeats, 1 }, { offset, 100 }, { xfade, 8 }, { seqOn, 1 }, { seqRate, 1 }, { seqSteps, 3 } },
              "0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;0,0,0,0;1,0,0,1;1,0,0,1;1,2,0,1;1,4,0,1" },
            { "Breathing Cloud", "CLOUD",
              { { length, len (5000) }, { offset, 100 }, { density, 6 }, { spray, 300 }, { width, 80 }, { xfade, 100 }, { diffusion, 50 },
                { lfo1Rate, hz (0.12) }, { "mod1Src", 1 }, { "mod1Dst", 5 }, { "mod1Amt", 70 },
                { "mod2Src", 4 }, { "mod2Dst", 2 }, { "mod2Amt", 15 }, { scale, 4 } } },
            { "MIDI Pitch Grains", "PITCH",
              { { length, len (2500) }, { offset, 100 }, { density, 3 }, { xfade, 70 }, { midiMode, 2 }, { width, 40 } } },
        };
        return list;
    }

    constexpr const char* kExt = ".hgpreset";
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s)
{
    // factory presets embedded from the repository's Presets/ folder (sorted by file name)
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const juce::String file (BinaryData::originalFilenames[i]);
        if (! file.endsWithIgnoreCase (kExt)) continue;
        int size = 0;
        if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
            if (auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (data, size)))
                embedded.push_back ({ xml->getStringAttribute ("name", file.upToLastOccurrenceOf (".", false, false)),
                                      xml->getStringAttribute ("category", "OTHER"), std::move (xml) });
    }
    std::sort (embedded.begin(), embedded.end(), [] (const Embedded& a, const Embedded& b)
               { return a.name.compareIgnoreCase (b.name) < 0; });
}

const juce::StringArray& PresetManager::categories()
{
    static const juce::StringArray c { "CLOUD", "STUTTER", "STRETCH", "PITCH", "LO-FI", "RHYTHM", "TEXTURE", "OTHER" };
    return c;
}

juce::File PresetManager::userDataFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    const auto folder = base.getChildFile (JucePlugin_Manufacturer).getChildFile (JucePlugin_Name);

    // the company was renamed from "Particular Sound" to "Particular-Sound": keep the user's presets
    // and settings by copying the old folder once (the old one stays untouched as a backup)
    static const bool migrated = migrateFolder (base.getChildFile ("Particular Sound").getChildFile (JucePlugin_Name), folder);
    juce::ignoreUnused (migrated);
    return folder;
}

bool PresetManager::migrateFolder (const juce::File& oldFolder, const juce::File& newFolder)
{
    if (newFolder.exists() || ! oldFolder.isDirectory() || oldFolder == newFolder) return false;
    return newFolder.getParentDirectory().createDirectory() && oldFolder.copyDirectoryTo (newFolder);
}

juce::File PresetManager::userPresetFolder()
{
    return userDataFolder().getChildFile ("Presets");
}

int PresetManager::getNumFactory() const { return (int) (factory().size() + embedded.size()); }

juce::Array<PresetInfo> PresetManager::getAllPresets() const
{
    juce::Array<PresetInfo> all;
    for (int i = 0; i < (int) factory().size(); ++i)
        all.add ({ factory()[(size_t) i].name, factory()[(size_t) i].category, true, i, {} });
    for (size_t e = 0; e < embedded.size(); ++e)
        all.add ({ embedded[e].name, embedded[e].category, true, (int) (factory().size() + e), {} });

    juce::Array<PresetInfo> user;
    auto folder = userPresetFolder();
    if (folder.isDirectory())
    {
        for (auto& f : folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExt))
        {
            if (auto xml = juce::XmlDocument::parse (f))
            {
                PresetInfo info;
                info.name      = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
                info.category  = xml->getStringAttribute ("category", "OTHER");
                info.isFactory = false;
                info.file      = f;
                user.add (info);
            }
        }
    }
    std::sort (user.begin(), user.end(), [] (const PresetInfo& a, const PresetInfo& b)
               { return a.name.compareIgnoreCase (b.name) < 0; });
    all.addArray (user);
    return all;
}

void PresetManager::resetToDefaults()
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}

void PresetManager::loadFactory (int index)
{
    const auto& list = factory();
    if (index >= (int) list.size() && index < getNumFactory())
    {
        const auto& e = embedded[(size_t) (index - (int) list.size())];
        if (apvts.undoManager != nullptr) apvts.undoManager->beginNewTransaction ("Load preset");
        applyPresetXml (*e.xml);
        setCurrent (e.name, e.category, false, index);
        return;
    }
    if (! juce::isPositiveAndBelow (index, (int) list.size())) return;
    const auto& fp = list[(size_t) index];
    if (apvts.undoManager != nullptr) apvts.undoManager->beginNewTransaction ("Load preset");

    resetToDefaults();
    for (auto& [id, value] : fp.values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    apvts.state.setProperty ("fx", juce::String(), nullptr);                            // factory presets start dry
    if (fp.seq != nullptr)
    {
        apvts.state.setProperty ("seq", fp.seq, nullptr);
        apvts.state.setProperty ("plocks", juce::String(), nullptr);
    }
    if (onStateLoaded) onStateLoaded();

    setCurrent (fp.name, fp.category, false, index);
}

void PresetManager::load (const PresetInfo& info)
{
    if (info.isFactory) { loadFactory (info.factoryIndex); return; }

    if (auto xml = juce::XmlDocument::parse (info.file))
    {
        if (xml->getChildByName (apvts.state.getType()) == nullptr) return;
        if (apvts.undoManager != nullptr) apvts.undoManager->beginNewTransaction ("Load preset");
        applyPresetXml (*xml);
        setCurrent (info.name, info.category, true, -1);
    }
}

void PresetManager::applyPresetXml (const juce::XmlElement& presetXml)
{
    auto* stateXml = presetXml.getChildByName (apvts.state.getType());
    if (stateXml == nullptr) return;

    resetToDefaults();
    auto tree = juce::ValueTree::fromXml (*stateXml);
    for (auto* p : apvts.processor.getParameters())
    {
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto child = tree.getChildWithProperty ("id", rp->paramID);
            if (child.isValid() && child.hasProperty ("value"))
                rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child["value"]));
        }
    }
    apvts.state.setProperty ("fx", tree.getProperty ("fx", juce::String()), nullptr);   // no FX grid -> dry
    if (tree.hasProperty ("seq"))
    {
        apvts.state.setProperty ("seq", tree["seq"], nullptr);
        apvts.state.setProperty ("plocks", tree.getProperty ("plocks", juce::String()), nullptr);   // locks belong to the pattern
    }
    if (onStateLoaded) onStateLoaded();
}

bool PresetManager::saveUser (const juce::String& name, const juce::String& category)
{
    auto folder = userPresetFolder();
    if (! folder.createDirectory()) return false;

    juce::XmlElement root ("HeisenBoxPreset");
    root.setAttribute ("name", name);
    root.setAttribute ("category", category);
    root.setAttribute ("version", JucePlugin_VersionString);
    if (auto stateXml = apvts.copyState().createXml())
        root.addChildElement (stateXml.release());

    auto file = folder.getChildFile (juce::File::createLegalFileName (name) + kExt);
    if (! root.writeTo (file)) return false;

    setCurrent (name, category, true, -1);
    return true;
}

void PresetManager::step (int delta)
{
    auto all = getAllPresets();
    if (all.isEmpty()) return;

    int idx = 0;
    for (int i = 0; i < all.size(); ++i)
        if (all[i].name == currentName && all[i].isFactory == ! currentIsUser) { idx = i; break; }

    idx = (idx + delta + all.size()) % all.size();
    load (all[idx]);
}

void PresetManager::setCurrent (const juce::String& name, const juce::String& category, bool user, int factoryIdx)
{
    currentName = name;
    currentCategory = category;
    currentIsUser = user;
    currentFactory = factoryIdx;
    sendChangeMessage();
}
} // namespace hg
