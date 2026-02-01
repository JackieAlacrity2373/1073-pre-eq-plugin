/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

#if JUCE_STANDALONE_APPLICATION
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

// Panel for per-knob RGB tint settings with slider controls and preview
class ColourSettingsPanel : public juce::Component, private juce::Slider::Listener
{
public:
    enum KnobId { GAIN, LOW_GAIN, MID_GAIN, HIGH_GAIN, OUTPUT };
    
        ColourSettingsPanel(std::array<juce::Colour, 5> initialColours, 
                     juce::Colour eqCurveCol, juce::Colour freqLineCol,
                     bool initialTooltipsOn,
                     std::function<void(KnobId, juce::Colour)> onApplyFn,
                     std::function<void(juce::Colour, juce::Colour)> onApplyEQFn,
                     std::function<void(bool)> onTooltipToggleFn_ = nullptr)
        : applyCallback(std::move(onApplyFn)), 
          applyEQCallback(std::move(onApplyEQFn)),
                 onTooltipToggleFn(std::move(onTooltipToggleFn_)),
          knobColours(initialColours), 
          previewColours(initialColours),
          eqCurveColour(eqCurveCol),
          freqLineColour(freqLineCol),
          previewEQCurve(eqCurveCol),
            previewFreqLine(freqLineCol),
            tooltipsEnabled(initialTooltipsOn)
    {
        // Create grid: 7 columns (5 knobs + EQ Curve + Freq Line) × 3 rows (RGB sliders)
        for (int col = 0; col < 7; ++col)
        {
            // Column header
            auto header = std::make_unique<juce::Label>();
            header->setText(getColumnLabel(col), juce::dontSendNotification);
            header->setJustificationType(juce::Justification::centred);
            header->setColour(juce::Label::textColourId, juce::Colours::white);
            addAndMakeVisible(*header);
            headers[col] = std::move(header);
            
            // R slider
            auto rSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox);
            rSlider->setRange(0, 255, 1);
            rSlider->setValue(col < 5 ? initialColours[col].getRed() : 
                            (col == 5 ? eqCurveCol.getRed() : freqLineCol.getRed()), 
                            juce::dontSendNotification);
            rSlider->addListener(this);
            addAndMakeVisible(*rSlider);
            rSliders[col] = std::move(rSlider);
            
            // G slider
            auto gSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox);
            gSlider->setRange(0, 255, 1);
            gSlider->setValue(col < 5 ? initialColours[col].getGreen() : 
                            (col == 5 ? eqCurveCol.getGreen() : freqLineCol.getGreen()), 
                            juce::dontSendNotification);
            gSlider->addListener(this);
            addAndMakeVisible(*gSlider);
            gSliders[col] = std::move(gSlider);
            
