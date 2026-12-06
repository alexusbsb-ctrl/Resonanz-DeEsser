#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "amount", 1 }, "De-Ess",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    return l;
}

ResonanzAudioProcessor::ResonanzAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", makeLayout()) {}

bool ResonanzAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && o == l.getMainInputChannelSet();
}

void ResonanzAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (int c = 0; c < maxCh; ++c)
    {
        detector[c].set (sr, 7000.0, 1.4); detector[c].reset();   // sensing membrane
        band[c].set (sr, 6500.0, 0.9);     band[c].reset();       // sibilant band
        env[c] = 0;
    }
    atkCoef = std::exp (-1.0 / (0.0005 * sr));
    relCoef = std::exp (-1.0 / (0.060 * sr));
    limRel  = std::exp (-1.0 / (0.050 * sr));
    grSmooth = limGain = 1.0;
    amountSm.reset (sr, 0.05);
    amountSm.setCurrentAndTargetValue (apvts.getRawParameterValue ("amount")->load());
}

void ResonanzAudioProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();
    for (int c = nIn; c < nOut; ++c) buf.clear (c, 0, buf.getNumSamples());
    const int nCh = juce::jmin (nIn, maxCh), n = buf.getNumSamples();
    amountSm.setTargetValue (apvts.getRawParameterValue ("amount")->load());

    constexpr double ceiling = 0.966;        // -0.3 dBFS
    constexpr double clipKnee = 0.89;        // soft clip starts ~-1 dBFS
    double maxGr = 1.0;

    for (int i = 0; i < n; ++i)
    {
        const double amt = amountSm.getNextValue() * 0.01;          // 0..1
        const double threshold = juce::Decibels::decibelsToGain (-20.0 - 25.0 * amt);
        const double ratio = 1.0 + 9.0 * amt;
        const double maxCut = juce::Decibels::decibelsToGain (-18.0 * amt);

        // 1) physical detector: membrane energy, linked across channels
        double linkedEnv = 0.0;
        for (int c = 0; c < nCh; ++c)
        {
            double x = buf.getSample (c, i);
            if (isBad (x)) x = 0.0;
            double disp;
            const double vel = detector[c].process (x, disp);
            // membrane energy: kinetic (velocity^2) + potential (spring, displacement^2 scaled by g)
            const double kin = vel * detector[c].k, pot = disp * detector[c].g * detector[c].k;
            const double energy = std::sqrt (kin * kin + 0.25 * pot * pot);
            const double coef = energy > env[c] ? atkCoef : relCoef;
            env[c] = coef * env[c] + (1.0 - coef) * energy;
            linkedEnv = std::max (linkedEnv, env[c]);
        }

        // 2) gain computer
        double target = 1.0;
        if (amt > 0.0005 && linkedEnv > threshold)
        {
            const double overDb = juce::Decibels::gainToDecibels (linkedEnv / threshold);
            target = juce::Decibels::decibelsToGain (-overDb * (1.0 - 1.0 / ratio));
            target = std::max (target, maxCut);
        }
        const double gc = target < grSmooth ? 0.3 : 0.002;
        grSmooth += gc * (target - grSmooth);
        maxGr = std::min (maxGr, grSmooth);

        // 3) dynamic band attenuation + safety stage
        double peak = 0.0;
        double outS[maxCh];
        for (int c = 0; c < nCh; ++c)
        {
            double x = buf.getSample (c, i);
            if (isBad (x)) x = 0.0;
            double d;
            const double sib = band[c].process (x, d) * band[c].k; // unity-peak band-pass
            double y = x - sib * (1.0 - grSmooth);
            outS[c] = y;
            peak = std::max (peak, std::abs (y));
        }
        // safety limiter (instant attack, smooth release)
        const double need = peak > ceiling ? ceiling / peak : 1.0;
        limGain = need < limGain ? need : limRel * limGain + (1.0 - limRel) * need;

        for (int c = 0; c < nCh; ++c)
        {
            double y = outS[c] * limGain;
            // soft clipper above knee, hard-guaranteed ceiling
            const double a = std::abs (y);
            if (a > clipKnee)
            {
                const double over = (a - clipKnee) / (ceiling - clipKnee);
                y = std::copysign (clipKnee + (ceiling - clipKnee) * std::tanh (over), y);
            }
            y = juce::jlimit (-ceiling, ceiling, y);
            if (isBad (y) || std::abs (y) < 1.0e-20) y = 0.0;     // NaN/Inf/denormal guard
            buf.setSample (c, i, (float) y);
        }
    }

    // recover filter state if anything blew up
    for (int c = 0; c < nCh; ++c)
    {
        if (isBad (detector[c].ic1) || isBad (detector[c].ic2)) detector[c].reset();
        if (isBad (band[c].ic1) || isBad (band[c].ic2)) band[c].reset();
        if (isBad (env[c])) env[c] = 0;
        if (std::abs (detector[c].ic1) < 1e-20) detector[c].ic1 = 0;
        if (std::abs (detector[c].ic2) < 1e-20) detector[c].ic2 = 0;
        if (std::abs (band[c].ic1) < 1e-20) band[c].ic1 = 0;
        if (std::abs (band[c].ic2) < 1e-20) band[c].ic2 = 0;
    }
    if (isBad (grSmooth)) grSmooth = 1.0;
    if (isBad (limGain)) limGain = 1.0;
    gainReductionDb.store ((float) juce::Decibels::gainToDecibels (maxGr, -60.0));
}

void ResonanzAudioProcessor::getStateInformation (juce::MemoryBlock& d)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d);
}
void ResonanzAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ResonanzAudioProcessor::createEditor() { return new ResonanzAudioProcessorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonanzAudioProcessor(); }
