#pragma once

#include "PluginProcessor.h"

#include <array>
#include <memory>
#include <vector>

class PocketKeysEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit PocketKeysEditor (PocketKeysProcessor&);
    ~PocketKeysEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
    };

    void addKnob (Knob& knob, const juce::String& text, const char* parameterId);
    void fillPatchList();
    void selectPatchByIndex (int index);
    void updateStatus();
    void timerCallback() override;

    PocketKeysProcessor& processor;

    juce::ComboBox patchBox;
    juce::TextButton previousButton { "<" };
    juce::TextButton nextButton { ">" };
    juce::TextButton folderButton { "Add sounds" };

    std::vector<juce::String> patchNames;   // kolejność jak w polu wyboru

    std::array<Knob, 5> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;

    juce::MidiKeyboardComponent keyboard;
    juce::String statusText;
    int tickCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocketKeysEditor)
};