            // B slider
            auto bSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox);
            bSlider->setRange(0, 255, 1);
            bSlider->setValue(col < 5 ? initialColours[col].getBlue() : 
                            (col == 5 ? eqCurveCol.getBlue() : freqLineCol.getBlue()), 
                            juce::dontSendNotification);
            bSlider->addListener(this);
            addAndMakeVisible(*bSlider);
            bSliders[col] = std::move(bSlider);
            
            // Preview component
            auto preview = std::make_unique<juce::Component>();
            addAndMakeVisible(*preview);
            previews[col] = std::move(preview);
        }
        
        // Row labels
        addAndMakeVisible(rLabel);
        addAndMakeVisible(gLabel);
        addAndMakeVisible(bLabel);
        rLabel.setText("R", juce::dontSendNotification);
        gLabel.setText("G", juce::dontSendNotification);
        bLabel.setText("B", juce::dontSendNotification);
        rLabel.setJustificationType(juce::Justification::centred);
        gLabel.setJustificationType(juce::Justification::centred);
        bLabel.setJustificationType(juce::Justification::centred);
        rLabel.setColour(juce::Label::textColourId, juce::Colours::white);
        gLabel.setColour(juce::Label::textColourId, juce::Colours::white);
        bLabel.setColour(juce::Label::textColourId, juce::Colours::white);
        
        // Apply and Restore buttons
        addAndMakeVisible(applyButton);
        addAndMakeVisible(restoreButton);
           addAndMakeVisible(tooltipToggle);
        applyButton.setButtonText("Apply");
        restoreButton.setButtonText("Restore");
          tooltipToggle.setButtonText(initialTooltipsOn ? "Tooltips ON" : "Tooltips OFF");
        tooltipToggle.setClickingTogglesState(true);
          tooltipToggle.setToggleState(initialTooltipsOn, juce::dontSendNotification);
        applyButton.onClick = [this] { applyAllColours(); };
        restoreButton.onClick = [this] { restoreDefaults(); };
        tooltipToggle.onClick = [this] { 
            tooltipsEnabled = tooltipToggle.getToggleState();
            tooltipToggle.setButtonText(tooltipsEnabled ? "Tooltips ON" : "Tooltips OFF");
            if (onTooltipToggleFn) onTooltipToggleFn(tooltipsEnabled);
        };
    }
    
    ~ColourSettingsPanel() override
    {
        for (auto& s : rSliders) if (s) s->removeListener(this);
        for (auto& s : gSliders) if (s) s->removeListener(this);
        for (auto& s : bSliders) if (s) s->removeListener(this);
    }
    
    static juce::String getColumnLabel(int col)
    {
        if (col < 5)
        {
            switch (static_cast<KnobId>(col)) {
                case GAIN: return "GAIN";
                case LOW_GAIN: return "LOW";
                case MID_GAIN: return "MID";
                case HIGH_GAIN: return "HIGH";
                case OUTPUT: return "OUT";
            }
        }
        return col == 5 ? "EQ" : "FREQ";
    }
    
    void sliderValueChanged(juce::Slider* slider) override
    {
        // Update preview colors when any slider changes
        for (int i = 0; i < 7; ++i)
        {
            int r = (int)rSliders[i]->getValue();
            int g = (int)gSliders[i]->getValue();
            int b = (int)bSliders[i]->getValue();
            
            if (i < 5)
                previewColours[i] = juce::Colour((juce::uint8)r, (juce::uint8)g, (juce::uint8)b);
            else if (i == 5)
                previewEQCurve = juce::Colour((juce::uint8)r, (juce::uint8)g, (juce::uint8)b);
            else
                previewFreqLine = juce::Colour((juce::uint8)r, (juce::uint8)g, (juce::uint8)b);
        }
        repaint();
    }
    
    void applyAllColours()
    {
        // Apply knob colors
        for (int i = 0; i < 5; ++i)
        {
            knobColours[i] = previewColours[i];
            if (applyCallback)
                applyCallback(static_cast<KnobId>(i), previewColours[i]);
        }
        
        // Apply EQ colors
        eqCurveColour = previewEQCurve;
        freqLineColour = previewFreqLine;
        if (applyEQCallback)
            applyEQCallback(previewEQCurve, previewFreqLine);
    }
    
    void restoreDefaults()
    {
        // Restore to initial knob colours passed in constructor
        for (int i = 0; i < 5; ++i)
        {
            rSliders[i]->setValue(knobColours[i].getRed(), juce::dontSendNotification);
            gSliders[i]->setValue(knobColours[i].getGreen(), juce::dontSendNotification);
            bSliders[i]->setValue(knobColours[i].getBlue(), juce::dontSendNotification);
            previewColours[i] = knobColours[i];
        }
        
        rSliders[5]->setValue(eqCurveColour.getRed(), juce::dontSendNotification);
        gSliders[5]->setValue(eqCurveColour.getGreen(), juce::dontSendNotification);
        bSliders[5]->setValue(eqCurveColour.getBlue(), juce::dontSendNotification);
        previewEQCurve = eqCurveColour;
        
        rSliders[6]->setValue(freqLineColour.getRed(), juce::dontSendNotification);
        gSliders[6]->setValue(freqLineColour.getGreen(), juce::dontSendNotification);
        bSliders[6]->setValue(freqLineColour.getBlue(), juce::dontSendNotification);
        previewFreqLine = freqLineColour;
        
        repaint();
    }
    
    void paint(juce::Graphics& g) override
    {
        // Draw preview components
        for (int i = 0; i < 7; ++i)
        {
            if (previews[i])
            {
                auto bounds = previews[i]->getBounds().toFloat();
                
                if (i < 5)
                {
                    // Draw knob preview circle with contrasting indicator
                    g.setColour(previewColours[i]);
                    g.fillEllipse(bounds);
                    
                    // Draw border
                    g.setColour(juce::Colours::grey);
                    g.drawEllipse(bounds, 1.5f);
                    
                    // Draw contrasting indicator at 12 o'clock
                    auto indicatorCol = RotaryKnobComponent::getContrastingColor(previewColours[i]);
                    float radius = bounds.getWidth() / 2.0f;
                    float centreX = bounds.getCentreX();
                    float centreY = bounds.getCentreY();
                    float indicatorRadius = 3.0f;
                    float indicatorY = centreY - radius + indicatorRadius + 2.0f;
                    
                    g.setColour(indicatorCol);
                    g.fillEllipse(centreX - indicatorRadius, indicatorY - indicatorRadius,
                                 indicatorRadius * 2.0f, indicatorRadius * 2.0f);
                }
                else
                {
                    // Draw line preview for EQ curve and frequency line
                    juce::Colour lineColour = (i == 5) ? previewEQCurve : previewFreqLine;
                    
                    g.setColour(juce::Colours::darkgrey);
                    g.fillRect(bounds);
                    
                    g.setColour(lineColour);
                    float midY = bounds.getCentreY();
                    juce::Path linePath;
                    if (i == 5)  // EQ curve - wavy line
                    {
                        linePath.startNewSubPath(bounds.getX(), midY);
                        linePath.cubicTo(bounds.getX() + bounds.getWidth() * 0.33f, midY - 8.0f,
                                        bounds.getX() + bounds.getWidth() * 0.66f, midY + 8.0f,
                                        bounds.getRight(), midY);
                        g.strokePath(linePath, juce::PathStrokeType(2.5f));
                    }
                    else  // Frequency line - filled area
                    {
                        linePath.startNewSubPath(bounds.getX(), bounds.getBottom());
                        for (float x = bounds.getX(); x <= bounds.getRight(); x += 2.0f)
                        {
                            float y = midY + std::sin((x - bounds.getX()) * 0.2f) * 8.0f;
                            linePath.lineTo(x, y);
                        }
                        linePath.lineTo(bounds.getRight(), bounds.getBottom());
                        linePath.closeSubPath();
                        g.setOpacity(0.3f);
                        g.fillPath(linePath);
                        g.setOpacity(0.6f);
                        g.strokePath(linePath, juce::PathStrokeType(2.0f));                         g.setOpacity(1.0f);                    }
                }
            }
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced(8);
        
        const int labelWidth = 30;
        const int cellWidth = 85;
        const int sliderHeight = 70;
        const int previewSize = 55;
        const int headerHeight = 24;
        const int spacing = 3;
        const int buttonHeight = 36;
        
        // Leave space for row labels on left
        auto labelsArea = bounds.removeFromLeft(labelWidth + spacing);
        
        // Header row
        auto headerRow = bounds.removeFromTop(headerHeight);
        for (int i = 0; i < 7; ++i)
        {
            auto cellArea = headerRow.removeFromLeft(cellWidth);
            headers[i]->setBounds(cellArea);
            headerRow.removeFromLeft(spacing);
        }
        
        bounds.removeFromTop(spacing);
        
        // R row
        auto rRow = bounds.removeFromTop(sliderHeight);
        auto rLabelArea = labelsArea.removeFromTop(sliderHeight);
        rLabel.setBounds(rLabelArea.removeFromLeft(labelWidth));
        for (int i = 0; i < 7; ++i)
        {
            auto cellArea = rRow.removeFromLeft(cellWidth);
            rSliders[i]->setBounds(cellArea);
            rRow.removeFromLeft(spacing);
        }
        
        bounds.removeFromTop(spacing);
        
        // G row
        auto gRow = bounds.removeFromTop(sliderHeight);
        auto gLabelArea = labelsArea.removeFromTop(sliderHeight);
        gLabel.setBounds(gLabelArea.removeFromLeft(labelWidth));
        for (int i = 0; i < 7; ++i)
        {
            auto cellArea = gRow.removeFromLeft(cellWidth);
            gSliders[i]->setBounds(cellArea);
            gRow.removeFromLeft(spacing);
        }
        
        bounds.removeFromTop(spacing);
        
        // B row
        auto bRow = bounds.removeFromTop(sliderHeight);
        auto bLabelArea = labelsArea.removeFromTop(sliderHeight);
        bLabel.setBounds(bLabelArea.removeFromLeft(labelWidth));
        for (int i = 0; i < 7; ++i)
        {
            auto cellArea = bRow.removeFromLeft(cellWidth);
            bSliders[i]->setBounds(cellArea);
            bRow.removeFromLeft(spacing);
        }
        
        bounds.removeFromTop(spacing * 2);
        
        // Preview row
        auto previewRow = bounds.removeFromTop(previewSize);
        for (int i = 0; i < 7; ++i)
        {
            auto cellArea = previewRow.removeFromLeft(cellWidth);
            int offset = (cellWidth - previewSize) / 2;
            previews[i]->setBounds(cellArea.removeFromLeft(previewSize).translated(offset, 0));
            previewRow.removeFromLeft(spacing);
        }
        
        bounds.removeFromTop(spacing * 2);
        
        // Buttons at bottom (Apply and Restore side by side)
        auto buttonRow = bounds.removeFromTop(buttonHeight);
        restoreButton.setBounds(buttonRow.removeFromLeft(90));
        buttonRow.removeFromLeft(spacing * 3);
        applyButton.setBounds(buttonRow.removeFromLeft(90));
        buttonRow.removeFromLeft(spacing * 3);
        tooltipToggle.setBounds(buttonRow.removeFromLeft(100));
    }

private:
    std::array<std::unique_ptr<juce::Label>, 7> headers;
    std::array<std::unique_ptr<juce::Slider>, 7> rSliders;
    std::array<std::unique_ptr<juce::Slider>, 7> gSliders;
    std::array<std::unique_ptr<juce::Slider>, 7> bSliders;
    std::array<std::unique_ptr<juce::Component>, 7> previews;
    juce::Label rLabel, gLabel, bLabel;
    juce::TextButton applyButton, restoreButton, tooltipToggle;
    std::function<void(KnobId, juce::Colour)> applyCallback;
    std::function<void(juce::Colour, juce::Colour)> applyEQCallback;
    std::function<void(bool)> onTooltipToggleFn;
    std::array<juce::Colour, 5> knobColours;
    std::array<juce::Colour, 5> previewColours;
    juce::Colour eqCurveColour, freqLineColour;
    juce::Colour previewEQCurve, previewFreqLine;
    bool tooltipsEnabled { true };
};

