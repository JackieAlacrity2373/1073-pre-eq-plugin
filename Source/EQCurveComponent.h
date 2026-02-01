/*
  ==============================================================================

    EQ Curve Component - Visual representation of the EQ curve

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class EQCurveComponent : public juce::Component,
                         public juce::AudioProcessorValueTreeState::Listener,
                         public juce::Timer
{
public:
    EQCurveComponent(NewProjectAudioProcessor& processor);
    ~EQCurveComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    
    void timerCallback() override;

    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;

    void setEQCurveColour(juce::Colour c) { eqCurveColour = c; repaint(); }
    void setFrequencyLineColour(juce::Colour c) { freqLineColour = c; repaint(); }
    juce::Colour getEQCurveColour() const { return eqCurveColour; }
    juce::Colour getFrequencyLineColour() const { return freqLineColour; }

private:
    NewProjectAudioProcessor& audioProcessor;
    juce::Colour eqCurveColour { juce::Colour(0xff00ff00) };
    juce::Colour freqLineColour { juce::Colour(0xff3399ff) };
    
    // Calculate magnitude response at a given frequency
    float calculateMagnitude(float frequency) const;

    // Utility helpers
    float xToFrequency(float x, const juce::Rectangle<int>& bounds) const;
    float frequencyToX(float freq, const juce::Rectangle<int>& bounds) const;
    float yToGain(float y, const juce::Rectangle<int>& bounds, float gainMin, float gainMax) const;
    float gainToY(float gainDb, const juce::Rectangle<int>& bounds, float gainMin, float gainMax) const;

    struct BandHandle
    {
      juce::String freqId;
      juce::String gainId;
      juce::String qId;
      juce::String name;
      juce::Colour colour;
      float gainMin;
      float gainMax;
    };

    std::vector<BandHandle> bands;

    // Drag state
    int activeHandle = -1;
    juce::Point<float> dragStart;
    float startFreq = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EQCurveComponent)
};
