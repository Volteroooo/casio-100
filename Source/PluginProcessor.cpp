#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "NoteParser.h"

#include <BinaryData.h>   // brzmienia wkompilowane w wtyczkę (folder Samples/)

#include <algorithm>
#include <map>

namespace
{
    constexpr int kNumVoices = 16;

    juce::String timeToText (float seconds, int)
    {
        if (seconds < 1.0f)
            return juce::String (juce::roundToInt (seconds * 1000.0f)) + " ms";

        return juce::String (seconds, 2) + " s";
    }

    float textToTime (const juce::String& text)
    {
        const auto value = text.getFloatValue();
        return text.containsIgnoreCase ("ms") ? value / 1000.0f : value;
    }

    juce::String frequencyToText (float hz, int)
    {
        if (hz >= 1000.0f)
            return juce::String (hz / 1000.0f, 1) + " kHz";

        return juce::String (juce::roundToInt (hz)) + " Hz";
    }

    float textToFrequency (const juce::String& text)
    {
        const auto value = text.getFloatValue();
        return text.containsIgnoreCase ("k") ? value * 1000.0f : value;
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout PocketKeysProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { idGain, 1 }, "Gain",
        NormalisableRange<float> (-36.0f, 6.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { idAttack, 1 }, "Attack",
        NormalisableRange<float> (0.001f, 2.0f, 0.0f, 0.3f), 0.003f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction (timeToText)
            .withValueFromStringFunction (textToTime)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { idRelease, 1 }, "Release",
        NormalisableRange<float> (0.01f, 5.0f, 0.0f, 0.4f), 0.25f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction (timeToText)
            .withValueFromStringFunction (textToTime)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { idCutoff, 1 }, "Filter",
        NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.3f), 20000.0f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction (frequencyToText)
            .withValueFromStringFunction (textToFrequency)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { idResonance, 1 }, "Resonance",
        NormalisableRange<float> (0.3f, 8.0f, 0.01f, 0.5f), 0.707f));

    return layout;
}

//==============================================================================
PocketKeysProcessor::PocketKeysProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout())
{
    gainParam      = apvts.getRawParameterValue (idGain);
    attackParam    = apvts.getRawParameterValue (idAttack);
    releaseParam   = apvts.getRawParameterValue (idRelease);
    cutoffParam    = apvts.getRawParameterValue (idCutoff);
    resonanceParam = apvts.getRawParameterValue (idResonance);

    formatManager.registerBasicFormats();

    for (int i = 0; i < kNumVoices; ++i)
        synth.addVoice (new juce::SamplerVoice());

    buildEmbeddedPatches();
    rescanUserPatches();

    const auto list = getPatchList();
    if (! list.empty())
        requestPatch (list.front().name, true);   // pierwsze brzmienie od razu gotowe
}

PocketKeysProcessor::~PocketKeysProcessor()
{
    loader.removeAllJobs (true, 20000);
}

//==============================================================================
void PocketKeysProcessor::normaliseSamples (PatchInfo& patch)
{
    auto& s = patch.samples;

    std::stable_sort (s.begin(), s.end(), [] (const SampleRef& a, const SampleRef& b)
    {
        if (a.note != b.note)
            return a.note < b.note;

        return a.name.compareNatural (b.name) < 0;
    });

    // dwie próbki na tej samej nucie -> zostaje pierwsza
    s.erase (std::unique (s.begin(), s.end(), [] (const SampleRef& a, const SampleRef& b)
                          { return a.note == b.note; }),
             s.end());
}

void PocketKeysProcessor::buildEmbeddedPatches()
{
    // Pliki są wkompilowane pod nazwami "<Brzmienie>__<plik>", np. "Organy__KEYS_036.wav".
    std::map<juce::String, PatchInfo> grouped;

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const char* resourceName = BinaryData::namedResourceList[i];

        int size = 0;
        const char* data = BinaryData::getNamedResource (resourceName, size);
        const auto originalName = juce::String::fromUTF8 (BinaryData::getNamedResourceOriginalFilename (resourceName));

        if (data == nullptr || size <= 0)
            continue;

        juce::String patchName = "Default";
        juce::String fileName = originalName;

        const int separator = originalName.indexOf ("__");
        if (separator > 0)
        {
            patchName = originalName.substring (0, separator);
            fileName = originalName.substring (separator + 2);
        }

        const int note = NoteParser::fromFilename (fileName);

        if (note < 0)
        {
            DBG ("Pominięto plik (nie rozpoznano nuty w nazwie): " << originalName);
            continue;
        }

        SampleRef ref;
        ref.note = note;
        ref.name = fileName;
        ref.data = data;
        ref.size = size;

        auto& patch = grouped[patchName];
        patch.name = patchName;
        patch.samples.push_back (std::move (ref));
    }

    std::vector<PatchInfo> result;

    for (auto& entry : grouped)
    {
        normaliseSamples (entry.second);

        if (! entry.second.samples.empty())
            result.push_back (std::move (entry.second));
    }

    std::sort (result.begin(), result.end(), [] (const PatchInfo& a, const PatchInfo& b)
               { return a.name.compareNatural (b.name) < 0; });

    const juce::ScopedLock sl (patchLock);
    embeddedPatches = std::move (result);
}

