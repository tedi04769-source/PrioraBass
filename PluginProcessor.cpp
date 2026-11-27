#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

PrioraBassAudioProcessor::PrioraBassAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

PrioraBassAudioProcessor::~PrioraBassAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout PrioraBassAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("bass", 1), "BASS", 0.0f, 100.0f, 45.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("sub", 1), "SUB", 0.0f, 100.0f, 35.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("reverb", 1), "REVERB", 0.0f, 100.0f, 20.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("dark", 1), "DARK", 0.0f, 100.0f, 10.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("perdezh", 1), "PERDEZH", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("output", 1), "OUT", -12.0f, 6.0f, 0.0f));

    return { params.begin(), params.end() };
}

const juce::String PrioraBassAudioProcessor::getName() const { return "PRIORA BASS"; }
bool PrioraBassAudioProcessor::acceptsMidi() const { return false; }
bool PrioraBassAudioProcessor::producesMidi() const { return false; }
bool PrioraBassAudioProcessor::isMidiEffect() const { return false; }
double PrioraBassAudioProcessor::getTailLengthSeconds() const { return 2.5; }

int PrioraBassAudioProcessor::getNumPrograms() { return 1; }
int PrioraBassAudioProcessor::getCurrentProgram() { return 0; }
void PrioraBassAudioProcessor::setCurrentProgram(int) {}
const juce::String PrioraBassAudioProcessor::getProgramName(int) { return {}; }
void PrioraBassAudioProcessor::changeProgramName(int, const juce::String&) {}

void PrioraBassAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32>(getTotalNumOutputChannels());

    auto crossCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 155.0f);
    for (int ch = 0; ch < 2; ++ch)
    {
        crossoverLP[ch].prepare(spec);
        crossoverLP[ch].coefficients = crossCoeffs;
        crossoverLP[ch].reset();

        subPeak[ch].prepare(spec);
        subPeak[ch].reset();

        bassShelf[ch].prepare(spec);
        bassShelf[ch].reset();

        darkLP[ch].prepare(spec);
        darkLP[ch].reset();
    }

    reverb.prepare(spec);
    reverb.reset();

    lastBass = -1.0f;
    lastSub = -1.0f;
    lastDark = -1.0f;
    envState = 0.0f;

    updateFilters(0.45f, 0.35f, 0.10f);
}

void PrioraBassAudioProcessor::releaseResources() {}

bool PrioraBassAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void PrioraBassAudioProcessor::updateFilters(float bassNorm, float subNorm, float darkNorm)
{
    if (std::abs(bassNorm - lastBass) > 0.002f)
    {
        float bassGainDb = bassNorm * 13.0f;
        auto coeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            currentSampleRate, 95.0f, 0.72f, juce::Decibels::decibelsToGain(bassGainDb));
        for (int ch = 0; ch < 2; ++ch)
            bassShelf[ch].coefficients = coeffs;
        lastBass = bassNorm;
    }

    if (std::abs(subNorm - lastSub) > 0.002f)
    {
        float subGainDb = subNorm * 10.5f;
        auto coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 52.0f, 1.15f, juce::Decibels::decibelsToGain(subGainDb));
        for (int ch = 0; ch < 2; ++ch)
            subPeak[ch].coefficients = coeffs;
        lastSub = subNorm;
    }

    if (std::abs(darkNorm - lastDark) > 0.002f)
    {
        float cutoff = 18000.0f * std::pow(1400.0f / 18000.0f, darkNorm);
        auto coeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, cutoff);
        for (int ch = 0; ch < 2; ++ch)
            darkLP[ch].coefficients = coeffs;
        lastDark = darkNorm;
    }
}

void PrioraBassAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, numSamples);

    const float bassNorm = apvts.getRawParameterValue("bass")->load() / 100.0f;
    const float subNorm = apvts.getRawParameterValue("sub")->load() / 100.0f;
    const float reverbNorm = apvts.getRawParameterValue("reverb")->load() / 100.0f;
    const float darkNorm = apvts.getRawParameterValue("dark")->load() / 100.0f;
    const bool perdezh = apvts.getRawParameterValue("perdezh")->load() > 0.5f;
    const float outGain = juce::Decibels::decibelsToGain(apvts.getRawParameterValue("output")->load());

    updateFilters(bassNorm, subNorm, darkNorm);

    const int channels = juce::jmin(totalNumInputChannels, 2);

    for (int i = 0; i < numSamples; ++i)
    {
        float blockLowPeak = 0.0f;

        for (int ch = 0; ch < channels; ++ch)
        {
            float in = buffer.getSample(ch, i);
            float low = crossoverLP[ch].processSample(in);
            float high = in - low;

            low = bassShelf[ch].processSample(low);
            low = subPeak[ch].processSample(low);

            blockLowPeak = juce::jmax(blockLowPeak, std::abs(low));

            float out = 0.0f;

            if (!perdezh)
            {
                // плотный пацанский бас с мягкой теплой сатурацией
                float drive = 1.0f + bassNorm * 2.1f + subNorm * 0.7f;
                float normFactor = std::tanh(drive);
                float fatLow = std::tanh(low * drive) / (normFactor > 0.001f ? normFactor : 1.0f);
                fatLow *= (1.0f + bassNorm * 0.95f + subNorm * 0.55f);

                out = high + fatLow;
                out = std::tanh(out * 0.92f) / std::tanh(0.92f);
            }
            else
            {
                // лютый пердящий бас с асимметричным клиппингом и пампингом верхов
                float pDrive = 4.2f + bassNorm * 11.0f + subNorm * 5.0f;
                float biased = low * pDrive + 0.24f;
                float sat = std::tanh(biased) - std::tanh(0.24f);
                float hard = juce::jlimit(-0.92f, 0.92f, low * pDrive * 0.8f);
                float dirtyLow = 0.55f * sat + 0.45f * hard;

                float duck = juce::jlimit(0.22f, 1.0f, 1.0f - envState * 1.15f);
                out = (high * duck * 0.72f) + (dirtyLow * 1.25f);
                out = std::tanh(out * 1.35f);
            }

            if (darkNorm > 0.01f)
                out = darkLP[ch].processSample(out);

            buffer.setSample(ch, i, out);
        }

        envState = (blockLowPeak > envState)
            ? (0.86f * envState + 0.14f * blockLowPeak)
            : (0.9993f * envState + 0.0007f * blockLowPeak);
    }

    if (reverbNorm > 0.01f)
    {
        juce::dsp::Reverb::Parameters revParams;
        revParams.roomSize = 0.60f + reverbNorm * 0.36f;
        revParams.damping = 0.35f + darkNorm * 0.35f;
        revParams.wetLevel = reverbNorm * 0.75f;
        revParams.dryLevel = 1.0f - reverbNorm * 0.32f;
        revParams.width = 1.0f;
        revParams.freezeMode = 0.0f;
        reverb.setParameters(revParams);

        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        reverb.process(context);
    }

    for (int ch = 0; ch < channels; ++ch)
    {
        auto* data = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
            data[i] = juce::jlimit(-0.99f, 0.99f, data[i] * outGain);
    }

    bassLevel.store(juce::jlimit(0.0f, 1.0f, envState * 2.2f));
}

bool PrioraBassAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* PrioraBassAudioProcessor::createEditor()
{
    return new PrioraBassAudioProcessorEditor(*this);
}

void PrioraBassAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void PrioraBassAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PrioraBassAudioProcessor();
}
