#pragma once
#include <JuceHeader.h>
#include <atomic>

class PrioraBassAudioProcessor : public juce::AudioProcessor
{
public:
    PrioraBassAudioProcessor();
    ~PrioraBassAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    float getBassLevel() const noexcept { return bassLevel.load(); }

private:
    double currentSampleRate = 44100.0;

    juce::dsp::IIR::Filter<float> crossoverLP[2];
    juce::dsp::IIR::Filter<float> subPeak[2];
    juce::dsp::IIR::Filter<float> bassShelf[2];
    juce::dsp::IIR::Filter<float> darkLP[2];
    juce::dsp::Reverb reverb;

    float lastBass = -1.0f;
    float lastSub = -1.0f;
    float lastDark = -1.0f;
    float envState = 0.0f;

    std::atomic<float> bassLevel { 0.0f };

    void updateFilters(float bassNorm, float subNorm, float darkNorm);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PrioraBassAudioProcessor)
};