juce::File PocketKeysProcessor::getUserSoundsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Student Audio")
               .getChildFile ("Pocket Keys")
               .getChildFile ("Sounds");
}

std::vector<PocketKeysProcessor::PatchInfo> PocketKeysProcessor::scanUserPatches() const
{
    std::vector<PatchInfo> result;

    const auto root = getUserSoundsFolder();
    if (! root.isDirectory())
        return result;

    auto folders = root.findChildFiles (juce::File::findDirectories, false);

    for (const auto& folder : folders)
    {
        PatchInfo patch;
        patch.name = folder.getFileName();
        patch.isUserPatch = true;

        for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.wav;*.flac;*.aif;*.aiff"))
        {
            const int note = NoteParser::fromFilename (file.getFileName());

            if (note < 0)
                continue;

            SampleRef ref;
            ref.note = note;
            ref.name = file.getFileName();
            ref.file = file;
            patch.samples.push_back (std::move (ref));
        }

        normaliseSamples (patch);

        if (! patch.samples.empty())
            result.push_back (std::move (patch));
    }

    std::sort (result.begin(), result.end(), [] (const PatchInfo& a, const PatchInfo& b)
               { return a.name.compareNatural (b.name) < 0; });

    return result;
}

bool PocketKeysProcessor::rescanUserPatches()
{
    auto fresh = scanUserPatches();

    const juce::ScopedLock sl (patchLock);

    // nazwa brzmienia użytkownika nie może powtarzać nazwy wkompilowanego
    for (auto& patch : fresh)
        for (;;)
        {
            const bool clash = std::any_of (embeddedPatches.begin(), embeddedPatches.end(),
                                            [&] (const PatchInfo& e) { return e.name == patch.name; });
            if (! clash)
                break;

            patch.name += " (user)";
        }

    bool same = fresh.size() == userPatches.size();

    for (size_t i = 0; same && i < fresh.size(); ++i)
        same = fresh[i].name == userPatches[i].name
               && fresh[i].samples.size() == userPatches[i].samples.size();

    if (same)
        return false;

    userPatches = std::move (fresh);
    return true;
}

std::vector<PocketKeysProcessor::PatchEntry> PocketKeysProcessor::getPatchList() const
{
    std::vector<PatchEntry> list;
    const juce::ScopedLock sl (patchLock);

    for (auto& p : embeddedPatches)
        list.push_back ({ p.name, false });

    for (auto& p : userPatches)
        list.push_back ({ p.name, true });

    return list;
}

bool PocketKeysProcessor::findPatch (const juce::String& name, PatchInfo& result) const
{
    const juce::ScopedLock sl (patchLock);

    for (auto* group : { &embeddedPatches, &userPatches })
        for (auto& p : *group)
            if (p.name == name)
            {
                result = p;
                return true;
            }

    return false;
}

juce::String PocketKeysProcessor::getCurrentPatchName() const
{
    const juce::ScopedLock sl (patchLock);
    return currentPatchName;
}

//==============================================================================
bool PocketKeysProcessor::requestPatch (const juce::String& name, bool synchronous)
{
    PatchInfo info;

    if (! findPatch (name, info))
        return false;

    {
        const juce::ScopedLock sl (patchLock);
        requestedPatchName = name;
    }

    const int ticket = ++latestTicket;
    ++pendingLoads;

    if (synchronous)
    {
        loadPatch (info, ticket);
        --pendingLoads;
    }
    else
    {
        loader.addJob ([this, info = std::move (info), ticket]
                       {
                           loadPatch (info, ticket);
                           --pendingLoads;
                       });
    }

    return true;
}

