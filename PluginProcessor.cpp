#include "PluginProcessor.h"
#include "PluginEditor.h"

VipBassAudioProcessor::VipBassAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    vipParam  = apvts.getRawParameterValue ("vip");
    bassParam = apvts.getRawParameterValue ("bass");
    outParam  = apvts.getRawParameterValue ("out");
}

juce::AudioProcessorValueTreeState::ParameterLayout VipBassAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "vip", 1 }, "VIP",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bass", 1 }, "Bass",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "out", 1 }, "Output",
        juce::NormalisableRange<float> (-12.0f, 6.0f, 0.1f), 0.0f));

    return layout;
}

bool VipBassAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void VipBassAudioProcessor::updateShelves (float bass)
{
    // Boost lows BEFORE the clipper so the bass slams into it harder,
    // then add a little low end back AFTER it.
    auto pre  = Coeffs::makeLowShelf (currentSampleRate, 90.0f, 0.7f,
                                      juce::Decibels::decibelsToGain (bass * 14.0f));
    auto post = Coeffs::makeLowShelf (currentSampleRate, 60.0f, 0.7f,
                                      juce::Decibels::decibelsToGain (bass * 6.0f));
    for (int ch = 0; ch < 2; ++ch)
    {
        preShelf[ch].coefficients  = pre;
        postShelf[ch].coefficients = post;
    }
    lastBass = bass;
}

void VipBassAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    oversampler.initProcessing ((size_t) samplesPerBlock);
    oversampler.reset();
    setLatencySamples ((int) oversampler.getLatencyInSamples());

    for (int ch = 0; ch < 2; ++ch)
    {
        preShelf[ch].reset();
        postShelf[ch].reset();
    }

    updateShelves (bassParam->load() * 0.01f);

    driveSm.reset (sampleRate * 4.0, 0.03);
    outSm.reset (sampleRate, 0.03);
    driveSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (30.0f * vipParam->load() * 0.01f));
    outSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outParam->load()));
}

static inline float capShape (float x, float k)
{
    // tanh soft clip, pushed a bit past full scale then hard-limited:
    // soft at low drive, flat-topped and aggressive when you crank it.
    return juce::jlimit (-1.0f, 1.0f, std::tanh (x) * k);
}

void VipBassAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = buffer.getNumChannels();
    const int n     = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);

    const float cap   = vipParam->load()  * 0.01f;
    const float bass  = bassParam->load() * 0.01f;
    const float outDb = outParam->load();

    driveSm.setTargetValue (juce::Decibels::decibelsToGain (30.0f * cap));
    outSm.setTargetValue (juce::Decibels::decibelsToGain (outDb));

    if (std::abs (bass - lastBass) > 1.0e-6f)
        updateShelves (bass);

    const float hardness = 1.05f + 0.25f * cap;

    // 1) bass boost before the clipper
    for (int ch = 0; ch < numCh && ch < 2; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
            d[i] = preShelf[ch].processSample (d[i]);
    }

    // 2) 4x oversampled clipper
    juce::dsp::AudioBlock<float> block (buffer);
    auto osBlock = oversampler.processSamplesUp (block);
    const size_t osN  = osBlock.getNumSamples();
    const size_t osCh = osBlock.getNumChannels();

    for (size_t i = 0; i < osN; ++i)
    {
        const float g = driveSm.getNextValue();
        for (size_t ch = 0; ch < osCh; ++ch)
        {
            auto* d = osBlock.getChannelPointer (ch);
            d[i] = capShape (d[i] * g, hardness);
        }
    }

    oversampler.processSamplesDown (block);

    // 3) low end back + output level
    for (int i = 0; i < n; ++i)
    {
        const float o = outSm.getNextValue();
        for (int ch = 0; ch < numCh && ch < 2; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            d[i] = postShelf[ch].processSample (d[i]) * o;
        }
    }
}

juce::AudioProcessorEditor* VipBassAudioProcessor::createEditor()
{
    return new VipBassAudioProcessorEditor (*this);
}

void VipBassAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VipBassAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VipBassAudioProcessor();
}
