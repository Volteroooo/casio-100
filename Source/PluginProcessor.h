#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <vector>

class PocketKeysProcessor : public juce::AudioProcessor
{
public:
    PocketKeysProcessor();
    ~PocketKeysProcessor() override;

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

    // --- Brzmienia (patche) ---------------------------------------------------
    struct PatchEntry
    {
        juce::String name;
        bool isUserPatch = false;   // true = z folderu użytkownika (nie wkompilowane)
    };

    // Lista wszystkich brzmień: najpierw wkompilowane, potem użytkownika.
    std::vector<PatchEntry> getPatchList() const;

    juce::String getCurrentPatchName() const;

    // Wybór brzmienia. Wczytuje w tle, dźwięk nie zacina się.
    // synchronous = true wczytuje od razu (używane przy starcie i odczycie projektu).
    bool requestPatch (const juce::String& name, bool synchronous = false);

    bool isLoadingPatch() const noexcept { return pendingLoads.load() > 0; }

    // Przeszukuje folder użytkownika. Zwraca true, jeśli lista się zmieniła.
    bool rescanUserPatches();

    // Folder, do którego można dorzucać własne brzmienia bez przebudowywania wtyczki.
    static juce::File getUserSoundsFolder();

    // --- Dostępne dla edytora -------------------------------------------------
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // klawiatura na ekranie

    int getNumLoadedSamples() const noexcept { return numLoadedSamples.load(); }
    int getLowestSampleNote() const noexcept { return lowestNote.load(); }
    int getHighestSampleNote() const noexcept { return highestNote.load(); }

    static constexpr const char* idGain      = "gain";
    static constexpr const char* idAttack    = "attack";
    static constexpr const char* idRelease   = "release";
    static constexpr const char* idCutoff    = "cutoff";
    static constexpr const char* idResonance = "resonance";
    static constexpr const char* statePatchProperty = "patch";

private:
    struct SampleRef
    {
        int note = -1;
        juce::String name;
        const char* data = nullptr;   // próbka wkompilowana w wtyczkę...
        int size = 0;
        juce::File file;              // ...albo plik z folderu użytkownika
    };

    struct PatchInfo
    {
        juce::String name;
        bool isUserPatch = false;
        std::vector<SampleRef> samples;   // posortowane wg nuty, bez duplikatów
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static void normaliseSamples (PatchInfo& patch);
    void buildEmbeddedPatches();
    std::vector<PatchInfo> scanUserPatches() const;
    bool findPatch (const juce::String& name, PatchInfo& result) const;
    void loadPatch (const PatchInfo& patch, int ticket);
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
    std::atomic<bool> envelopeDirty { true };
    double currentSampleRate = 44100.0;

    mutable juce::CriticalSection patchLock;
    std::vector<PatchInfo> embeddedPatches;
    std::vector<PatchInfo> userPatches;
    juce::String currentPatchName;     // aktualnie wczytane
    juce::String requestedPatchName;   // ostatnio wybrane (zapisywane w projekcie)

    std::atomic<int> numLoadedSamples { 0 };
    std::atomic<int> lowestNote { -1 };
    std::atomic<int> highestNote { -1 };
    std::atomic<int> latestTicket { 0 };
    std::atomic<int> pendingLoads { 0 };

    // musi być ostatnie: niszczone jako pierwsze (czeka na zakończenie wczytywania)
    juce::ThreadPool loader { juce::ThreadPool::Options{}.withNumberOfThreads (1) };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocketKeysProcessor)
};
