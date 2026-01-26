/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
NewProjectAudioProcessorEditor::NewProjectAudioProcessorEditor (NewProjectAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    // --- Input Gain ---
    gainSlider.setSliderStyle(juce::Slider::LinearVertical);
    gainSlider.setRange(-24.0, 24.0, 0.1);
    gainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 50, 20);
    addAndMakeVisible(gainSlider);
    gainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "GAIN", gainSlider);

    auto configureBandSlider = [](juce::Slider& s)
    {
        s.setSliderStyle(juce::Slider::LinearVertical);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 50, 20);
    };

    configureBandSlider(lowGainSlider);
    lowGainSlider.setRange(-16.0, 16.0, 0.1);
    addAndMakeVisible(lowGainSlider);
    lowGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "LOW_GAIN", lowGainSlider);

    configureBandSlider(midGainSlider);
    midGainSlider.setRange(-18.0, 18.0, 0.1);
    addAndMakeVisible(midGainSlider);
    midGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "MID_GAIN", midGainSlider);

    configureBandSlider(highGainSlider);
    highGainSlider.setRange(-16.0, 16.0, 0.1);
    addAndMakeVisible(highGainSlider);
    highGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "HIGH_GAIN", highGainSlider);

    // --- Output Trim ---
    outputSlider.setSliderStyle(juce::Slider::LinearVertical);
    outputSlider.setRange(-24.0, 24.0, 0.1);
    outputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 50, 20);
    addAndMakeVisible(outputSlider);
    outputAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "OUTPUT", outputSlider);

    // --- EQ Curve Visualizer ---
    eqCurve = std::make_unique<EQCurveComponent>(audioProcessor);
    addAndMakeVisible(*eqCurve);

    setSize(900, 400);
}

NewProjectAudioProcessorEditor::~NewProjectAudioProcessorEditor()
{
}

//==============================================================================
void NewProjectAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Dark background with subtle gradient effect
    g.fillAll(juce::Colour(0xff1a1a1a));

    // Title
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("1073 PRE", 10, 10, 200, 25, juce::Justification::left);

    // Section Labels - aligned with equally spaced sliders
    g.setColour(juce::Colour(0xffaaaaaa));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    
    int labelY = 45;
    int slotWidth = 176;
    int leftMargin = 10;
    
    // Each label centered in its 176px slot
    g.drawText("GAIN", leftMargin, labelY, slotWidth, 20, juce::Justification::centred);
    g.drawText("LOW GAIN", leftMargin + slotWidth, labelY, slotWidth, 20, juce::Justification::centred);
    g.drawText("MID GAIN", leftMargin + 2 * slotWidth, labelY, slotWidth, 20, juce::Justification::centred);
    g.drawText("HIGH GAIN", leftMargin + 3 * slotWidth, labelY, slotWidth, 20, juce::Justification::centred);
    g.drawText("OUTPUT", leftMargin + 4 * slotWidth, labelY, slotWidth, 20, juce::Justification::centred);
}

void NewProjectAudioProcessorEditor::resized()
{
    int sliderWidth = 70;
    int sliderHeight = 170;
    int startY = 75;
    
    // Equally space 5 sliders across width: (880px usable / 5 sliders) = 176px per slot
    int slotWidth = 176;
    int leftMargin = 10;
    int sliderCenterOffset = (slotWidth - sliderWidth) / 2;  // Center slider within slot
    
    gainSlider.setBounds(leftMargin + sliderCenterOffset, startY, sliderWidth, sliderHeight);
    lowGainSlider.setBounds(leftMargin + slotWidth + sliderCenterOffset, startY, sliderWidth, sliderHeight);
    midGainSlider.setBounds(leftMargin + 2 * slotWidth + sliderCenterOffset, startY, sliderWidth, sliderHeight);
    highGainSlider.setBounds(leftMargin + 3 * slotWidth + sliderCenterOffset, startY, sliderWidth, sliderHeight);
    outputSlider.setBounds(leftMargin + 4 * slotWidth + sliderCenterOffset, startY, sliderWidth, sliderHeight);

    // EQ Curve at bottom
    int eqCurveY = 270;
    int eqCurveHeight = getHeight() - eqCurveY - 10;
    eqCurve->setBounds(10, eqCurveY, getWidth() - 20, eqCurveHeight);
}
