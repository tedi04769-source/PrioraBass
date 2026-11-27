#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class PrioraLookAndFeel : public juce::LookAndFeel_V4
{
public:
    bool perdezhMode = false;

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, const float rotaryStartAngle,
                          const float rotaryEndAngle, juce::Slider& slider) override;
};

class PrioraBassAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit PrioraBassAudioProcessorEditor(PrioraBassAudioProcessor&);
    ~PrioraBassAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    PrioraBassAudioProcessor& audioProcessor;
    PrioraLookAndFeel prioraLnf;

    juce::Slider bassSlider, subSlider, reverbSlider, darkSlider, outSlider;
    juce::Label bassLabel, subLabel, reverbLabel, darkLabel, outLabel;
    juce::TextButton perdezhButton { "PERDEZH MODE" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bassAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> subAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> reverbAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> darkAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> perdezhAtt;

    float smoothedBass = 0.0f;

    void timerCallback() override;
    void setupKnob(juce::Slider& slider, juce::Label& label, const juce::String& name);
    void drawLoweredPriora(juce::Graphics& g, juce::Rectangle<float> area, float bass, bool perdezh);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PrioraBassAudioProcessorEditor)
};
