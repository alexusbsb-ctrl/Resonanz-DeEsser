#pragma once
#include <JuceHeader.h>
#include <atomic>
#include "DSP/ResonanzDSP.h"

class ResonanzDeEsserAudioProcessor : public juce::AudioProcessor
{
public:
    ResonanzDeEsserAudioProcessor();
    ~ResonanzDeEsserAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Resonanz DeEsser"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meterGR { 0.0f }, meterOut { 0.0f };

private:
    static constexpr int maxCh = 2, numModes = 3;
    struct Channel
    {
        resonanz::SVF split, detect;
        resonanz::ModalResonator modes[numModes];
        resonanz::MassSpringActuator actuator;
        resonanz::SafetyLimiter limiter;
        float rms = 0.0f;
        void reset() { split.reset(); detect.reset(); for (auto& m : modes) m.reset(); actuator.reset(); rms = 0; }
    } ch[maxCh];

    double fs = 44100.0;
    juce::SmoothedValue<float> mixS, outS;
    float lastFreq = -1, lastQ = -1, lastTension = -1;
};
