/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "EQCurveComponent.h"
#include "RotaryKnobComponent.h"

//==============================================================================
/**
*/
class NewProjectAudioProcessorEditor  : public juce::AudioProcessorEditor
{
public:
    NewProjectAudioProcessorEditor (NewProjectAudioProcessor&);
    ~NewProjectAudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    NewProjectAudioProcessor& audioProcessor;

    // --- Input Stage ---
    std::unique_ptr<RotaryKnobComponent> gainKnob;

    // --- Band Gains ---
    std::unique_ptr<RotaryKnobComponent> lowGainKnob;
    std::unique_ptr<RotaryKnobComponent> midGainKnob;
    std::unique_ptr<RotaryKnobComponent> highGainKnob;

    // --- Output ---
    std::unique_ptr<RotaryKnobComponent> outputKnob;

    // Settings UI - per-knob tint colors
    std::unique_ptr<juce::TextButton> settingsButton;
    std::unique_ptr<juce::TextButton> audioSettingsButton;
    std::unique_ptr<juce::TextButton> testToneButton;
    juce::Colour gainTint { juce::Colours::transparentBlack };
    juce::Colour lowGainTint { juce::Colours::transparentBlack };
    juce::Colour midGainTint { juce::Colours::transparentBlack };
    juce::Colour highGainTint { juce::Colours::transparentBlack };
    juce::Colour outputTint { juce::Colours::transparentBlack };
    bool tooltipsEnabled { true };
    void applyTintToKnobs();
    void updateTooltips();

    // --- EQ Curve Visualizer (draggable handles for Low/Mid/High) ---
    std::unique_ptr<EQCurveComponent> eqCurve;
    
    // --- Knob Spritesheet Image ---
    juce::Image knobSpritesheet;
    
    // Parameter bindings (defined as forward class to avoid circular includes)
    std::unique_ptr<class RotaryKnobAttachment> gainKnobAttachment;
    std::unique_ptr<class RotaryKnobAttachment> lowGainKnobAttachment;
    std::unique_ptr<class RotaryKnobAttachment> midGainKnobAttachment;
    std::unique_ptr<class RotaryKnobAttachment> highGainKnobAttachment;
    std::unique_ptr<class RotaryKnobAttachment> outputKnobAttachment;

    juce::TooltipWindow tooltipWindow { this, 2000 }; // 2s tooltip delay

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NewProjectAudioProcessorEditor)
};
