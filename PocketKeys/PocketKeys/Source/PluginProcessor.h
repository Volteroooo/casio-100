#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

class PocketKeysProcessor : public juce::AudioProcessor
{
public:
    PocketKeysProcessor();
    ~PocketKeysProcessor() override = default;

    // --- AudioProcessor -----------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Dostępne dla edytora -------------------------------------------------
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // klawiatura na ekranie

    int getNumLoadedSamples() const noexcept { return numLoadedSamples; }
    int getLowestSampleNote() const noexcept { return lowestNote; }
    int getHighestSampleNote() const noexcept { return highestNote; }

    static constexpr const char* idGain      = "gain";
    static constexpr const char* idAttack    = "attack";
    static constexpr const char* idRelease   = "release";
    static constexpr const char* idCutoff    = "cutoff";
    static constexpr const char* idResonance = "resonance";

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void loadEmbeddedSamples();
    void updateEnvelopeIfNeeded (float attackSeconds, float releaseSeconds);

    juce::Synthesiser synth;
    juce::AudioFormatManager formatManager;

    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoffSmoothed { 20000.0f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> resonanceSmoothed { 0.707f };

    std::atomic<float>* gainParam      = nullptr;
    std::atomic<float>* attackParam    = nullptr;
    std::atomic<float>* releaseParam   = nullptr;
    std::atomic<float>* cutoffParam    = nullptr;
    std::atomic<float>* resonanceParam = nullptr;

    float lastAttack  = -1.0f;
    float lastRelease = -1.0f;
    double currentSampleRate = 44100.0;

    int numLoadedSamples = 0;
    int lowestNote = -1;
    int highestNote = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocketKeysProcessor)
};