// Helper class to bind RotaryKnobComponent to APVTS parameter
class RotaryKnobAttachment : public RotaryKnobComponent::Listener
{
public:
    RotaryKnobAttachment(RotaryKnobComponent* knob, juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& paramID, juce::AudioParameterFloat* param)
        : knobComponent(knob), apvtsRef(apvts), parameterID(paramID), parameter(param)
    {
        if (knobComponent && parameter)
        {
            knobComponent->addListener(this);
            // Initial sync from parameter to knob
            float normalizedValue = parameter->convertTo0to1(parameter->get());
            knobComponent->setValue(normalizedValue, false);
        }
    }
    
    ~RotaryKnobAttachment() override
    {
        if (knobComponent)
            knobComponent->removeListener(this);
    }
    
    void rotaryKnobValueChanged(RotaryKnobComponent* knob) override
    {
        if (knob == knobComponent && parameter)
        {
            // Convert normalized knob value (0-1) back to parameter range
            float denormalizedValue = parameter->convertFrom0to1(knob->getValue());
            
            // Update APVTS parameter
            *parameter = denormalizedValue;
        }
    }
    
private:
    juce::Component::SafePointer<RotaryKnobComponent> knobComponent;
    juce::AudioProcessorValueTreeState& apvtsRef;
    juce::String parameterID;
    juce::AudioParameterFloat* parameter = nullptr;
};

