/*
  ==============================================================================

    EQ Curve Component - Visual representation of the EQ curve

  ==============================================================================
*/

#include "EQCurveComponent.h"
#include <cmath>

namespace
{
    constexpr float minDisplayDb = -18.0f;
    constexpr float maxDisplayDb = 18.0f;
    constexpr float minGraphFreq = 20.0f;
    constexpr float maxGraphFreq = 20000.0f;
}

EQCurveComponent::EQCurveComponent(NewProjectAudioProcessor& processor)
    : audioProcessor(processor)
{
    bands = {
        { "LOW_FREQ",  "LOW_GAIN",  "LOW_Q",  "Low",  juce::Colour(0xff7fc97f), -16.0f, 16.0f },
        { "MID_FREQ",  "MID_GAIN",  "MID_Q",  "Mid",  juce::Colour(0xffbeaed4), -18.0f, 18.0f },
        { "HIGH_FREQ", "HIGH_GAIN", "HIGH_Q", "High", juce::Colour(0xff386cb0), -16.0f, 16.0f }
    };

    // Pick up any persisted colours from processor defaults
    eqCurveColour = audioProcessor.getEqCurveColour();
    freqLineColour = audioProcessor.getFreqLineColour();

    for (auto& band : bands)
    {
        audioProcessor.apvts.addParameterListener(band.freqId, this);
        audioProcessor.apvts.addParameterListener(band.gainId, this);
        audioProcessor.apvts.addParameterListener(band.qId, this);
    }

    // Start timer for live spectrum updates (5 fps for lower CPU load)
    startTimerHz(5);
}

EQCurveComponent::~EQCurveComponent()
{
    for (auto& band : bands)
    {
        audioProcessor.apvts.removeParameterListener(band.freqId, this);
        audioProcessor.apvts.removeParameterListener(band.gainId, this);
        audioProcessor.apvts.removeParameterListener(band.qId, this);
    }
}

float EQCurveComponent::xToFrequency(float x, const juce::Rectangle<int>& bounds) const
{
    float norm = juce::jlimit(0.0f, 1.0f, (x - bounds.getX()) / (float)bounds.getWidth());
    return minGraphFreq * std::pow(maxGraphFreq / minGraphFreq, norm);
}

float EQCurveComponent::frequencyToX(float freq, const juce::Rectangle<int>& bounds) const
{
    float norm = std::log(freq / minGraphFreq) / std::log(maxGraphFreq / minGraphFreq);
    norm = juce::jlimit(0.0f, 1.0f, norm);
    return bounds.getX() + norm * bounds.getWidth();
}

float EQCurveComponent::yToGain(float y, const juce::Rectangle<int>& bounds, float gainMin, float gainMax) const
{
    float norm = juce::jlimit(0.0f, 1.0f, (bounds.getBottom() - y) / (float)bounds.getHeight());
    float db = gainMin + norm * (gainMax - gainMin);
    return db;
}

float EQCurveComponent::gainToY(float gainDb, const juce::Rectangle<int>& bounds, float gainMin, float gainMax) const
{
    float norm = (gainDb - gainMin) / (gainMax - gainMin);
    norm = juce::jlimit(0.0f, 1.0f, norm);
    return bounds.getBottom() - norm * bounds.getHeight();
}

float EQCurveComponent::calculateMagnitude(float frequency) const
{
    // Pull current values
    auto* lowFreqParam  = audioProcessor.apvts.getRawParameterValue("LOW_FREQ");
    auto* lowGainParam  = audioProcessor.apvts.getRawParameterValue("LOW_GAIN");
    auto* lowQParam     = audioProcessor.apvts.getRawParameterValue("LOW_Q");
    auto* midFreqParam  = audioProcessor.apvts.getRawParameterValue("MID_FREQ");
    auto* midGainParam  = audioProcessor.apvts.getRawParameterValue("MID_GAIN");
    auto* midQParam     = audioProcessor.apvts.getRawParameterValue("MID_Q");
    auto* highFreqParam = audioProcessor.apvts.getRawParameterValue("HIGH_FREQ");
    auto* highGainParam = audioProcessor.apvts.getRawParameterValue("HIGH_GAIN");
    auto* highQParam    = audioProcessor.apvts.getRawParameterValue("HIGH_Q");

    float lowFreq  = lowFreqParam->load();
    float lowGain  = juce::Decibels::decibelsToGain(lowGainParam->load());
    float lowQ     = juce::jlimit(0.2f, 2.0f, lowQParam->load());

    float midFreq  = midFreqParam->load();
    float midGain  = juce::Decibels::decibelsToGain(midGainParam->load());
    float midQ     = juce::jlimit(0.2f, 8.0f, midQParam->load());

    float highFreq = highFreqParam->load();
    float highGain = juce::Decibels::decibelsToGain(highGainParam->load());
    float highQ    = juce::jlimit(0.2f, 2.0f, highQParam->load());

    float magnitude = 1.0f;

    // Low shelf approximation
    {
        float logFreq = std::log2(frequency / lowFreq);
        float transition = 1.0f / (1.0f + std::exp(2.0f * logFreq / lowQ));
        magnitude *= (1.0f - transition) * lowGain + transition;
    }

    // Mid peak approximation
    {
        float logDist = std::abs(std::log2(frequency / midFreq));
        float width = juce::jmax(0.001f, 0.5f / midQ);
        float peak = 1.0f + (midGain - 1.0f) / (1.0f + std::pow(logDist / width, 2));
        magnitude *= peak;
    }

    // High shelf approximation
    {
        float logFreq = std::log2(frequency / highFreq);
        float transition = 1.0f / (1.0f + std::exp(-2.0f * logFreq / highQ));
        magnitude *= (1.0f - transition) + transition * highGain;
    }

    return magnitude;
}

void EQCurveComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().reduced(5);
    
    // Background with border
    g.fillAll(juce::Colour(0xff2a2a2a));
    g.setColour(juce::Colour(0xff555555));
    g.drawRect(bounds, 1);
    
    // Grid
    g.setColour(juce::Colour(0xff444444));
    g.setOpacity(0.3f);
    float freqs[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    for (float freq : freqs) {
        float xPos = frequencyToX(freq, bounds);
        if (xPos > bounds.getX() && xPos < bounds.getRight())
            g.drawVerticalLine((int)xPos, bounds.getY(), bounds.getBottom());
    }
    for (int db = (int)minDisplayDb; db <= (int)maxDisplayDb; db += 6) {
        g.setColour(db == 0 ? juce::Colour(0xff666666) : juce::Colour(0xff444444));
        g.setOpacity(db == 0 ? 0.8f : 0.3f);
        float normalizedDb = (db - minDisplayDb) / (maxDisplayDb - minDisplayDb);
        int yPos = bounds.getBottom() - (int)(normalizedDb * bounds.getHeight());
        g.drawHorizontalLine(yPos, bounds.getX(), bounds.getRight());
    }
    
    // Spectrum
    juce::Path spectrumPath;
    float spectrumPeak = audioProcessor.getSpectrumPeak();
    float topDb = juce::jmax(spectrumPeak + 6.0f, -30.0f);
    float bottomDb = topDb - 66.0f;
    spectrumPath.startNewSubPath((float)bounds.getX(), (float)bounds.getBottom());
    for (int x = bounds.getX(); x <= bounds.getRight(); ++x) {
        float normalizedX = (float)(x - bounds.getX()) / (float)bounds.getWidth();
        float spectrumDb = audioProcessor.getSpectrumMagnitude(normalizedX);
        spectrumDb = juce::jlimit(bottomDb, topDb, spectrumDb);
        spectrumDb = ((spectrumDb - bottomDb) / (topDb - bottomDb)) * (maxDisplayDb - minDisplayDb) + minDisplayDb;
        float normalizedDb = (spectrumDb - minDisplayDb) / (maxDisplayDb - minDisplayDb);
        int y = bounds.getBottom() - (int)(normalizedDb * bounds.getHeight());
        spectrumPath.lineTo((float)x, (float)y);
    }
    spectrumPath.lineTo((float)bounds.getRight(), (float)bounds.getBottom());
    spectrumPath.closeSubPath();
    g.setColour(freqLineColour);
    g.setOpacity(0.3f);
    g.fillPath(spectrumPath);
    g.setOpacity(0.6f);
    g.strokePath(spectrumPath, juce::PathStrokeType(2.0f));

    // EQ curve
    juce::Path curvePath;
    bool firstPoint = true;
    for (int x = bounds.getX(); x <= bounds.getRight(); ++x) {
        float frequency = xToFrequency((float)x, bounds);
        float magnitude = calculateMagnitude(frequency);
        float magnitudeDb = juce::Decibels::gainToDecibels(magnitude);
        magnitudeDb = juce::jlimit(minDisplayDb, maxDisplayDb, magnitudeDb);
        float normalizedDb = (magnitudeDb - minDisplayDb) / (maxDisplayDb - minDisplayDb);
        int y = bounds.getBottom() - (int)(normalizedDb * bounds.getHeight());
        if (firstPoint) { curvePath.startNewSubPath((float)x, (float)y); firstPoint = false; }
        else           { curvePath.lineTo((float)x, (float)y); }
    }
    g.setColour(eqCurveColour);
    g.setOpacity(1.0f);
    g.strokePath(curvePath, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved));

    // Handles
    for (size_t i = 0; i < bands.size(); ++i)
    {
        auto& b = bands[i];
        auto* freqParam = audioProcessor.apvts.getRawParameterValue(b.freqId);
        auto* gainParam = audioProcessor.apvts.getRawParameterValue(b.gainId);
        float x = frequencyToX(freqParam->load(), bounds);
        float y = gainToY(gainParam->load(), bounds, b.gainMin, b.gainMax);
        float radius = 8.0f;
        g.setColour(b.colour.withAlpha(0.8f));
        g.fillEllipse(x - radius, y - radius, radius * 2.0f, radius * 2.0f);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.drawEllipse(x - radius, y - radius, radius * 2.0f, radius * 2.0f, 1.5f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        g.drawFittedText(b.name, (int)(x - 18), (int)(y - 6), 36, 12, juce::Justification::centred, 1);
    }

    // Labels
    g.setColour(juce::Colours::white.withAlpha(0.7f));
    g.setFont(juce::FontOptions(9.0f));
    g.drawText("20Hz", bounds.getX(), bounds.getBottom() - 14, 40, 12, juce::Justification::centredLeft);
    g.drawText("20kHz", bounds.getRight() - 50, bounds.getBottom() - 14, 50, 12, juce::Justification::centredRight);
    int zeroDbY = bounds.getBottom() - (int)((0.0f - minDisplayDb) / (maxDisplayDb - minDisplayDb) * bounds.getHeight());
    g.drawText("0dB", bounds.getX() - 35, zeroDbY - 6, 30, 12, juce::Justification::centredRight);
}

