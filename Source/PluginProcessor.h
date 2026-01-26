/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

//==============================================================================
/**
*/
class NewProjectAudioProcessor  : public juce::AudioProcessor
{
public:
    //==============================================================================
    NewProjectAudioProcessor();
    ~NewProjectAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Public access to APVTS for editor
    juce::AudioProcessorValueTreeState apvts;    
    // --- Spectrum data for UI visualization ---
    static constexpr int spectrumSize = 512;
    std::array<std::atomic<float>, spectrumSize> spectrumData;
    
    // Get spectrum magnitude at a given frequency (0.0-1.0 range for normalized frequency)
    float getSpectrumMagnitude(float normalizedFreq) const;
    
    // Get current peak value for auto-scaling
    float getSpectrumPeak() const { return spectrumPeak.load(std::memory_order_acquire); }
    
  private:
    //==============================================================================
    // --- DSP Objects ---
    juce::dsp::IIR::Filter<float> hpfFilter;
    juce::dsp::IIR::Filter<float> lowShelfFilter;
    juce::dsp::IIR::Filter<float> midBandFilter;
    
    // --- Spectrum Analysis (FFT-based) ---
    static constexpr int fftOrder = 11;  // 2^11 = 2048 samples
    static constexpr int fftSize = 1 << fftOrder;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, fftSize * 2> fftData;  // Real + imaginary parts
    int fftPos = 0;
    juce::AbstractFifo fifo;
    
    // Store the spec (sample rate, block size, channels)
    juce::dsp::ProcessSpec spec;
    
    // --- Auto-scaling for spectrum display ---
    std::atomic<float> spectrumPeak{-60.0f};
    
    // --- Helper Functions ---
    void updateFilters();
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    
    // --- Parameter Pointers ---
    // Input Gain
    std::atomic<float>* gainParam = nullptr;
    std::atomic<float>* outputTrimParam = nullptr;

    // Low Shelf (continuous freq + Q)
    std::atomic<float>* lowFreqParam = nullptr;
    std::atomic<float>* lowGainParam = nullptr;
    std::atomic<float>* lowQParam = nullptr;

    // Mid Peak
    std::atomic<float>* midFreqParam = nullptr;
    std::atomic<float>* midGainParam = nullptr;
    std::atomic<float>* midQParam = nullptr;

    // High Shelf (continuous freq + Q)
    juce::dsp::IIR::Filter<float> highShelfFilter;
    std::atomic<float>* highFreqParam = nullptr;
    std::atomic<float>* highGainParam = nullptr;
    std::atomic<float>* highQParam = nullptr;
    
    // --- Parameter caching for change detection ---
    float lastGain = 0.0f;
    float lastOutput = 0.0f;
    float lastLowFreq = 60.0f;
    float lastLowGain = 0.0f;
    float lastLowQ = 0.707f;
    float lastMidFreq = 1600.0f;
    float lastMidGain = 0.0f;
    float lastMidQ = 1.2f;
    float lastHighFreq = 12000.0f;
    float lastHighGain = 0.0f;
    float lastHighQ = 0.707f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NewProjectAudioProcessor)
};
