/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <cstring>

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

    // Restore any persisted UI state from the ValueTree if present
    auto restoreColour = [this](const juce::Identifier& key, juce::Colour& target, juce::Colour fallback)
    {
        if (auto* prop = apvts.state.getPropertyPointer(key))
            target = juce::Colour((juce::uint32)(int)*prop);
        else
            target = fallback;
    };

    restoreColour("gainTint",      gainTint, juce::Colour(0, 255, 255));
    restoreColour("lowGainTint",   lowGainTint, juce::Colour(255, 20, 147));
    restoreColour("midGainTint",   midGainTint, juce::Colour(255, 255, 255));
    restoreColour("highGainTint",  highGainTint, juce::Colour(255, 20, 147));
    restoreColour("outputTint",    outputTint, juce::Colour(0, 255, 255));
    restoreColour("eqCurveColour", eqCurveColour, juce::Colour(0xff00ff00));
    restoreColour("freqLineColour", freqLineColour, juce::Colour(0xff3399ff));

    tooltipsEnabled = apvts.state.getProperty("tooltipsEnabled", true);
    
    // Initialize FFT data
    std::fill(fftData.begin(), fftData.end(), 0.0f);
    fftPos = 0;
}

NewProjectAudioProcessor::~NewProjectAudioProcessor()
{
    // Stop spectrum thread before destruction
    if (spectrumThread)
    {
        if (spectrumThread->isThreadRunning())
            spectrumThread->stopThread(2000);  // Longer timeout for clean exit
        spectrumThread.reset();  // Explicitly release
    }
    
    // Reset oversampler to release audio resources
    oversampler.reset();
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
    // FIFO buffer for FFT processing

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

    // Oversampling for saturation (4x)
    oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
        juce::jmax(1, (int)spec.numChannels), 4,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->reset();
    oversampler->initProcessing((size_t)samplesPerBlock);

    // Smooth gain changes to reduce zipper noise
    gainSmoothed.reset(sampleRate, 0.02);
    outputSmoothed.reset(sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(gainParam->load()));
    outputSmoothed.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(outputTrimParam->load()));

    // Smooth EQ parameter changes (slightly longer to avoid zipper noise)
    lowFreqSmoothed.reset(sampleRate, 0.05);
    lowGainSmoothed.reset(sampleRate, 0.05);
    lowQSmoothed.reset(sampleRate, 0.05);
    midFreqSmoothed.reset(sampleRate, 0.05);
    midGainSmoothed.reset(sampleRate, 0.05);
    midQSmoothed.reset(sampleRate, 0.05);
    highFreqSmoothed.reset(sampleRate, 0.05);
    highGainSmoothed.reset(sampleRate, 0.05);
    highQSmoothed.reset(sampleRate, 0.05);

    lowFreqSmoothed.setCurrentAndTargetValue(lowFreqParam->load());
    lowGainSmoothed.setCurrentAndTargetValue(lowGainParam->load());
    lowQSmoothed.setCurrentAndTargetValue(lowQParam->load());
    midFreqSmoothed.setCurrentAndTargetValue(midFreqParam->load());
    midGainSmoothed.setCurrentAndTargetValue(midGainParam->load());
    midQSmoothed.setCurrentAndTargetValue(midQParam->load());
    highFreqSmoothed.setCurrentAndTargetValue(highFreqParam->load());
    highGainSmoothed.setCurrentAndTargetValue(highGainParam->load());
    highQSmoothed.setCurrentAndTargetValue(highQParam->load());
    
    // Initialize FFT spectrum analysis
    fftPos = 0;
    std::fill(fftData.begin(), fftData.end(), 0.0f);
    
    // Initialize spectrum data to minimum display value
    for (auto& bin : spectrumData) {
        bin.store(-60.0f, std::memory_order_release);
    }
    
    // Update filter coefficients for the first time
    updateFilters(0);

    if (!spectrumThread)
        spectrumThread = std::make_unique<SpectrumThread>(*this);
    if (!spectrumThread->isThreadRunning())
        spectrumThread->startThread();
}

void NewProjectAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
    // Note: Don't stop spectrum thread here - it will be stopped in destructor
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

    // Allow mono input with stereo output (standalone common case)
   #if ! JucePlugin_IsSynth
    auto inLayout = layouts.getMainInputChannelSet();
    auto outLayout = layouts.getMainOutputChannelSet();
    if (outLayout == juce::AudioChannelSet::stereo() && inLayout == juce::AudioChannelSet::mono())
        return true;

    if (outLayout != inLayout)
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

    // Handle mono input -> stereo output by duplicating channel 0
    if (totalNumInputChannels == 1 && totalNumOutputChannels == 2)
        buffer.copyFrom(1, 0, buffer, 0, 0, buffer.getNumSamples());
    else
    {
        // Clear any output channels that don't have input data
        for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
            buffer.clear(i, 0, buffer.getNumSamples());
    }

    // Update smoothed EQ targets each block (in case parameters changed)
    lowFreqSmoothed.setTargetValue(lowFreqParam->load());
    lowGainSmoothed.setTargetValue(lowGainParam->load());
    lowQSmoothed.setTargetValue(lowQParam->load());
    midFreqSmoothed.setTargetValue(midFreqParam->load());
    midGainSmoothed.setTargetValue(midGainParam->load());
    midQSmoothed.setTargetValue(midQParam->load());
    highFreqSmoothed.setTargetValue(highFreqParam->load());
    highGainSmoothed.setTargetValue(highGainParam->load());
    highQSmoothed.setTargetValue(highQParam->load());

    // Update filter settings on every block using smoothed values
    updateFilters(buffer.getNumSamples());
    
    // Smooth gain targets each block
    gainSmoothed.setTargetValue(juce::Decibels::decibelsToGain(gainParam->load()));
    outputSmoothed.setTargetValue(juce::Decibels::decibelsToGain(outputTrimParam->load()));

    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    // Cache channel pointers (stereo max)
    constexpr int maxChannels = 2;
    const int channelsToProcess = juce::jmin(maxChannels, numChannels);
    std::array<float*, maxChannels> channelDataPtrs { nullptr, nullptr };
    for (int channel = 0; channel < channelsToProcess; ++channel)
        channelDataPtrs[(size_t)channel] = buffer.getWritePointer(channel);

    // 1) Apply smoothed input gain at base rate
    for (int sample = 0; sample < numSamples; ++sample)
    {
        float gainFactor = gainSmoothed.getNextValue();
        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* channelData = channelDataPtrs[(size_t)channel];
            if (channelData)
                channelData[sample] *= gainFactor;
        }
    }

    // 2) Oversample + saturation
    if (oversampler)
    {
        juce::dsp::AudioBlock<float> block(buffer);
        auto oversampledBlock = oversampler->processSamplesUp(block);

        const float gainDb = gainParam->load();
        // Calibrate drive so -18 dBFS maps close to unity, 0 dBFS adds gentle saturation
        const float drive = juce::jlimit(1.0f, 4.0f, 1.0f + (gainDb + 18.0f) / 18.0f);
        const float bias = 0.05f;
        const float norm = 1.0f / std::tanh(drive);
        const float dcComp = std::tanh(drive * bias) * norm;

        for (size_t channel = 0; channel < oversampledBlock.getNumChannels(); ++channel)
        {
            auto* data = oversampledBlock.getChannelPointer(channel);
            auto numOsSamples = oversampledBlock.getNumSamples();
            for (size_t sample = 0; sample < numOsSamples; ++sample)
            {
                float input = data[sample];
                data[sample] = std::tanh(drive * (input + bias)) * norm - dcComp;
            }
        }

        oversampler->processSamplesDown(block);
    }

    // 3) Apply filters using block processing
    {
        juce::dsp::AudioBlock<float> filterBlock(buffer);
        
        // High-pass filter (always on at 10Hz)
        hpfFilter.process(juce::dsp::ProcessContextReplacing<float>(filterBlock));
        
        // EQ filters (shelves and peak)
        lowShelfFilter.process(juce::dsp::ProcessContextReplacing<float>(filterBlock));
        midBandFilter.process(juce::dsp::ProcessContextReplacing<float>(filterBlock));
        highShelfFilter.process(juce::dsp::ProcessContextReplacing<float>(filterBlock));
    }
    
    // 4) Apply smoothed output trim after all processing
    for (int sample = 0; sample < numSamples; ++sample)
    {
        float trimFactor = outputSmoothed.getNextValue();
        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* channelData = channelDataPtrs[(size_t)channel];
            if (channelData)
                channelData[sample] *= trimFactor;
        }
    }
    
    // 5) Optional test tone (diagnostic) - added AFTER all processing with fade envelope
    if (totalNumOutputChannels > 0)
    {
        const float fadeSpeed = 0.001f;  // Fade in/out over ~1000 samples to prevent clicks
        const float targetGain = testToneEnabled ? 1.0f : 0.0f;
        
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            // Smooth fade to prevent clicks when toggling
            testToneFadeGain += (targetGain - testToneFadeGain) * fadeSpeed;
            
            if (testToneFadeGain > 0.0001f)  // Only generate if gain is significant
            {
                float testSample = std::sin(testTonePhase * juce::MathConstants<double>::twoPi) * 0.1f * testToneFadeGain;
                testTonePhase += testToneFrequency / spec.sampleRate;
                if (testTonePhase > 1.0)
                    testTonePhase -= 1.0;
                
                // Add test tone to existing audio (mix, don't replace)
                for (int channel = 0; channel < totalNumOutputChannels; ++channel)
                    buffer.addSample(channel, sample, testSample);
            }
        }
    }
    
    // 6) Spectrum Analysis - push audio into FIFO for background thread FFT processing
    if (buffer.getNumChannels() > 0)
    {
        auto* channelData = buffer.getReadPointer(0);

        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        fifo.prepareToWrite(numSamples, start1, size1, start2, size2);

        if (size1 > 0)
            std::memcpy(fifoBuffer.data() + start1, channelData, (size_t)size1 * sizeof(float));

        if (size2 > 0)
            std::memcpy(fifoBuffer.data() + start2, channelData + size1, (size_t)size2 * sizeof(float));

        fifo.finishedWrite(size1 + size2);
    }

    // Outputs already handled at the start of the block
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
    auto state = apvts.copyState();

    state.setProperty("gainTint",      (int)gainTint.getARGB(), nullptr);
    state.setProperty("lowGainTint",   (int)lowGainTint.getARGB(), nullptr);
    state.setProperty("midGainTint",   (int)midGainTint.getARGB(), nullptr);
    state.setProperty("highGainTint",  (int)highGainTint.getARGB(), nullptr);
    state.setProperty("outputTint",    (int)outputTint.getARGB(), nullptr);
    state.setProperty("eqCurveColour", (int)eqCurveColour.getARGB(), nullptr);
    state.setProperty("freqLineColour", (int)freqLineColour.getARGB(), nullptr);
    state.setProperty("tooltipsEnabled", tooltipsEnabled, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void NewProjectAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const juce::String xmlText = juce::String::fromUTF8(static_cast<const char*>(data), sizeInBytes);
    if (auto xmlState = juce::XmlDocument::parse (xmlText))
    {
        auto vt = juce::ValueTree::fromXml (*xmlState);
        if (vt.isValid())
        {
            apvts.replaceState (vt);

            // Pull UI state back out
            auto fetchColour = [](const juce::ValueTree& tree, const juce::Identifier& key, juce::Colour fallback)
            {
                auto val = tree.getProperty(key, (int)fallback.getARGB());
                return juce::Colour ((juce::uint32)(int) val);
            };

            gainTint      = fetchColour(apvts.state, "gainTint", juce::Colours::transparentBlack);
            lowGainTint   = fetchColour(apvts.state, "lowGainTint", juce::Colours::transparentBlack);
            midGainTint   = fetchColour(apvts.state, "midGainTint", juce::Colours::transparentBlack);
            highGainTint  = fetchColour(apvts.state, "highGainTint", juce::Colours::transparentBlack);
            outputTint    = fetchColour(apvts.state, "outputTint", juce::Colours::transparentBlack);
            eqCurveColour = fetchColour(apvts.state, "eqCurveColour", juce::Colour(0xff00ff00));
            freqLineColour= fetchColour(apvts.state, "freqLineColour", juce::Colour(0xff3399ff));
            tooltipsEnabled = apvts.state.getProperty("tooltipsEnabled", true);
        }
    }
}