void EQCurveComponent::resized()
{
    repaint();
}

void EQCurveComponent::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::ignoreUnused(parameterID, newValue);
    repaint();
}

void EQCurveComponent::timerCallback()
{
    repaint();
}

// Mouse handling for draggable handles
void EQCurveComponent::mouseDown(const juce::MouseEvent& event)
{
    auto bounds = getLocalBounds().reduced(5);
    float bestDist = 1e9f;
    int bestIndex = -1;

    for (size_t i = 0; i < bands.size(); ++i)
    {
        auto& b = bands[i];
        auto* freqParam = audioProcessor.apvts.getRawParameterValue(b.freqId);
        auto* gainParam = audioProcessor.apvts.getRawParameterValue(b.gainId);
        float x = frequencyToX(freqParam->load(), bounds);
        float y = gainToY(gainParam->load(), bounds, b.gainMin, b.gainMax);
        float dist = juce::Point<float>(x, y).getDistanceFrom(event.position);
        if (dist < bestDist && dist < 15.0f)
        {
            bestDist = dist;
            bestIndex = (int)i;
            dragStart = event.position;
            startFreq = freqParam->load();
            if (auto* fp = audioProcessor.apvts.getParameter(b.freqId)) fp->beginChangeGesture();
        }
    }

    activeHandle = bestIndex;
}

void EQCurveComponent::mouseDrag(const juce::MouseEvent& event)
{
    if (activeHandle < 0) return;

    auto bounds = getLocalBounds().reduced(5);
    auto& b = bands[(size_t)activeHandle];
    auto* freqParam = audioProcessor.apvts.getParameter(b.freqId);

    auto delta = event.position - dragStart;
    float newX = frequencyToX(startFreq, bounds) + delta.x;
    float newFreq = xToFrequency(newX, bounds);

    if (freqParam)
    {
        freqParam->setValueNotifyingHost(freqParam->getNormalisableRange().convertTo0to1(newFreq));
    }
}

void EQCurveComponent::mouseUp(const juce::MouseEvent& event)
{
    juce::ignoreUnused(event);
    if (activeHandle >= 0)
    {
        auto& b = bands[(size_t)activeHandle];
        if (auto* fp = audioProcessor.apvts.getParameter(b.freqId)) fp->endChangeGesture();
    }
    activeHandle = -1;
}

bool EQCurveComponent::keyPressed (const juce::KeyPress& key)
{
    juce::ignoreUnused(key);
    return false;
}

void EQCurveComponent::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    auto bounds = getLocalBounds().reduced(5);
    float bestDist = 1e9f;
    int bestIndex = -1;

    for (size_t i = 0; i < bands.size(); ++i)
    {
        auto& b = bands[i];
        auto* freqParam = audioProcessor.apvts.getRawParameterValue(b.freqId);
        auto* gainParam = audioProcessor.apvts.getRawParameterValue(b.gainId);
        float x = frequencyToX(freqParam->load(), bounds);
        float y = gainToY(gainParam->load(), bounds, b.gainMin, b.gainMax);
        float dist = juce::Point<float>(x, y).getDistanceFrom(event.position);
        if (dist < bestDist && dist < 20.0f)
        {
            bestDist = dist;
            bestIndex = (int)i;
        }
    }

    if (bestIndex >= 0)
    {
        auto& b = bands[(size_t)bestIndex];
        if (auto* qParam = audioProcessor.apvts.getParameter(b.qId))
        {
            float deltaQ = wheel.deltaY * 0.2f;
            float current = qParam->convertFrom0to1(qParam->getValue());
            float newQ = juce::jlimit(qParam->getNormalisableRange().start, qParam->getNormalisableRange().end, current + deltaQ);
            qParam->beginChangeGesture();
            qParam->setValueNotifyingHost(qParam->getNormalisableRange().convertTo0to1(newQ));
            qParam->endChangeGesture();
        }
    }
}
