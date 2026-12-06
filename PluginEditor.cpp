#include "PluginEditor.h"

static const char* ids[]   = { "threshold", "freq", "range", "q", "tension", "mass", "damping", "mix", "output", "ceiling" };
static const char* names[] = { "Threshold", "Frequency", "Range", "Width Q", "Tension", "Mass", "Damping", "Mix", "Output", "Ceiling" };

ResonanzDeEsserAudioProcessorEditor::ResonanzDeEsserAudioProcessorEditor (ResonanzDeEsserAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    lnf.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffff7a3d));
    lnf.setColour (juce::Slider::thumbColourId, juce::Colour (0xfff2e6d0));
    setLookAndFeel (&lnf);
    for (int i = 0; i < numKnobs; ++i)
    {
        knobs[i].setSliderStyle (juce::Slider::RotaryVerticalDrag);
        knobs[i].setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
        addAndMakeVisible (knobs[i]);
        labels[i].setText (names[i], juce::dontSendNotification);
        labels[i].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (labels[i]);
        sAtt[i] = std::make_unique<SA> (proc.apvts, ids[i], knobs[i]);
    }
    mode.addItemList ({ "Split", "Wide" }, 1);
    addAndMakeVisible (mode); addAndMakeVisible (listen); addAndMakeVisible (clip);
    mAtt = std::make_unique<CA> (proc.apvts, "mode", mode);
    lAtt = std::make_unique<BA> (proc.apvts, "listen", listen);
    cAtt = std::make_unique<BA> (proc.apvts, "clip", clip);
    setSize (760, 420);
    startTimerHz (30);
}

ResonanzDeEsserAudioProcessorEditor::~ResonanzDeEsserAudioProcessorEditor() { setLookAndFeel (nullptr); }

void ResonanzDeEsserAudioProcessorEditor::timerCallback()
{
    gr  = juce::jmax (proc.meterGR.load(), gr * 0.85f);
    out = juce::jmax (proc.meterOut.load(), out * 0.85f);
    repaint (getLocalBounds().removeFromRight (70));
}

void ResonanzDeEsserAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));
    g.setColour (juce::Colour (0xfff2e6d0));
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("RESONANZ  DeEsser", 20, 12, 400, 30, juce::Justification::left);
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (juce::Colours::grey);
    g.drawText ("physical modeling sibilance control", 20, 40, 400, 16, juce::Justification::left);

    auto m = getLocalBounds().removeFromRight (70).reduced (15, 70);
    g.setColour (juce::Colour (0xff2a2d35)); g.fillRect (m);
    const float h = m.getHeight() * juce::jlimit (0.0f, 1.0f, gr / 24.0f);
    g.setColour (juce::Colour (0xffff7a3d));
    g.fillRect (m.withHeight ((int) h));
    g.setColour (juce::Colours::grey);
    g.drawText ("GR", m.getX(), m.getBottom() + 4, m.getWidth(), 14, juce::Justification::centred);
    g.drawText (juce::String (gr, 1) + " dB", m.getX() - 10, m.getY() - 18, m.getWidth() + 20, 14, juce::Justification::centred);
}

void ResonanzDeEsserAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().withTrimmedRight (70).reduced (15);
    auto top = area.removeFromTop (55);
    clip.setBounds (top.removeFromRight (100).reduced (0, 15));
    listen.setBounds (top.removeFromRight (90).reduced (0, 15));
    mode.setBounds (top.removeFromRight (100).reduced (0, 15));
    const int cols = 5, w = area.getWidth() / cols, hgt = area.getHeight() / 2;
    for (int i = 0; i < numKnobs; ++i)
    {
        juce::Rectangle<int> r (area.getX() + (i % cols) * w, area.getY() + (i / cols) * hgt, w, hgt);
        labels[i].setBounds (r.removeFromTop (20));
        knobs[i].setBounds (r.reduced (8));
    }
}
