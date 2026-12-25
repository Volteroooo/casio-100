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

    // --- wybór brzmienia ----------------------------------------------------
    patchBox.setTextWhenNothingSelected ("No sounds");
    patchBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2b303d));
    patchBox.setColour (juce::ComboBox::textColourId, textColour);
    patchBox.setColour (juce::ComboBox::outlineColourId, accent.withAlpha (0.6f));
    patchBox.setColour (juce::ComboBox::arrowColourId, accent);
    patchBox.onChange = [this] { selectPatchByIndex (patchBox.getSelectedId() - 1); };
    addAndMakeVisible (patchBox);

    previousButton.onClick = [this] { selectPatchByIndex (patchBox.getSelectedId() - 2); };
    nextButton.onClick     = [this] { selectPatchByIndex (patchBox.getSelectedId()); };
    folderButton.onClick   = [this]
    {
        auto folder = PocketKeysProcessor::getUserSoundsFolder();
        folder.createDirectory();
        folder.revealToUser();
    };

    for (auto* b : { &previousButton, &nextButton, &folderButton })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b303d));
        b->setColour (juce::TextButton::textColourOffId, textColour);
        addAndMakeVisible (*b);
    }

    fillPatchList();

    keyboard.setAvailableRange (24, 108);
    keyboard.setKeyWidth (24.0f);
    keyboard.setLowestVisibleKey (48);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent.withAlpha (0.4f));
    addAndMakeVisible (keyboard);

    updateStatus();
    setSize (580, 392);
    startTimer (250);
}

PocketKeysEditor::~PocketKeysEditor()
{
    stopTimer();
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

//==============================================================================
void PocketKeysEditor::fillPatchList()
{
    const auto list = processor.getPatchList();
    const auto current = processor.getCurrentPatchName();

    patchBox.clear (juce::dontSendNotification);
    patchNames.clear();

    bool addedUserHeading = false;

    for (const auto& entry : list)
    {
        if (entry.isUserPatch && ! addedUserHeading)
        {
            if (! patchNames.empty())
                patchBox.addSeparator();

            patchBox.addSectionHeading ("Your sounds");
            addedUserHeading = true;
        }

        patchNames.push_back (entry.name);
        patchBox.addItem (entry.name, (int) patchNames.size());
    }

    for (size_t i = 0; i < patchNames.size(); ++i)
        if (patchNames[i] == current)
            patchBox.setSelectedId ((int) i + 1, juce::dontSendNotification);
}

void PocketKeysEditor::selectPatchByIndex (int index)
{
    if (index < 0 || index >= (int) patchNames.size())
        return;

    patchBox.setSelectedId (index + 1, juce::dontSendNotification);
    processor.requestPatch (patchNames[(size_t) index]);
    updateStatus();
}

void PocketKeysEditor::updateStatus()
{
    juce::String text;

    if (processor.isLoadingPatch())
        text = "Loading...";
    else if (processor.getNumLoadedSamples() > 0)
        text = juce::String (processor.getNumLoadedSamples()) + " samples  ("
               + juce::MidiMessage::getMidiNoteName (processor.getLowestSampleNote(), true, true, 4) + " - "
               + juce::MidiMessage::getMidiNoteName (processor.getHighestSampleNote(), true, true, 4) + ")";
    else
        text = "No samples loaded - check the file names";

    if (text != statusText)
    {
        statusText = text;
        repaint();
    }
}

void PocketKeysEditor::timerCallback()
{
    updateStatus();

    // co ok. 2 s sprawdź, czy w folderze użytkownika pojawiły się nowe brzmienia
    if (++tickCount % 8 == 0 && processor.rescanUserPatches())
        fillPatchList();

    // synchronizacja z odczytem projektu lub zmianą z zewnątrz
    const auto current = processor.getCurrentPatchName();

    for (size_t i = 0; i < patchNames.size(); ++i)
        if (patchNames[i] == current && patchBox.getSelectedId() != (int) i + 1 && ! processor.isLoadingPatch())
            patchBox.setSelectedId ((int) i + 1, juce::dontSendNotification);
}

//==============================================================================
void PocketKeysEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (background1, 0.0f, 0.0f,
                                             background2, 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (accent);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("POCKET KEYS", 20, 12, 190, 34, juce::Justification::centredLeft);

    g.setColour (textColour.withAlpha (0.6f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (statusText, getWidth() - 340, 50, 324, 18, juce::Justification::centredRight);
}

void PocketKeysEditor::resized()
{
    auto area = getLocalBounds().reduced (16);

    auto top = area.removeFromTop (30);
    top.removeFromLeft (190);
    folderButton.setBounds (top.removeFromRight (86));
    top.removeFromRight (8);
    nextButton.setBounds (top.removeFromRight (28));
    top.removeFromRight (4);
    previousButton.setBounds (top.removeFromLeft (28));
    top.removeFromLeft (4);
    patchBox.setBounds (top);

    area.removeFromTop (30);   // linia statusu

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
