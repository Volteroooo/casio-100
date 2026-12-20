#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "NoteParser.h"

#include <BinaryData.h>   // próbki wkompilowane w wtyczkę (folder Samples/)

#include <algorithm>
#include <vector>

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

    loadEmbeddedSamples();
}

//==============================================================================
void PocketKeysProcessor::loadEmbeddedSamples()
{
    struct Entry
    {
        int note;
        juce::String name;
        std::unique_ptr<juce::AudioFormatReader> reader;
    };

    std::vector<Entry> entries;

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const char* resourceName = BinaryData::namedResourceList[i];

        int size = 0;
        const char* data = BinaryData::getNamedResource (resourceName, size);
        const auto originalName = juce::String::fromUTF8 (BinaryData::getNamedResourceOriginalFilename (resourceName));

        if (data == nullptr || size <= 0)
            continue;

        const int note = NoteParser::fromFilename (originalName);

        if (note < 0)
        {
            DBG ("Pominięto plik (nie rozpoznano nuty w nazwie): " << originalName);
            continue;
        }

        auto stream = std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false);
        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (std::move (stream)));

        if (reader == nullptr)
        {
            DBG ("Nie udało się odczytać pliku: " << originalName);
            continue;
        }

        entries.push_back ({ note, originalName, std::move (reader) });
    }

    std::sort (entries.begin(), entries.end(),
               [] (const Entry& a, const Entry& b) { return a.note < b.note; });

    // dwie próbki na tej samej nucie -> zostaje pierwsza
    entries.erase (std::unique (entries.begin(), entries.end(),
                                [] (const Entry& a, const Entry& b) { return a.note == b.note; }),
                   entries.end());

    // Każda próbka obejmuje swoją nutę i nuty sąsiednie do połowy odległości
    // od następnej próbki (dzięki temu działa też, gdy nagrałeś co 2-3 półtony).
    for (size_t i = 0; i < entries.size(); ++i)
    {
        const int note  = entries[i].note;
        const int lower = (i == 0) ? 0 : (entries[i - 1].note + note) / 2 + 1;
        const int upper = (i + 1 == entries.size()) ? 127 : (note + entries[i + 1].note) / 2;

        juce::BigInteger range;
        range.setRange (lower, upper - lower + 1, true);

        synth.addSound (new juce::SamplerSound (entries[i].name, *entries[i].reader, range, note,
                                                0.003,   // attack (s) - nadpisywane parametrem
                                                0.25,    // release (s) - nadpisywane parametrem
                                                30.0));  // maks. długość próbki (s)
    }

    numLoadedSamples = (int) entries.size();
    lowestNote  = entries.empty() ? -1 : entries.front().note;
    highestNote = entries.empty() ? -1 : entries.back().note;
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
}

bool PocketKeysProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void PocketKeysProcessor::updateEnvelopeIfNeeded (float attackSeconds, float releaseSeconds)
{
    if (juce::exactlyEqual (attackSeconds, lastAttack) && juce::exactlyEqual (releaseSeconds, lastRelease))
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
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PocketKeysProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PocketKeysProcessor();
}
