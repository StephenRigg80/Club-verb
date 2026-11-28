#include "PluginEditor.h"

using namespace juce;

DustyDeckEditor::DustyDeckEditor (DustyDeckProcessor& p)
    : AudioProcessorEditor (&p), proc (p), cassette (p), spectrum (p), typeSelector (p.apvts)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (cassette);
    addAndMakeVisible (spectrum);
    addAndMakeVisible (typeSelector);
    addAndMakeVisible (presetBox);
    {
        juce::String lastGroup;
        for (int i = 0; i < proc.getNumPrograms(); ++i)
        {
            const juce::String grp = deck::presets()[(size_t) i].group;
            if (grp != lastGroup) { if (lastGroup.isNotEmpty()) presetBox.addSeparator(); presetBox.addSectionHeading (grp); lastGroup = grp; }
            presetBox.addItem (proc.getProgramName (i), i + 1);
        }
    }
    presetBox.setTextWhenNothingSelected ("Choose a preset...");
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.setColour (ComboBox::backgroundColourId, Colour (0xff0f0c0a));
    presetBox.setColour (ComboBox::outlineColourId, Colours::white.withAlpha (0.14f));
    presetBox.setColour (ComboBox::textColourId, ui::cream);
    presetBox.setColour (ComboBox::arrowColourId, ui::amber);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addKnob ("drive", "Drive");
    addKnob ("bias", "Bias");
    addKnob ("bass", "Bass");
    addKnob ("treble", "Treble");
    addKnob ("wobble", "Wobble");
    addKnob ("hiss", "Hiss");
    addKnob ("mix", "Mix");
    addKnob ("output", "Output");
    setSize (920, 640);
}

void DustyDeckEditor::addKnob (const String& id, const String& name)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 96, 18);
    k->slider.setColour (Slider::textBoxTextColourId, ui::cream);
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k->label.setText (name.toUpperCase(), dontSendNotification);
    k->label.setFont (FontOptions (11.0f, Font::bold).withKerningFactor (0.14f));
    k->label.setJustificationType (Justification::centred);
    k->label.setColour (Label::textColourId, ui::cream.withAlpha (0.65f));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    knobs.push_back (std::move (k));
}

void DustyDeckEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff2a221c), 0, 0, Colour (0xff0d0a08), 0, (float) getHeight(), false));
    g.fillAll();

    // header
    g.setColour (ui::amber);
    g.setFont (FontOptions (32.0f, Font::bold).withKerningFactor (0.16f));
    g.drawText ("DUSTY DECK", 22, 8, 400, 40, Justification::centredLeft);
    g.setColour (Colours::white.withAlpha (0.4f));
    g.setFont (FontOptions (11.0f, Font::bold).withKerningFactor (0.2f));
    g.drawText ("TAPE SATURATION", 24, 44, 300, 14, Justification::centredLeft);
    g.drawText ("PRESET", 330, 16, 64, 30, Justification::centredRight);

    // knob panel
    auto rf = knobPanel.toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff342b24), 0, rf.getY(), Colour (0xff1b1511), 0, rf.getBottom(), false));
    g.fillRoundedRectangle (rf, 12.0f);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (rf.reduced (0.5f), 12.0f, 1.0f);
    g.setColour (ui::rust);
    g.fillEllipse (rf.getX() + 16.0f, rf.getY() + 15.0f, 7.0f, 7.0f);
    g.setColour (ui::cream.withAlpha (0.8f));
    g.setFont (FontOptions (12.0f, Font::bold).withKerningFactor (0.18f));
    g.drawText ("TAPE STAGE", (int) rf.getX() + 30, (int) rf.getY() + 9, 300, 18, Justification::centredLeft);
}

void DustyDeckEditor::resized()
{
    typeSelector.setBounds (getWidth() - 14 - 250, 16, 250, 30);
    presetBox.setBounds (402, 16, 238, 30);
    cassette.setBounds (14, 62, 580, 316);
    spectrum.setBounds (606, 66, 300, 308);

    knobPanel = { 14, 392, getWidth() - 28, 234 };
    auto inner = knobPanel.reduced (14, 10);
    inner.removeFromTop (26);
    const int n = (int) knobs.size();
    const int cw = inner.getWidth() / n;
    for (int i = 0; i < n; ++i)
    {
        auto cell = inner.removeFromLeft (cw);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (18));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}