void PocketKeysProcessor::loadPatch (const PatchInfo& patch, int ticket)
{
    struct Opened
    {
        int note;
        juce::String name;
        std::unique_ptr<juce::AudioFormatReader> reader;
    };

    std::vector<Opened> opened;

    for (const auto& sample : patch.samples)
    {
        if (ticket != latestTicket.load())
            return;   // w międzyczasie wybrano inne brzmienie

        std::unique_ptr<juce::InputStream> stream;

        if (sample.data != nullptr)
            stream = std::make_unique<juce::MemoryInputStream> (sample.data, (size_t) sample.size, false);
        else
            stream = sample.file.createInputStream();

        if (stream == nullptr)
            continue;

        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (std::move (stream)));

        if (reader == nullptr)
        {
            DBG ("Nie udało się odczytać pliku: " << sample.name);
            continue;
        }

        opened.push_back ({ sample.note, sample.name, std::move (reader) });
    }

    // Każda próbka obejmuje swoją nutę i nuty sąsiednie do połowy odległości
    // od następnej próbki (działa też, gdy nagrałeś co 2-3 półtony).
    juce::ReferenceCountedArray<juce::SynthesiserSound> newSounds;

    for (size_t i = 0; i < opened.size(); ++i)
    {
        if (ticket != latestTicket.load())
            return;

        const int note  = opened[i].note;
        const int lower = (i == 0) ? 0 : (opened[i - 1].note + note) / 2 + 1;
        const int upper = (i + 1 == opened.size()) ? 127 : (note + opened[i + 1].note) / 2;

        juce::BigInteger range;
        range.setRange (lower, upper - lower + 1, true);

        newSounds.add (new juce::SamplerSound (opened[i].name, *opened[i].reader, range, note,
                                               0.003,   // attack (s) - nadpisywane parametrem
                                               0.25,    // release (s) - nadpisywane parametrem
                                               30.0));  // maks. długość próbki (s)
    }

    if (ticket != latestTicket.load())
        return;

    // Podmiana brzmienia. Nuty, które już grają, wybrzmiewają starym brzmieniem.
    synth.clearSounds();

    for (auto* sound : newSounds)
        synth.addSound (sound);

    envelopeDirty = true;
    numLoadedSamples = (int) opened.size();
    lowestNote  = opened.empty() ? -1 : opened.front().note;
    highestNote = opened.empty() ? -1 : opened.back().note;

    const juce::ScopedLock sl (patchLock);
    currentPatchName = patch.name;
}

//==============================================================================
void PocketKeysProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    synth.setCurrentPlaybackSampleRate (sampleRate);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    filter.prepare (spec);
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    filter.reset();

    gainSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainParam->load()));

    cutoffSmoothed.reset (sampleRate, 0.03);
    cutoffSmoothed.setCurrentAndTargetValue (std::min (cutoffParam->load(), (float) (sampleRate * 0.45)));

    resonanceSmoothed.reset (sampleRate, 0.03);
    resonanceSmoothed.setCurrentAndTargetValue (resonanceParam->load());

    lastAttack = lastRelease = -1.0f;   // wymusza ustawienie obwiedni
    envelopeDirty = true;
}

bool PocketKeysProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void PocketKeysProcessor::updateEnvelopeIfNeeded (float attackSeconds, float releaseSeconds)
{
    const bool dirty = envelopeDirty.exchange (false);

    if (! dirty && juce::exactlyEqual (attackSeconds, lastAttack) && juce::exactlyEqual (releaseSeconds, lastRelease))
        return;

    lastAttack  = attackSeconds;
    lastRelease = releaseSeconds;

    const juce::ADSR::Parameters params { attackSeconds, 0.0f, 1.0f, releaseSeconds };

    for (int i = 0; i < synth.getNumSounds(); ++i)
        if (auto* sound = dynamic_cast<juce::SamplerSound*> (synth.getSound (i).get()))
            sound->setEnvelopeParameters (params);   // działa od następnej zagranej nuty
}

//==============================================================================
void PocketKeysProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    // nuty zagrane myszką / klawiaturą komputera w oknie wtyczki
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);

    updateEnvelopeIfNeeded (attackParam->load(), releaseParam->load());
    synth.renderNextBlock (buffer, midiMessages, 0, numSamples);

    // --- filtr dolnoprzepustowy -------------------------------------------
    const float maxCutoff = (float) (currentSampleRate * 0.45);
    const float targetCutoff = std::min (cutoffParam->load(), maxCutoff);
    cutoffSmoothed.setTargetValue (targetCutoff);
    resonanceSmoothed.setTargetValue (resonanceParam->load());

    const bool filterIsOpen = cutoffParam->load() >= 19990.0f && ! cutoffSmoothed.isSmoothing();

    if (filterIsOpen)
    {
        filter.reset();
        resonanceSmoothed.skip (numSamples);
    }
    else
    {
        juce::dsp::AudioBlock<float> block (buffer);
        constexpr int chunk = 32;

        for (int start = 0; start < numSamples; start += chunk)
        {
            const int len = std::min (chunk, numSamples - start);
            filter.setCutoffFrequency (cutoffSmoothed.skip (len));
            filter.setResonance (resonanceSmoothed.skip (len));

            auto sub = block.getSubBlock ((size_t) start, (size_t) len);
            juce::dsp::ProcessContextReplacing<float> context (sub);
            filter.process (context);
        }
    }

    // --- głośność ---------------------------------------------------------
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (gainParam->load()));

    const int numChannels = buffer.getNumChannels();
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = gainSmoothed.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
}

//==============================================================================
juce::AudioProcessorEditor* PocketKeysProcessor::createEditor()
{
    return new PocketKeysEditor (*this);
}

void PocketKeysProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    {
        const juce::ScopedLock sl (patchLock);
        state.setProperty (statePatchProperty, requestedPatchName, nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PocketKeysProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto patch = xml->getStringAttribute (statePatchProperty);
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            if (patch.isNotEmpty())
                requestPatch (patch, true);   // odczyt projektu: brzmienie gotowe od razu
        }
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PocketKeysProcessor();
}
