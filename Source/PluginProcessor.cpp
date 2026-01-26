/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NewProjectAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // 1. Input Gain (0 to 24dB)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "GAIN", 
        "Input Gain", 
        -24.0f, 24.0f, 0.0f));

    // 2. Low Shelf (continuous frequency + Q)
    juce::NormalisableRange<float> lowFreqRange { 20.0f, 400.0f, 0.01f, 0.5f }; // log-ish
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "LOW_FREQ", "Low Freq", lowFreqRange, 60.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "LOW_GAIN", "Low Gain", -16.0f, 16.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "LOW_Q", "Low Q", 0.4f, 1.2f, 0.707f));

    // 3. Mid Peak (continuous frequency + Q)
    juce::NormalisableRange<float> midFreqRange { 200.0f, 7000.0f, 0.01f, 0.5f };
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "MID_FREQ", "Mid Freq", midFreqRange, 1600.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "MID_GAIN", "Mid Gain", -18.0f, 18.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "MID_Q", "Mid Q", 0.3f, 4.0f, 1.2f));

    // 4. High Shelf (continuous frequency + Q)
    juce::NormalisableRange<float> highFreqRange { 2000.0f, 18000.0f, 0.01f, 0.5f };
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "HIGH_FREQ", "High Freq", highFreqRange, 12000.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "HIGH_GAIN", "High Gain", -16.0f, 16.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "HIGH_Q", "High Q", 0.4f, 1.2f, 0.707f));

    // 5. Output Trim (-24dB to +24dB)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "OUTPUT", 
        "Output Trim", 
        -24.0f, 24.0f, 0.0f));

    return layout;
}

//==============================================================================
NewProjectAudioProcessor::NewProjectAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
       apvts (*this, nullptr, "Parameters", createParameterLayout()),
       fft(fftOrder),
       window(fftSize, juce::dsp::WindowingFunction<float>::hann),
       fifo(fftSize)
#endif
{
    // Link parameter pointers to actual parameters
    gainParam      = apvts.getRawParameterValue("GAIN");
    outputTrimParam= apvts.getRawParameterValue("OUTPUT");

    lowFreqParam   = apvts.getRawParameterValue("LOW_FREQ");
    lowGainParam   = apvts.getRawParameterValue("LOW_GAIN");
    lowQParam      = apvts.getRawParameterValue("LOW_Q");

    midFreqParam   = apvts.getRawParameterValue("MID_FREQ");
    midGainParam   = apvts.getRawParameterValue("MID_GAIN");
    midQParam      = apvts.getRawParameterValue("MID_Q");

    highFreqParam  = apvts.getRawParameterValue("HIGH_FREQ");
    highGainParam  = apvts.getRawParameterValue("HIGH_GAIN");
    highQParam     = apvts.getRawParameterValue("HIGH_Q");
    
    // Initialize FFT data
    std::fill(fftData.begin(), fftData.end(), 0.0f);
    fftPos = 0;
}

NewProjectAudioProcessor::~NewProjectAudioProcessor()
{
}

//==============================================================================
const juce::String NewProjectAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool NewProjectAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool NewProjectAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool NewProjectAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double NewProjectAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int NewProjectAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int NewProjectAudioProcessor::getCurrentProgram()
{
    return 0;
}

void NewProjectAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String NewProjectAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void NewProjectAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

//==============================================================================
void NewProjectAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Initialize the spec object
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = getTotalNumOutputChannels();

    // Prepare filters
    hpfFilter.prepare(spec);
    hpfFilter.reset();
    
    lowShelfFilter.prepare(spec);
    lowShelfFilter.reset();
    
    midBandFilter.prepare(spec);
    midBandFilter.reset();
    
    highShelfFilter.prepare(spec);
    highShelfFilter.reset();
    
    // Initialize FFT spectrum analysis
    fftPos = 0;
    std::fill(fftData.begin(), fftData.end(), 0.0f);
    
    // Initialize spectrum data to minimum display value
    for (auto& bin : spectrumData) {
        bin.store(-60.0f, std::memory_order_release);
    }
    
    // Update filter coefficients for the first time
    updateFilters();
}

void NewProjectAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool NewProjectAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only
    // load plugins that support stereo bus layouts.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif

void NewProjectAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Update filter settings on every block (in case parameters changed)
    updateFilters();
    
    // Get the gain value
    float gainFactor = juce::Decibels::decibelsToGain(gainParam->load());

    // Process each channel
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);

        // Process each sample in the block
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            // 1. Apply input gain
            float input = channelData[sample] * gainFactor;
            
            // 2. Saturation (improved soft-clipper for better stability)
            // Using tanh-like approximation for smoother saturation
            float saturated;
            if (std::abs(input) < 1.0f)
            {
                // Linear region for small signals
                saturated = input * (2.0f - std::abs(input));
            }
            else
            {
                // Soft knee saturation for large signals
                saturated = std::copysign(1.0f, input) * (2.0f - 1.0f / (1.0f + std::abs(input)));
            }

            // 3. High Pass Filter
            float hpfOut = hpfFilter.processSample(saturated);

            // 4. Low Shelf Filter
            float lowOut = lowShelfFilter.processSample(hpfOut);

            // 5. Mid Band Filter (The "Bell" filter)
            float midOut = midBandFilter.processSample(lowOut);

            // 6. High Shelf (12kHz Air) - The "secret sauce" of the 1073
            float highOut = highShelfFilter.processSample(midOut);

            // 7. Output Trim (Final Gain Stage)
            float trimFactor = juce::Decibels::decibelsToGain(outputTrimParam->load());
            float output = highOut * trimFactor;
            channelData[sample] = output;
        }
    }
    
    // 8. Spectrum Analysis - collect audio data for FFT
    if (buffer.getNumChannels() > 0)
    {
        auto* channelData = buffer.getReadPointer(0);
        
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            // Store sample in FFT buffer
            if (fftPos < fftSize)
            {
                fftData[fftPos] = channelData[sample];
                fftPos++;
                    
                    // When buffer is full, perform FFT
                    if (fftPos >= fftSize)
                    {
                        // Copy to processing buffer for FFT (preserve original for overlap)
                        std::array<float, fftSize * 2> processingBuffer;
                        std::copy(fftData.begin(), fftData.begin() + fftSize, processingBuffer.begin());
                        std::fill(processingBuffer.begin() + fftSize, processingBuffer.end(), 0.0f);
                        
                        // Apply windowing function
                        window.multiplyWithWindowingTable(processingBuffer.data(), fftSize);
                        
                        // Perform FFT
                        fft.performFrequencyOnlyForwardTransform(processingBuffer.data());
                        
                        // Convert FFT bins to spectrum display bins with smoothing
                        for (int i = 0; i < spectrumSize; ++i)
                        {
                            // Map display bin to FFT bin (logarithmic frequency scale)
                            float normalizedFreq = (float)i / (float)(spectrumSize - 1);
                            float freq = 20.0f * std::pow(20000.0f / 20.0f, normalizedFreq);
                            
                            // Use a safe default if sample rate not yet set
                            double sampleRate = spec.sampleRate > 0 ? spec.sampleRate : 48000.0;
                            float binFloat = (freq / (float)sampleRate) * (float)fftSize;
                            int bin = juce::jlimit(0, fftSize - 1, (int)binFloat);
                            
                            // Get magnitude (already computed by performFrequencyOnlyForwardTransform)
                            // Scale by FFT size and apply proper normalization
                            float magnitude = processingBuffer[bin] / (float)fftSize;
                            
                            // Apply moderate scaling for good visibility
                            magnitude *= 2.0f;
                            
                            // Convert to dB with proper floor
                            float dB = juce::Decibels::gainToDecibels(magnitude, -100.0f);
                            
                            // Apply moderate boost for visibility
                            dB = juce::jlimit(-60.0f, 6.0f, dB + 30.0f);
                            
                            // Smooth with previous value for stable display (average ~3 frames)
                            float current = spectrumData[i].load(std::memory_order_acquire);
                            float smoothed = current * 0.85f + dB * 0.15f;
                            spectrumData[i].store(smoothed, std::memory_order_release);
                        }
                        
                        // Track peak for auto-scaling - decay slowly if signal drops
                        auto maxIter = std::max_element(spectrumData.begin(), spectrumData.end(),
                            [](const std::atomic<float>& a, const std::atomic<float>& b) {
                                return a.load(std::memory_order_acquire) < b.load(std::memory_order_acquire);
                            });
                        float maxInThisFrame = maxIter->load(std::memory_order_acquire);
                        float currentPeak = spectrumPeak.load(std::memory_order_acquire);
                        float newPeak = std::max(maxInThisFrame, currentPeak * 0.95f);
                        spectrumPeak.store(newPeak, std::memory_order_release);
                        
                    // Reset position (50% overlap)
                    fftPos = fftSize / 2;
                    std::copy(fftData.begin() + fftSize / 2, fftData.begin() + fftSize, fftData.begin());
                }
            }
        }
    }

    // In case we have more outputs than inputs, clear them
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());
}