// Helper to load spritesheet by filename
static juce::Image loadSpritesheetFromAssets(const juce::String& filename)
{
    // Try multiple possible locations
    juce::File exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    
    // Try location 1: exe_dir/../art assets/filename
    juce::File projDir = exeDir.getParentDirectory();
    juce::File spriteFile = projDir.getChildFile("art assets").getChildFile(filename);
    
    if (spriteFile.existsAsFile())
    {
        DBG("Loading spritesheet from: " + spriteFile.getFullPathName());
        return juce::ImageCache::getFromFile(spriteFile);
    }
    
    // Try location 2: exe_dir/../../art assets/filename (for deeper build folders)
    spriteFile = exeDir.getParentDirectory().getParentDirectory().getChildFile("art assets").getChildFile(filename);
    if (spriteFile.existsAsFile())
    {
        DBG("Loading spritesheet from: " + spriteFile.getFullPathName());
        return juce::ImageCache::getFromFile(spriteFile);
    }
    
    // Try location 3: exe_dir/../../../art assets/filename (for even deeper build folders)
    spriteFile = exeDir.getParentDirectory().getParentDirectory().getParentDirectory().getChildFile("art assets").getChildFile(filename);
    if (spriteFile.existsAsFile())
    {
        DBG("Loading spritesheet from: " + spriteFile.getFullPathName());
        return juce::ImageCache::getFromFile(spriteFile);
    }
    
    // Try location 4: exe_dir/../../../../art assets/filename (for very deep build folders like Release/Standalone Plugin)
    spriteFile = exeDir.getParentDirectory().getParentDirectory().getParentDirectory().getParentDirectory().getChildFile("art assets").getChildFile(filename);
    if (spriteFile.existsAsFile())
    {
        DBG("Loading spritesheet from: " + spriteFile.getFullPathName());
        return juce::ImageCache::getFromFile(spriteFile);
    }
    
    // Try location 5: exe_dir/../../../../../art assets/filename (for even deeper build folders)
    spriteFile = exeDir.getParentDirectory().getParentDirectory().getParentDirectory().getParentDirectory().getParentDirectory().getChildFile("art assets").getChildFile(filename);
    if (spriteFile.existsAsFile())
    {
        DBG("Loading spritesheet from: " + spriteFile.getFullPathName());
        return juce::ImageCache::getFromFile(spriteFile);
    }
    
    DBG("WARNING: Could not find spritesheet: " + filename);
    DBG("Searched in: " + exeDir.getParentDirectory().getChildFile("art assets").getFullPathName());
    
    // Fallback: return null image so fallback rendering is used
    return juce::Image();
}

