#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ResonanzDeEsserAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanzDeEsserAudioProcessorEditor (ResonanzDeEsserAudioProcessor&);
    ~ResonanzDeEsserAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    ResonanzDeEsserAudioProcessor& proc;
    juce::LookAndFeel_V4 lnf;
    static constexpr int numKnobs = 10;
    juce::Slider knobs[numKnobs];
    juce::Label labels[numKnobs];
    std::unique_ptr<SA> sAtt[numKnobs];
    juce::ToggleButton listen { "Listen" }, clip { "Soft Clip" };
    juce::ComboBox mode;
    std::unique_ptr<BA> lAtt, cAtt; std::unique_ptr<CA> mAtt;
    float gr = 0, out = 0;
};
