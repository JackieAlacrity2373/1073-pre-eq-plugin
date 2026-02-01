/*
  ==============================================================================

    Rotary Knob Component - Custom animated knob with image frame support

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

class RotaryKnobComponent : public juce::Component
{
public:
    RotaryKnobComponent(float minVal = 0.0f, float maxVal = 100.0f, float defaultVal = 50.0f);
    ~RotaryKnobComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;

    // Set the knob value (0.0 to 1.0 normalized)
    void setValue(float normalizedValue, bool notifyListeners = true);
    float getValue() const { return currentValue; }

    // Set knob properties
    void setRange(float min, float max, float step = 0.01f);
    void setLabel(const juce::String& text) { label = text; }
    void setNumFrames(int count) { numFrames = count; }

    // UI helpers
    void setKnobColour(juce::Colour c);
    void resetKnobColour();
    static juce::Colour getContrastingColor(const juce::Colour& base);

    // For image-based knobs (spritesheet)
    // If quadrantBased=true, spritesheet contains only 16 frames (one quadrant)
    // and the component will repeat/mirror across 4 quadrants for 360° rotation
    void setKnobImage(juce::Image img, int frameCount, bool isVertical = true, bool quadrantBased = false);

    // Listener for value changes
    class Listener
    {
    public:
        virtual ~Listener() = default;
        virtual void rotaryKnobValueChanged(RotaryKnobComponent* knob) = 0;
    };

    void addListener(Listener* listener) { listeners.push_back(listener); }
    void removeListener(Listener* listener) { 
        listeners.erase(std::remove(listeners.begin(), listeners.end(), listener), listeners.end());
    }

private:
    float currentValue = 0.5f;
    float minValue = 0.0f;
    float maxValue = 100.0f;
    float stepSize = 0.01f;

    juce::String label = "Knob";
    int numFrames = 16;  // 16 frames = one quadrant (90°)
    bool useImageFrames = false;
    bool isVerticalStrip = true;
    bool isQuadrantBased = true;  // If true, spritesheet is only 1/4 of rotation
    
    juce::Image knobImage;  // Original sprite
    juce::Image coloredKnobImage;  // Recolored sprite based on knob colour
    juce::Colour currentKnobColour { juce::Colours::transparentBlack };
    juce::Point<float> lastMousePos;
    bool isDragging = false;

    std::vector<Listener*> listeners;
    void notifyListeners();

    juce::Image getFrameForAngle(float angleDeg) const;
    juce::Image recolorImage(const juce::Image& src, const juce::Colour& newColour) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RotaryKnobComponent)
};
