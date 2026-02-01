/*
  ==============================================================================

    Rotary Knob Component - Implementation

  ==============================================================================
*/

#include "RotaryKnobComponent.h"

// Knob rotation constants for 350° sweep
static constexpr float kTotalRangeDeg = 350.0f;  // Total rotation range
static constexpr float kStartAngleDeg = -175.0f; // Start angle (-175°)

RotaryKnobComponent::RotaryKnobComponent(float minVal, float maxVal, float defaultVal)
    : minValue(minVal), maxValue(maxVal)
{
    setValue((defaultVal - minVal) / (maxVal - minVal), false);
    setSize(70, 70);  // Default knob size: 70x70 pixels
}

RotaryKnobComponent::~RotaryKnobComponent() = default;

void RotaryKnobComponent::setRange(float min, float max, float step)
{
    minValue = min;
    maxValue = max;
    stepSize = step;
}

void RotaryKnobComponent::setValue(float normalizedValue, bool notifyListeners)
{
    float newValue = juce::jlimit(0.0f, 1.0f, normalizedValue);
    
    if (!juce::approximatelyEqual(newValue, currentValue))
    {
        currentValue = newValue;
        repaint();
        
        if (notifyListeners)
            this->notifyListeners();
    }
}

void RotaryKnobComponent::setKnobImage(juce::Image img, int frameCount, bool isVertical, bool quadrantBased)
{
    knobImage = img;
    numFrames = frameCount;
    isVerticalStrip = isVertical;
    isQuadrantBased = quadrantBased;
    useImageFrames = !img.isNull();
    repaint();
}

void RotaryKnobComponent::setKnobColour(juce::Colour c)
{
    currentKnobColour = c;
    if (!knobImage.isNull())
    {
        coloredKnobImage = recolorImage(knobImage, c);
    }
    repaint();
}

void RotaryKnobComponent::resetKnobColour()
{
    currentKnobColour = juce::Colours::transparentBlack;
    coloredKnobImage = juce::Image();
    repaint();
}

juce::Colour RotaryKnobComponent::getContrastingColor(const juce::Colour& base)
{
    return base.contrasting(0.7f);
}

void RotaryKnobComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float startAngleDeg = -175.0f;      // leave ~10° gap for the stop
    const float totalRangeDeg = 350.0f;       // constrained sweep
    // Reverse direction: start at full range and subtract (clockwise rotation for increase)
    const float angleDeg = startAngleDeg + totalRangeDeg - (juce::jlimit(0.0f, 1.0f, currentValue) * totalRangeDeg);

    if (useImageFrames && !knobImage.isNull())
    {
        // Use recolored image if available, otherwise use original        
        // Temporarily use original for frame extraction, then apply to sourceImage
        auto frameImage = getFrameForAngle(angleDeg)
            .rescaled((int)bounds.getWidth(), (int)bounds.getHeight(), juce::Graphics::highResamplingQuality);

        g.drawImage(frameImage,
                    bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(),
                    0, 0, frameImage.getWidth(), frameImage.getHeight());
    }
    else
    {
        // Draw simple circular knob as fallback
        float diameter = juce::jmin(bounds.getWidth(), bounds.getHeight());
        float radius = diameter / 2.0f;
        float centreX = bounds.getCentreX();
        float centreY = bounds.getCentreY();

        // Background circle
        g.setColour(juce::Colour(0xff333333));
        g.fillEllipse(centreX - radius, centreY - radius, diameter, diameter);

        // Border
        g.setColour(juce::Colour(0xff666666));
        g.drawEllipse(centreX - radius, centreY - radius, diameter, diameter, 2.0f);

        // Convert to radians
        float angle = (angleDeg * juce::MathConstants<float>::pi) / 180.0f;
        float lineLength = radius * 0.6f;
        float lineEndX = centreX + lineLength * std::cos(angle);
        float lineEndY = centreY + lineLength * std::sin(angle);

        // Use knob colour if set, otherwise default green
        juce::Colour lineColour = currentKnobColour.isTransparent() ? juce::Colour(0xff00ff00) : currentKnobColour;
        g.setColour(lineColour);
        g.drawLine(centreX, centreY, lineEndX, lineEndY, 3.0f);

        // Center dot
        g.setColour(juce::Colour(0xffcccccc));
        g.fillEllipse(centreX - 3.0f, centreY - 3.0f, 6.0f, 6.0f);
    }

    // Label (optional, below knob)
    if (!label.isEmpty())
    {
        g.setColour(juce::Colour(0xffaaaaaa));
        g.setFont(juce::FontOptions(9.0f));
        g.drawText(label, 
                   bounds.getX(), bounds.getBottom() + 2, bounds.getWidth(), 14,
                   juce::Justification::centred);
    }
}