//==============================================================================
NewProjectAudioProcessorEditor::NewProjectAudioProcessorEditor (NewProjectAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    // Load per-knob spritesheets (16-frame vertical strips, 70x1120)
    juce::Image gainSprite   = loadSpritesheetFromAssets("1073_knob_GAIN_cyan_64.png");
    juce::Image lowSprite    = loadSpritesheetFromAssets("1073_knob_LOW_pink_64.png");
    juce::Image midSprite    = loadSpritesheetFromAssets("1073_knob_MID_white_64.png");
    juce::Image highSprite   = loadSpritesheetFromAssets("1073_knob_HIGH_pink_64.png");
    juce::Image outputSprite = loadSpritesheetFromAssets("1073_knob_OUTPUT_cyan_64.png");

    // Read persisted UI state from processor (colours/tooltips)
    gainTint    = audioProcessor.getGainTint();
    lowGainTint = audioProcessor.getLowGainTint();
    midGainTint = audioProcessor.getMidGainTint();
    highGainTint= audioProcessor.getHighGainTint();
    outputTint  = audioProcessor.getOutputTint();
    tooltipsEnabled = audioProcessor.getTooltipsEnabled();
    juce::Colour currentEQCurve = audioProcessor.getEqCurveColour();
    juce::Colour currentFreqLine = audioProcessor.getFreqLineColour();

    // --- Input Gain (CYAN) ---
    gainKnob = std::make_unique<RotaryKnobComponent>(-24.0f, 24.0f, 0.0f);
    gainKnob->setLabel("GAIN");
    if (!gainSprite.isNull())
        gainKnob->setKnobImage(gainSprite, 64, true, false);
    addAndMakeVisible(*gainKnob);
    gainKnobAttachment = std::make_unique<RotaryKnobAttachment>(
        gainKnob.get(), audioProcessor.apvts, "GAIN",
        dynamic_cast<juce::AudioParameterFloat*>(audioProcessor.apvts.getParameter("GAIN")));

    // --- Band Gains ---
    // Low Gain (PINK)
    lowGainKnob = std::make_unique<RotaryKnobComponent>(-16.0f, 16.0f, 0.0f);
    lowGainKnob->setLabel("LOW GAIN");
    if (!lowSprite.isNull()) lowGainKnob->setKnobImage(lowSprite, 64, true, false);
    addAndMakeVisible(*lowGainKnob);
    lowGainKnobAttachment = std::make_unique<RotaryKnobAttachment>(
        lowGainKnob.get(), audioProcessor.apvts, "LOW_GAIN",
        dynamic_cast<juce::AudioParameterFloat*>(audioProcessor.apvts.getParameter("LOW_GAIN")));
    
    // Mid Gain (WHITE)
    midGainKnob = std::make_unique<RotaryKnobComponent>(-18.0f, 18.0f, 0.0f);
    midGainKnob->setLabel("MID GAIN");
    if (!midSprite.isNull()) midGainKnob->setKnobImage(midSprite, 64, true, false);
    addAndMakeVisible(*midGainKnob);
    midGainKnobAttachment = std::make_unique<RotaryKnobAttachment>(
        midGainKnob.get(), audioProcessor.apvts, "MID_GAIN",
        dynamic_cast<juce::AudioParameterFloat*>(audioProcessor.apvts.getParameter("MID_GAIN")));
    
    // High Gain (PINK)
    highGainKnob = std::make_unique<RotaryKnobComponent>(-16.0f, 16.0f, 0.0f);
    highGainKnob->setLabel("HIGH GAIN");
    if (!highSprite.isNull()) highGainKnob->setKnobImage(highSprite, 64, true, false);
    addAndMakeVisible(*highGainKnob);
    highGainKnobAttachment = std::make_unique<RotaryKnobAttachment>(
        highGainKnob.get(), audioProcessor.apvts, "HIGH_GAIN",
        dynamic_cast<juce::AudioParameterFloat*>(audioProcessor.apvts.getParameter("HIGH_GAIN")));

    // --- Output Trim (CYAN) ---
    outputKnob = std::make_unique<RotaryKnobComponent>(-24.0f, 24.0f, 0.0f);
    outputKnob->setLabel("OUTPUT");
    if (!outputSprite.isNull()) outputKnob->setKnobImage(outputSprite, 64, true, false);
    addAndMakeVisible(*outputKnob);
    outputKnobAttachment = std::make_unique<RotaryKnobAttachment>(
        outputKnob.get(), audioProcessor.apvts, "OUTPUT",
        dynamic_cast<juce::AudioParameterFloat*>(audioProcessor.apvts.getParameter("OUTPUT")));

    // --- EQ Curve Visualizer ---
    eqCurve = std::make_unique<EQCurveComponent>(audioProcessor);
    eqCurve->setEQCurveColour(currentEQCurve);
    eqCurve->setFrequencyLineColour(currentFreqLine);
    addAndMakeVisible(*eqCurve);

    // Apply restored knob colors
    if (!gainTint.isTransparent())    gainKnob->setKnobColour(gainTint); else gainKnob->resetKnobColour();
    if (!lowGainTint.isTransparent()) lowGainKnob->setKnobColour(lowGainTint); else lowGainKnob->resetKnobColour();
    if (!midGainTint.isTransparent()) midGainKnob->setKnobColour(midGainTint); else midGainKnob->resetKnobColour();
    if (!highGainTint.isTransparent()) highGainKnob->setKnobColour(highGainTint); else highGainKnob->resetKnobColour();
    if (!outputTint.isTransparent())  outputKnob->setKnobColour(outputTint); else outputKnob->resetKnobColour();

    // Settings button (opens RGB input)
    settingsButton = std::make_unique<juce::TextButton>("SET");
    settingsButton->setTooltip("Open knob colour settings");
    settingsButton->onClick = [this]
    {
        std::array<juce::Colour, 5> colours = { gainTint, lowGainTint, midGainTint, highGainTint, outputTint };
        juce::Colour currentEQCurve = audioProcessor.getEqCurveColour();
        juce::Colour currentFreqLine = audioProcessor.getFreqLineColour();
        
        auto panel = std::make_unique<ColourSettingsPanel>(
            colours,
            currentEQCurve,
            currentFreqLine,
            tooltipsEnabled,
            [this](ColourSettingsPanel::KnobId knobId, juce::Colour c)
            {
                switch (knobId) {
                    case ColourSettingsPanel::GAIN:
                        gainTint = c;
                        audioProcessor.setGainTint(c);
                        if (c.isTransparent()) gainKnob->resetKnobColour();
                        else gainKnob->setKnobColour(c);
                        break;
                    case ColourSettingsPanel::LOW_GAIN:
                        lowGainTint = c;
                        audioProcessor.setLowGainTint(c);
                        if (c.isTransparent()) lowGainKnob->resetKnobColour();
                        else lowGainKnob->setKnobColour(c);
                        break;
                    case ColourSettingsPanel::MID_GAIN:
                        midGainTint = c;
                        audioProcessor.setMidGainTint(c);
                        if (c.isTransparent()) midGainKnob->resetKnobColour();
                        else midGainKnob->setKnobColour(c);
                        break;
                    case ColourSettingsPanel::HIGH_GAIN:
                        highGainTint = c;
                        audioProcessor.setHighGainTint(c);
                        if (c.isTransparent()) highGainKnob->resetKnobColour();
                        else highGainKnob->setKnobColour(c);
                        break;
                    case ColourSettingsPanel::OUTPUT:
                        outputTint = c;
                        audioProcessor.setOutputTint(c);
                        if (c.isTransparent()) outputKnob->resetKnobColour();
                        else outputKnob->setKnobColour(c);
                        break;
                }
            },
            [this](juce::Colour eqCurveColour, juce::Colour freqLineColour)
            {
                if (eqCurve)
                {
                    eqCurve->setEQCurveColour(eqCurveColour);
                    eqCurve->setFrequencyLineColour(freqLineColour);
                    audioProcessor.setEqCurveColour(eqCurveColour);
                    audioProcessor.setFreqLineColour(freqLineColour);
                }
            },
            [this](bool enabled)
            {
                tooltipsEnabled = enabled;
                audioProcessor.setTooltipsEnabled(enabled);
                updateTooltips();
            });
        
        panel->setSize(650, 560);
        juce::CallOutBox::launchAsynchronously(std::move(panel), settingsButton->getScreenBounds(), nullptr);
    };
    addAndMakeVisible(*settingsButton);

#if JUCE_STANDALONE_APPLICATION
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
        holder->getMuteInputValue().setValue(false);
#endif

    // Audio Settings button (for selecting input/output devices in standalone)
    audioSettingsButton = std::make_unique<juce::TextButton>("AUDIO");
    audioSettingsButton->setTooltip("Configure audio input/output devices");
    audioSettingsButton->onClick = [this]
    {
#if JUCE_STANDALONE_APPLICATION
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
        {
            holder->getMuteInputValue().setValue(false);
            holder->showAudioSettingsDialog();
            return;
        }
#endif
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::InfoIcon,
            "Audio Settings",
            "Standalone audio settings are unavailable in this build.\n"
            "Please check your system audio input/output devices.\n\n"
            "Or click the 'TEST' button to generate a 1kHz test tone.");
    };
    audioSettingsButton->setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    addAndMakeVisible(*audioSettingsButton);

    // Test tone button (diagnostic - for verifying audio chain works)
    testToneButton = std::make_unique<juce::TextButton>("TEST");
    testToneButton->setTooltip("Toggle 1kHz test tone (-20dBFS)");
    testToneButton->setClickingTogglesState(true);
    testToneButton->onClick = [this]
    {
        audioProcessor.setTestToneEnabled(testToneButton->getToggleState());
        testToneButton->setColour(juce::TextButton::buttonColourId, 
                                   testToneButton->getToggleState() ? juce::Colour(0xff00ff00) : juce::Colours::darkgrey);
    };
    testToneButton->setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    addAndMakeVisible(*testToneButton);

    updateTooltips();

    setSize(900, 400);
}

