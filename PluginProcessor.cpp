#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace resonanz;

ResonanzDeEsserAudioProcessor::ResonanzDeEsserAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout ResonanzDeEsserAudioProcessor::createLayout()
{
    using P = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto fr = R (2000.0f, 16000.0f, 1.0f); fr.setSkewForCentre (6500.0f);
    p.push_back (std::make_unique<P> (juce::ParameterID { "threshold", 1 }, "Threshold", R (-60.0f, 0.0f, 0.1f), -24.0f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "freq", 1 }, "Frequency", fr, 6500.0f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "range", 1 }, "Range", R (0.0f, 24.0f, 0.1f), 12.0f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "q", 1 }, "Width Q", R (0.3f, 6.0f, 0.01f), 1.2f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "tension", 1 }, "Tension", R (0.0f, 1.0f, 0.001f), 0.5f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "mass", 1 }, "Mass", R (0.1f, 10.0f, 0.01f), 1.0f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "damping", 1 }, "Damping", R (0.2f, 3.0f, 0.01f), 1.0f));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode", juce::StringArray { "Split", "Wide" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "listen", 1 }, "Listen", false));
    p.push_back (std::make_unique<P> (juce::ParameterID { "mix", 1 }, "Mix", R (0.0f, 100.0f, 0.1f), 100.0f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "output", 1 }, "Output", R (-18.0f, 18.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "ceiling", 1 }, "Limiter Ceiling", R (-12.0f, 0.0f, 0.1f), -0.3f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "clip", 1 }, "Soft Clip", true));
    return { p.begin(), p.end() };
}

bool ResonanzDeEsserAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
    return o == l.getMainInputChannelSet();
}

void ResonanzDeEsserAudioProcessor::prepareToPlay (double sr, int)
{
    fs = sr > 0 ? sr : 44100.0;
    for (auto& c : ch) { c.reset(); c.limiter.prepare (fs); }
    mixS.reset (fs, 0.05); outS.reset (fs, 0.05);
    mixS.setCurrentAndTargetValue (*apvts.getRawParameterValue ("mix") * 0.01f);
    outS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));
    lastFreq = lastQ = lastTension = -1;
}

void ResonanzDeEsserAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals; // FTZ/DAZ on the CPU for this block

    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels(), n = buffer.getNumSamples();
    for (int i = nIn; i < nOut; ++i) buffer.clear (i, 0, n);

    const float thr     = apvts.getRawParameterValue ("threshold")->load();
    const float freq    = apvts.getRawParameterValue ("freq")->load();
    const float range   = apvts.getRawParameterValue ("range")->load();
    const float q       = apvts.getRawParameterValue ("q")->load();
    const float tension = apvts.getRawParameterValue ("tension")->load();
    const float mass    = apvts.getRawParameterValue ("mass")->load() * 1.0e-3f;
    const float damp    = apvts.getRawParameterValue ("damping")->load();
    const bool  wide    = apvts.getRawParameterValue ("mode")->load() > 0.5f;
    const bool  listen  = apvts.getRawParameterValue ("listen")->load() > 0.5f;
    const float ceiling = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("ceiling")->load());
    const bool  clip    = apvts.getRawParameterValue ("clip")->load() > 0.5f;
    mixS.setTargetValue (apvts.getRawParameterValue ("mix")->load() * 0.01f);
    outS.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));

    // Modal bank: tract-like mode ratios; Tension sets resonance decay (ring time)
    static constexpr float ratios[numModes] = { 1.0f, 1.414f, 0.78f };
    if (freq != lastFreq || q != lastQ || tension != lastTension)
    {
        for (int c = 0; c < maxCh; ++c)
        {
            ch[c].split.set (fs, freq, q);
            ch[c].detect.set (fs, freq, q * 1.5f);
            for (int m = 0; m < numModes; ++m)
                ch[c].modes[m].set (fs, freq * ratios[m], 0.2f + tension * 4.0f);
        }
        lastFreq = freq; lastQ = q; lastTension = tension;
    }

    // Critical-damping-relative coefficients: stiffness k, damping c = damp * 2*sqrt(k*m)
    const float stiffness = 4000.0f;
    const float cDamp = damp * 2.0f * std::sqrt (stiffness * mass);
    const float dt = (float) (1.0 / fs);
    const float rmsCoef = (float) std::exp (-1.0 / (0.002 * fs));
    const int chans = juce::jmin (nOut, maxCh);
    float maxGR = 0.0f, peak = 0.0f;

    for (int s = 0; s < n; ++s)
    {
        const float mix = mixS.getNextValue(), outG = outS.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            auto& st = ch[c];
            float* d = buffer.getWritePointer (c);
            const float in = sanitize (d[s]);

            // --- Detector: band-pass + modal resonator bank (physical model)
            float lp, hp;
            float det = st.detect.process (in, lp, hp);
            float modal = 0.0f;
            for (int m = 0; m < numModes; ++m) modal += st.modes[m].process (det);
            const float excite = det * (1.0f - tension * 0.5f) + modal * (1.0f + tension);
            st.rms = sanitize (rmsCoef * st.rms + (1.0f - rmsCoef) * excite * excite);
            const float levelDb = juce::Decibels::gainToDecibels (std::sqrt (st.rms) * 2.0f, -120.0f);

            // --- Force on the mass: overshoot above threshold, 3:1 ratio, capped at range
            const float target = juce::jlimit (0.0f, range, (levelDb - thr) * (2.0f / 3.0f));
            const float grDb = st.actuator.process (target, stiffness, cDamp, mass, dt);
            const float g = juce::Decibels::decibelsToGain (-grDb);
            maxGR = juce::jmax (maxGR, grDb);

            // --- Apply
            float lpS, hpS;
            const float band = st.split.process (in, lpS, hpS);
            float wet;
            if (listen)      wet = det;
            else if (wide)   wet = in * g;
            else             wet = in - band * (1.0f - g);   // subtract only the sibilant band

            float y = (in + mix * (wet - in)) * outG;

            // --- Safety: limiter/clipper + NaN/denormal guard on the final output
            y = st.limiter.process (y, ceiling, clip);
            d[s] = sanitize (y);
            peak = juce::jmax (peak, std::abs (d[s]));
        }
    }
    meterGR.store (maxGR); meterOut.store (peak);
}

juce::AudioProcessorEditor* ResonanzDeEsserAudioProcessor::createEditor() { return new ResonanzDeEsserAudioProcessorEditor (*this); }

void ResonanzDeEsserAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void ResonanzDeEsserAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonanzDeEsserAudioProcessor(); }
