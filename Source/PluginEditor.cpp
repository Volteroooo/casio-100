#include "PluginEditor.h"

namespace
{
    const juce::Colour background1 { 0xff20242f };
    const juce::Colour background2 { 0xff0d0f14 };
    const juce::Colour accent      { 0xfff0a030 };
    const juce::Colour textColour  { 0xffd8dce6 };
}

PocketKeysEditor::PocketKeysEditor (PocketKeysProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    addKnob (knobs[0], "GAIN",      PocketKeysProcessor::idGain);
    addKnob (knobs[1], "ATTACK",    PocketKeysProcessor::idAttack);
    addKnob (knobs[2], "RELEASE",   PocketKeysProcessor::idRelease);
    addKnob (knobs[3], "FILTER",    PocketKeysProcessor::idCutoff);
    addKnob (knobs[4], "RESONANCE", PocketKeysProcessor::idResonance);

    keyboard.setAvailableRange (24, 108);
    keyboard.setKeyWidth (24.0f);
    keyboard.setLowestVisibleKey (48);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent.withAlpha (0.4f));
    addAndMakeVisible (keyboard);

    if (p.getNumLoadedSamples() > 0)
        statusText = juce::String (p.getNumLoadedSamples()) + " samples loaded  ("
                     + juce::MidiMessage::getMidiNoteName (p.getLowestSampleNote(), true, true, 4) + " - "
                     + juce::MidiMessage::getMidiNoteName (p.getHighestSampleNote(), true, true, 4) + ")";
    else
        statusText = "No samples loaded - check the file names in the Samples folder";

    setSize (580, 360);
}

void PocketKeysEditor::addKnob (Knob& knob, const juce::String& text, const char* parameterId)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    knob.slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    knob.slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colours::white.withAlpha (0.12f));
    knob.slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    knob.slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    knob.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (knob.slider);

    knob.label.setText (text, juce::dontSendNotification);
    knob.label.setJustificationType (juce::Justification::centred);
    knob.label.setColour (juce::Label::textColourId, textColour.withAlpha (0.8f));
    addAndMakeVisible (knob.label);

    attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, parameterId, knob.slider));
}

void PocketKeysEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (background1, 0.0f, 0.0f,
                                             background2, 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (accent);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("POCKET KEYS", 20, 12, 300, 34, juce::Justification::centredLeft);

    g.setColour (textColour.withAlpha (0.6f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (statusText, getWidth() - 340, 12, 320, 34, juce::Justification::centredRight);
}

void PocketKeysEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (44);

    keyboard.setBounds (area.removeFromBottom (90));
    area.removeFromBottom (10);

    const int w = area.getWidth() / (int) knobs.size();
    for (auto& knob : knobs)
    {
        auto column = area.removeFromLeft (w);
        knob.label.setBounds (column.removeFromTop (22));
        knob.slider.setBounds (column);
    }
}