//==============================================================================
void NewProjectAudioProcessor::updateFilters(int numSamples)
{
    auto advanceSmoothed = [numSamples](juce::LinearSmoothedValue<float>& smoothed)
    {
        if (numSamples > 0)
            smoothed.skip(numSamples);
        return smoothed.getCurrentValue();
    };

    // --- High Pass Filter: keep effectively bypassed at 10Hz to maintain phase cleanliness ---
    {
        auto hpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
            spec.sampleRate,
            10.0f,
            0.707f);
        *hpfFilter.state = *hpfCoeffs;
    }

    // --- Low Shelf (continuous) ---
    float lowFreq   = advanceSmoothed(lowFreqSmoothed);
    float lowGainDB = advanceSmoothed(lowGainSmoothed);
    float lowQ      = advanceSmoothed(lowQSmoothed);

    // Update coefficients every block - smoothing handles gradual changes
    lastLowFreq = lowFreq;
    lastLowGain = lowGainDB;
    lastLowQ    = lowQ;

    auto lowCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
        spec.sampleRate,
        lowFreq,
        juce::jlimit(0.2f, 2.0f, lowQ),
        juce::Decibels::decibelsToGain(lowGainDB));
    *lowShelfFilter.state = *lowCoeffs;

    // --- Mid Peak ---
    float midFreq   = advanceSmoothed(midFreqSmoothed);
    float midGainDB = advanceSmoothed(midGainSmoothed);
    float midQ      = advanceSmoothed(midQSmoothed);

    // Update coefficients every block
    lastMidFreq = midFreq;
    lastMidGain = midGainDB;
    lastMidQ    = midQ;

    auto midCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
        spec.sampleRate,
        midFreq,
        juce::jlimit(0.2f, 8.0f, midQ),
        juce::Decibels::decibelsToGain(midGainDB));
    *midBandFilter.state = *midCoeffs;

    // --- High Shelf (continuous) ---
    float highFreq   = advanceSmoothed(highFreqSmoothed);
    float highGainDB = advanceSmoothed(highGainSmoothed);
    float highQ      = advanceSmoothed(highQSmoothed);

    // Update coefficients every block
    lastHighFreq = highFreq;
    lastHighGain = highGainDB;
    lastHighQ    = highQ;

    auto highCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
        spec.sampleRate,
        highFreq,
        juce::jlimit(0.2f, 2.0f, highQ),
        juce::Decibels::decibelsToGain(highGainDB));
    *highShelfFilter.state = *highCoeffs;
}

