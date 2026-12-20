#pragma once

#include "PluginProcessor.h"

#include <array>
#include <memory>
#include <vector>

class PocketKeysEditor : public juce::AudioProcessorEditor
{
public:
    explicit PocketKeysEditor (PocketKeysProcessor&);
    ~PocketKeysEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
    };

    void addKnob (Knob& knob, const juce::String& text, const char* parameterId);

    PocketKeysProcessor& processor;

    std::array<Knob, 5> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;

    juce::MidiKeyboardComponent keyboard;
    juce::String statusText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocketKeysEditor)
};