NewProjectAudioProcessorEditor::~NewProjectAudioProcessorEditor()
{
}

// Tooltips currently disabled (setTooltip not available in this JUCE configuration)

//==============================================================================
void NewProjectAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Dark background with subtle gradient effect
    g.fillAll(juce::Colour(0xff1a1a1a));

    // Title
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("1073 PRE", 10, 10, 200, 25, juce::Justification::left);

    // Section Labels - aligned with equally spaced knobs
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
    int knobWidth = 70;
    int knobHeight = 70;
    int startY = 100;
    
    // Equally space 5 knobs across width: (880px usable / 5 knobs) = 176px per slot
    int slotWidth = 176;
    int leftMargin = 10;
    int knobCenterOffset = (slotWidth - knobWidth) / 2;  // Center knob within slot
    
    gainKnob->setBounds(leftMargin + knobCenterOffset, startY, knobWidth, knobHeight);
    lowGainKnob->setBounds(leftMargin + slotWidth + knobCenterOffset, startY, knobWidth, knobHeight);
    midGainKnob->setBounds(leftMargin + 2 * slotWidth + knobCenterOffset, startY, knobWidth, knobHeight);
    highGainKnob->setBounds(leftMargin + 3 * slotWidth + knobCenterOffset, startY, knobWidth, knobHeight);
    outputKnob->setBounds(leftMargin + 4 * slotWidth + knobCenterOffset, startY, knobWidth, knobHeight);

    if (settingsButton)
        settingsButton->setBounds(getWidth() - 140, 10, 50, 24);
    
    if (audioSettingsButton)
        audioSettingsButton->setBounds(getWidth() - 90, 10, 50, 24);
    
    if (testToneButton)
        testToneButton->setBounds(getWidth() - 40, 10, 40, 24);

    // EQ Curve at bottom
    int eqCurveY = 200;
    int eqCurveHeight = getHeight() - eqCurveY - 10;
    eqCurve->setBounds(10, eqCurveY, getWidth() - 20, eqCurveHeight);
}