//==============================================================================
bool NewProjectAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* NewProjectAudioProcessor::createEditor()
{
    return new NewProjectAudioProcessorEditor (*this);
}

//==============================================================================
void NewProjectAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ignoreUnused (destData);
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
}

void NewProjectAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::ignoreUnused (data, sizeInBytes);
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
}

//==============================================================================
void NewProjectAudioProcessor::updateFilters()
{
    // --- High Pass Filter: keep effectively bypassed at 10Hz to maintain phase cleanliness ---
    {
        auto hpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
            spec.sampleRate,
            10.0f,
            0.707f);
        *hpfFilter.coefficients = *hpfCoeffs;
    }

    // --- Low Shelf (continuous) ---
    float lowFreq   = lowFreqParam->load();
    float lowGainDB = lowGainParam->load();
    float lowQ      = lowQParam->load();

    if (std::abs(lowFreq - lastLowFreq) > 0.001f ||
        std::abs(lowGainDB - lastLowGain) > 0.01f ||
        std::abs(lowQ - lastLowQ) > 0.001f)
    {
        lastLowFreq = lowFreq;
        lastLowGain = lowGainDB;
        lastLowQ    = lowQ;

        auto lowCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            spec.sampleRate,
            lowFreq,
            juce::jlimit(0.2f, 2.0f, lowQ),
            juce::Decibels::decibelsToGain(lowGainDB));
        *lowShelfFilter.coefficients = *lowCoeffs;
    }

    // --- Mid Peak ---
    float midFreq   = midFreqParam->load();
    float midGainDB = midGainParam->load();
    float midQ      = midQParam->load();

    if (std::abs(midFreq - lastMidFreq) > 0.001f ||
        std::abs(midGainDB - lastMidGain) > 0.01f ||
        std::abs(midQ - lastMidQ) > 0.001f)
    {
        lastMidFreq = midFreq;
        lastMidGain = midGainDB;
        lastMidQ    = midQ;

        auto midCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            spec.sampleRate,
            midFreq,
            juce::jlimit(0.2f, 8.0f, midQ),
            juce::Decibels::decibelsToGain(midGainDB));
        *midBandFilter.coefficients = *midCoeffs;
    }

    // --- High Shelf (continuous) ---
    float highFreq   = highFreqParam->load();
    float highGainDB = highGainParam->load();
    float highQ      = highQParam->load();

    if (std::abs(highFreq - lastHighFreq) > 0.001f ||
        std::abs(highGainDB - lastHighGain) > 0.01f ||
        std::abs(highQ - lastHighQ) > 0.001f)
    {
        lastHighFreq = highFreq;
        lastHighGain = highGainDB;
        lastHighQ    = highQ;

        auto highCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            spec.sampleRate,
            highFreq,
            juce::jlimit(0.2f, 2.0f, highQ),
            juce::Decibels::decibelsToGain(highGainDB));
        *highShelfFilter.coefficients = *highCoeffs;
    }
}

//==============================================================================
float NewProjectAudioProcessor::getSpectrumMagnitude(float normalizedFreq) const
{
    // Convert normalized frequency (0.0 to 1.0) to bin index
    int bin = static_cast<int>(normalizedFreq * (spectrumSize - 1));
    bin = juce::jlimit(0, spectrumSize - 1, bin);
    
    return spectrumData[bin].load(std::memory_order_acquire);
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NewProjectAudioProcessor();
}