//==============================================================================
void NewProjectAudioProcessor::updateSpectrum()
{
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToRead(fftSize, start1, size1, start2, size2);

    if (size1 + size2 < fftSize)
    {
        fifo.finishedRead(0);
        return;
    }

    if (size1 > 0)
        std::copy(fifoBuffer.begin() + start1, fifoBuffer.begin() + start1 + size1, fftData.begin());

    if (size2 > 0)
        std::copy(fifoBuffer.begin() + start2, fifoBuffer.begin() + start2 + size2, fftData.begin() + size1);

    fifo.finishedRead(fftSize);

    std::fill(fftData.begin() + fftSize, fftData.end(), 0.0f);
    window.multiplyWithWindowingTable(fftData.data(), fftSize);
    fft.performFrequencyOnlyForwardTransform(fftData.data());

    for (int i = 0; i < spectrumSize; ++i)
    {
        float normalizedFreq = (float)i / (float)(spectrumSize - 1);
        float freq = 20.0f * std::pow(20000.0f / 20.0f, normalizedFreq);

        double sampleRate = spec.sampleRate > 0 ? spec.sampleRate : 48000.0;
        float binFloat = (freq / (float)sampleRate) * (float)fftSize;
        int bin = juce::jlimit(0, fftSize - 1, (int)binFloat);

        float magnitude = fftData[bin] / (float)fftSize;
        magnitude *= 2.0f;

        float dB = juce::Decibels::gainToDecibels(magnitude, -100.0f);
        dB = juce::jlimit(-60.0f, 6.0f, dB + 30.0f);

        float current = spectrumData[i].load(std::memory_order_acquire);
        float smoothed = current * 0.9f + dB * 0.1f;
        spectrumData[i].store(smoothed, std::memory_order_release);
    }

    auto maxIter = std::max_element(spectrumData.begin(), spectrumData.end(),
        [](const std::atomic<float>& a, const std::atomic<float>& b) {
            return a.load(std::memory_order_acquire) < b.load(std::memory_order_acquire);
        });

    if (maxIter != spectrumData.end())
    {
        float maxInThisFrame = maxIter->load(std::memory_order_acquire);
        float currentPeak = spectrumPeak.load(std::memory_order_acquire);
        float newPeak = std::max(maxInThisFrame, currentPeak * 0.98f);
        spectrumPeak.store(newPeak, std::memory_order_release);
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