void RotaryKnobComponent::resized()
{
    // Knob is self-contained; no child components
}

void RotaryKnobComponent::mouseDown(const juce::MouseEvent& event)
{
    isDragging = true;
    lastMousePos = event.position.toFloat();
}

void RotaryKnobComponent::mouseDrag(const juce::MouseEvent& event)
{
    if (!isDragging) return;

    auto delta = event.position.toFloat() - lastMousePos;
    
    // Vertical drag: negative Y (up) = increase value (standard DAW behavior)
    // Sensitivity adjusted for smooth feel (0.003 = reasonable speed)
    float sensitivity = 0.003f;
    float deltaValue = -delta.y * sensitivity;  // Negative because Y increases downward
    
    setValue(currentValue + deltaValue);
    lastMousePos = event.position.toFloat();
}

void RotaryKnobComponent::mouseUp(const juce::MouseEvent& event)
{
    juce::ignoreUnused(event);
    isDragging = false;
}

void RotaryKnobComponent::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    juce::ignoreUnused(event);
    float wheelSensitivity = 0.05f;
    setValue(currentValue + (wheel.deltaY * wheelSensitivity));
}

void RotaryKnobComponent::notifyListeners()
{
    for (auto listener : listeners)
    {
        if (listener != nullptr)
            listener->rotaryKnobValueChanged(this);
    }
}

juce::Image RotaryKnobComponent::getFrameForAngle(float angleDeg) const
{
    // Map 350° sweep directly to 64 frames (one per ~5.47°)
    // Start angle is -175° (mapped to frame 0), end is +175° (mapped to frame 63)
    float sweepAngle = juce::jlimit(0.0f, kTotalRangeDeg, angleDeg - kStartAngleDeg);
    int frameIdx = juce::jlimit(0, 63, static_cast<int>((sweepAngle / kTotalRangeDeg) * 64.0f + 0.5f));

    int frameWidth = isVerticalStrip ? knobImage.getWidth() : knobImage.getWidth() / numFrames;
    int frameHeight = isVerticalStrip ? knobImage.getHeight() / numFrames : knobImage.getHeight();
    int srcX = isVerticalStrip ? 0 : frameIdx * frameWidth;
    int srcY = isVerticalStrip ? frameIdx * frameHeight : 0;

    const juce::Image& sourceImage = !coloredKnobImage.isNull() ? coloredKnobImage : knobImage;
    auto frameImage = sourceImage.getClippedImage({ srcX, srcY, frameWidth, frameHeight });
    return frameImage;
}

juce::Image RotaryKnobComponent::recolorImage(const juce::Image& src, const juce::Colour& newColour) const
{
    if (src.isNull() || newColour.isTransparent())
        return src;

    juce::Image recolored = src.createCopy();
    
    // Use simple color multiplication to recolor the sprite
    // This preserves brightness variations in the original image
    float newR = newColour.getFloatRed();
    float newG = newColour.getFloatGreen();
    float newB = newColour.getFloatBlue();
    
    juce::Image::BitmapData data(recolored, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < data.height; ++y)
    {
        auto* line = data.getLinePointer(y);
        for (int x = 0; x < data.width; ++x)
        {
            auto* p = reinterpret_cast<juce::PixelARGB*>(line + x * data.pixelStride);
            uint8_t alpha = p->getAlpha();
            
            if (alpha > 0)
            {
                // Multiply pixel RGB by the new colour - this tints while preserving luminance
                float r = (p->getRed() / 255.0f) * newR;
                float g = (p->getGreen() / 255.0f) * newG;
                float b = (p->getBlue() / 255.0f) * newB;
                
                p->setARGB(alpha,
                          (juce::uint8)juce::jlimit(0, 255, (int)(r * 255.0f)),
                          (juce::uint8)juce::jlimit(0, 255, (int)(g * 255.0f)),
                          (juce::uint8)juce::jlimit(0, 255, (int)(b * 255.0f)));
            }
        }
    }
    
    return recolored;
}