void NewProjectAudioProcessorEditor::updateTooltips()
{
    // Tooltips disabled due to macro conflict with Windows SDK
    // JUCE's setTooltip API appears unavailable or renamed in this configuration
    /*
    auto setTip = [this](juce::Component* component, const juce::String& text)
    {
        if (component && tooltipsEnabled)
            component->setTooltip(text);
        else if (component)
            component->setTooltip(juce::String());
    };

    setTip(gainKnob.get(), "Input gain (-24dB to +24dB). Drives saturation before EQ.");
    setTip(lowGainKnob.get(), "Low shelf gain (-16dB to +16dB). Use EQ graph for frequency.");
    setTip(midGainKnob.get(), "Mid peak gain (-18dB to +18dB). Use EQ graph for frequency.");
    setTip(highGainKnob.get(), "High shelf gain (-16dB to +16dB). Use EQ graph for frequency.");
    setTip(outputKnob.get(), "Output trim (-24dB to +24dB). Final level after EQ.");
    setTip(eqCurve.get(), "Drag handles to change frequency. Mouse wheel adjusts Q (curvature).");
    setTip(settingsButton.get(), "Open colour settings and toggle tooltips.");
    */
}

void NewProjectAudioProcessorEditor::applyTintToKnobs()
{
    // Per-knob tints are now applied individually in the settings callback
    // This method is kept for compatibility but individual colors are handled above
}
