#include "PluginEditor.h"

using namespace juce;

ClubVerbEditor::ClubVerbEditor (ClubVerbProcessor& p)
    : AudioProcessorEditor (&p), proc (p), reverbDisplay (p.apvts), eqDisplay (p), typeSelector (p.apvts)
{
    setLookAndFeel (&laf);

    addKnob (reverbKnobs, "size", "Size", ui::amber);
    addKnob (reverbKnobs, "decay", "Decay", ui::amber);
    addKnob (reverbKnobs, "predelay", "Pre-delay", ui::amber);
    addKnob (reverbKnobs, "damping", "Damping", ui::amber);
    addKnob (reverbKnobs, "early", "Early Refl", ui::amber);
    addKnob (reverbKnobs, "mix", "Mix", ui::amber);

    addKnob (eqKnobs, "lowcut", "Low Cut", ui::teal);
    addKnob (eqKnobs, "lowshelf", "Low Shelf", ui::teal);
    addKnob (eqKnobs, "midfreq", "Mid Freq", ui::teal);
    addKnob (eqKnobs, "midgain", "Mid Gain", ui::teal);
    addKnob (eqKnobs, "midq", "Mid Q", ui::teal);
    addKnob (eqKnobs, "highshelf", "High Shelf", ui::teal);
    addKnob (eqKnobs, "highcut", "High Cut", ui::teal);
    addKnob (eqKnobs, "output", "Output", ui::teal);

    addAndMakeVisible (typeSelector);
    addAndMakeVisible (presetBox);
    {
        const char* groups[3] = { "ROOMS", "PLATES", "SPRINGS" };
        int lastType = -1;
        for (int i = 0; i < proc.getNumPrograms(); ++i)
        {
            const int t = clubverb::presets()[(size_t) i].type;
            if (t != lastType) { if (lastType >= 0) presetBox.addSeparator(); presetBox.addSectionHeading (groups[t]); lastType = t; }
            presetBox.addItem (proc.getProgramName (i), i + 1);
        }
    }
    presetBox.setTextWhenNothingSelected ("Choose a preset...");
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.setColour (ComboBox::backgroundColourId, Colour (0xff12101a));
    presetBox.setColour (ComboBox::outlineColourId, Colours::white.withAlpha (0.12f));
    presetBox.setColour (ComboBox::textColourId, Colours::white.withAlpha (0.9f));
    presetBox.setColour (ComboBox::arrowColourId, ui::amber);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };

    addAndMakeVisible (reverbDisplay);
    addAndMakeVisible (eqDisplay);
    addAndMakeVisible (eqAllButton);
    eqAllButton.setColour (ToggleButton::tickColourId, ui::teal);
    addAndMakeVisible (preButton);
    addAndMakeVisible (postButton);
    preButton.setColour (ToggleButton::tickColourId, ui::amber);
    postButton.setColour (ToggleButton::tickColourId, Colours::white);
    preAttach  = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "rtapre", preButton);
    postAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "rtapost", postButton);
    eqAllAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "eqall", eqAllButton);
    setSize (860, 600);
}

void ClubVerbEditor::addKnob (std::vector<std::unique_ptr<Knob>>& group, const String& id, const String& name, Colour accent)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 16);
    k->slider.setColour (Slider::rotarySliderFillColourId, accent);
    k->slider.setColour (Slider::textBoxTextColourId, Colours::white.withAlpha (0.9f));
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k->label.setText (name.toUpperCase(), dontSendNotification);
    k->label.setFont (FontOptions (10.5f, Font::bold).withKerningFactor (0.08f));
    k->label.setJustificationType (Justification::centred);
    k->label.setColour (Label::textColourId, Colours::white.withAlpha (0.55f));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    group.push_back (std::move (k));
}

void ClubVerbEditor::layoutGrid (std::vector<std::unique_ptr<Knob>>& group, Rectangle<int> area, int cols)
{
    const int n = (int) group.size();
    const int rows = (n + cols - 1) / cols;
    const int cw = area.getWidth() / cols, ch = area.getHeight() / rows;
    for (int i = 0; i < n; ++i)
    {
        const int contentH = jmin (ch - 8, 150), yOff = (ch - contentH) / 2;
        Rectangle<int> cell (area.getX() + (i % cols) * cw, area.getY() + (i / cols) * ch + yOff, cw, contentH);
        group[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        group[(size_t) i]->slider.setBounds (cell);
    }
}

void ClubVerbEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff1b1824), 0, 0, Colour (0xff0c0a11), 0, (float) getHeight(), false));
    g.fillAll();

    // header
    g.setColour (ui::amber);
    g.setFont (FontOptions (30.0f, Font::bold).withKerningFactor (0.14f));
    g.drawText ("CLUB VERB", 22, 8, 320, 38, Justification::centredLeft);
    g.setColour (Colours::white.withAlpha (0.4f));
    g.setFont (FontOptions (11.0f, Font::bold).withKerningFactor (0.18f));
    g.drawText ("ROOM  /  PLATE  /  SPRING   >   EQ", 24, 40, 320, 14, Justification::centredLeft);
    g.setColour (ui::amber.withAlpha (0.8f));
    g.fillRoundedRectangle (22.0f, 56.0f, 56.0f, 2.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.4f));
    g.setFont (FontOptions (11.0f, Font::bold).withKerningFactor (0.18f));
    g.drawText ("PRESET", getWidth() - 14 - 250 - 60, 18, 56, 28, Justification::centredRight);

    auto panel = [&] (Rectangle<int> r, Colour accent, const String& title)
    {
        auto rf = r.toFloat();
        g.setGradientFill (ColourGradient (Colour (0xff232030), 0, rf.getY(), Colour (0xff181520), 0, rf.getBottom(), false));
        g.fillRoundedRectangle (rf, 12.0f);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (rf.reduced (0.5f), 12.0f, 1.0f);
        g.setColour (accent);
        g.fillEllipse (rf.getX() + 14.0f, rf.getY() + 15.0f, 7.0f, 7.0f);
        g.setFont (FontOptions (12.0f, Font::bold).withKerningFactor (0.16f));
        g.drawText (title, (int) rf.getX() + 28, (int) rf.getY() + 9, 300, 18, Justification::centredLeft);
    };
    panel (reverbPanel, ui::amber, "REVERB");
    panel (eqPanel, ui::teal, "EQ  -  AFTER REVERB");
}

void ClubVerbEditor::resized()
{
    reverbPanel = { 14, 66, getWidth() - 28, 236 };
    eqPanel     = { 14, 314, getWidth() - 28, 272 };

    auto inner = reverbPanel.reduced (12);
    inner.removeFromTop (24);
    reverbDisplay.setBounds (inner.removeFromLeft (270));
    inner.removeFromLeft (12);
    layoutGrid (reverbKnobs, inner, 6);

    inner = eqPanel.reduced (12);
    inner.removeFromTop (24);
    presetBox.setBounds (getWidth() - 14 - 250, 18, 250, 28);
    typeSelector.setBounds (reverbPanel.getRight() - 14 - 220, reverbPanel.getY() + 8, 220, 24);
    eqAllButton.setBounds (eqPanel.getRight() - 14 - 124, eqPanel.getY() + 8, 124, 22);
    postButton.setBounds (eqPanel.getRight() - 14 - 124 - 100, eqPanel.getY() + 8, 92, 22);
    preButton.setBounds (eqPanel.getRight() - 14 - 124 - 100 - 90, eqPanel.getY() + 8, 82, 22);
    eqDisplay.setBounds (inner.removeFromLeft (270));
    inner.removeFromLeft (12);
    layoutGrid (eqKnobs, inner, 4);
}
