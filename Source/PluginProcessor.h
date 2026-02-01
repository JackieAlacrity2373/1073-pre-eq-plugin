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

    // --- UI State (colours, tooltips) ---
    juce::Colour getGainTint() const { return gainTint; }
    juce::Colour getLowGainTint() const { return lowGainTint; }
    juce::Colour getMidGainTint() const { return midGainTint; }
    juce::Colour getHighGainTint() const { return highGainTint; }
    juce::Colour getOutputTint() const { return outputTint; }
    juce::Colour getEqCurveColour() const { return eqCurveColour; }
    juce::Colour getFreqLineColour() const { return freqLineColour; }
    bool getTooltipsEnabled() const { return tooltipsEnabled; }

    void setGainTint(juce::Colour c)      { gainTint = c; apvts.state.setProperty("gainTint", (int)c.getARGB(), nullptr); }
    void setLowGainTint(juce::Colour c)   { lowGainTint = c; apvts.state.setProperty("lowGainTint", (int)c.getARGB(), nullptr); }
    void setMidGainTint(juce::Colour c)   { midGainTint = c; apvts.state.setProperty("midGainTint", (int)c.getARGB(), nullptr); }
    void setHighGainTint(juce::Colour c)  { highGainTint = c; apvts.state.setProperty("highGainTint", (int)c.getARGB(), nullptr); }
    void setOutputTint(juce::Colour c)    { outputTint = c; apvts.state.setProperty("outputTint", (int)c.getARGB(), nullptr); }
    void setEqCurveColour(juce::Colour c) { eqCurveColour = c; apvts.state.setProperty("eqCurveColour", (int)c.getARGB(), nullptr); }
    void setFreqLineColour(juce::Colour c){ freqLineColour = c; apvts.state.setProperty("freqLineColour", (int)c.getARGB(), nullptr); }
    void setTooltipsEnabled(bool enabled) { tooltipsEnabled = enabled; apvts.state.setProperty("tooltipsEnabled", enabled, nullptr); }

    //==============================================================================
    // Public access to APVTS for editor
    juce::AudioProcessorValueTreeState apvts;    
    // --- Spectrum data for UI visualization ---
    static constexpr int spectrumSize = 256;
    std::array<std::atomic<float>, spectrumSize> spectrumData;
    
    // Get spectrum magnitude at a given frequency (0.0-1.0 range for normalized frequency)
    float getSpectrumMagnitude(float normalizedFreq) const;
    
    // Get current peak value for auto-scaling
    float getSpectrumPeak() const { return spectrumPeak.load(std::memory_order_acquire); }

    // Update spectrum data from audio FIFO (call on UI/timer thread)
    void updateSpectrum();
    
    // Test tone generation (diagnostic)
    void setTestToneEnabled(bool enabled) { testToneEnabled = enabled; }
    bool isTestToneEnabled() const { return testToneEnabled; }
    
  private:
    //==============================================================================
    // --- DSP Objects ---
    using IIRFilter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                     juce::dsp::IIR::Coefficients<float>>;
    IIRFilter hpfFilter;
    IIRFilter lowShelfFilter;
    IIRFilter midBandFilter;
    
    // --- Spectrum Analysis (FFT-based) ---
    static constexpr int fftOrder = 10;  // 2^10 = 1024 samples (lighter CPU)
    static constexpr int fftSize = 1 << fftOrder;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, fftSize * 2> fftData;  // Real + imaginary parts
    int fftPos = 0;
    juce::AbstractFifo fifo;
    std::array<float, fftSize> fifoBuffer;

    class SpectrumThread : public juce::Thread
    {
    public:
      explicit SpectrumThread(NewProjectAudioProcessor& owner)
        : juce::Thread("SpectrumThread"), processor(owner)
      {
      }

      void run() override
      {
        while (! threadShouldExit())
        {
          if (processor.fifo.getNumReady() >= fftSize)
            processor.updateSpectrum();
          else
            wait(5);
        }
      }

    private:
      NewProjectAudioProcessor& processor;
    };

    std::unique_ptr<SpectrumThread> spectrumThread;

    // Oversampling for saturation stage
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    
    // Store the spec (sample rate, block size, channels)
    juce::dsp::ProcessSpec spec;
    
    // --- Auto-scaling for spectrum display ---
    std::atomic<float> spectrumPeak{-60.0f};
    
    // --- Helper Functions ---
    void updateFilters(int numSamples);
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
    IIRFilter highShelfFilter;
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

    // --- Smoothed gain to reduce zipper noise ---
    juce::LinearSmoothedValue<float> gainSmoothed;
    juce::LinearSmoothedValue<float> outputSmoothed;

    // --- Smoothed EQ parameters to reduce zipper noise ---
    juce::LinearSmoothedValue<float> lowFreqSmoothed;
    juce::LinearSmoothedValue<float> lowGainSmoothed;
    juce::LinearSmoothedValue<float> lowQSmoothed;
    juce::LinearSmoothedValue<float> midFreqSmoothed;
    juce::LinearSmoothedValue<float> midGainSmoothed;
    juce::LinearSmoothedValue<float> midQSmoothed;
    juce::LinearSmoothedValue<float> highFreqSmoothed;
    juce::LinearSmoothedValue<float> highGainSmoothed;
    juce::LinearSmoothedValue<float> highQSmoothed;

    // --- UI State cache (persisted via state) ---
    juce::Colour gainTint { juce::Colours::transparentBlack };
    juce::Colour lowGainTint { juce::Colours::transparentBlack };
    juce::Colour midGainTint { juce::Colours::transparentBlack };
    juce::Colour highGainTint { juce::Colours::transparentBlack };
    juce::Colour outputTint { juce::Colours::transparentBlack };
    juce::Colour eqCurveColour { juce::Colour(0xff00ff00) };
    juce::Colour freqLineColour { juce::Colour(0xff3399ff) };
    bool tooltipsEnabled { true };
    
    // Test tone generation
    bool testToneEnabled { false };
    double testTonePhase { 0.0 };
    float testToneFadeGain { 0.0f };  // Fade envelope to prevent clicks
    static constexpr double testToneFrequency = 1000.0;  // 1kHz sine wave

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NewProjectAudioProcessor)
};
