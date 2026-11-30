#include "PluginEditor.h"

namespace
{
const juce::Colour kBgTop (0xff1b1b1e);
const juce::Colour kBgBottom (0xff0b0b0c);
const juce::Colour kEmber (0xffff6a2b);
const juce::Colour kAsh (0xffb9b9bd);
const juce::Colour kTrack (0xff2c2c30);

struct KnobSpec
{
    const char* paramId;
    const char* title;
};

const KnobSpec kKnobSpecs[7] = {
    { "drive", "DRIVE" },
    { "sauce", "SAUCE" },
    { "lowcut", "LOW CUT" },
    { "mudhz", "MUD FREQ" },
    { "mud", "MUD CUT" },
    { "phase", "WIDTH" },
    { "output", "OUTPUT" },
};
} // namespace

// ---------------------------------------------------------------- look and feel
AshLookAndFeel::AshLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kAsh);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ToggleButton::textColourId, kAsh);
    setColour (juce::ToggleButton::tickColourId, kEmber);
    setColour (juce::ToggleButton::tickDisabledColourId, kTrack);
    setColour (juce::Label::textColourId, kAsh);
}

void AshLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                       float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // ring: empty track then ember value arc
    const float ringR = radius * 0.92f;
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, ringR, ringR, 0.0f, startAngle, endAngle, true);
    g.setColour (kTrack);
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, ringR, ringR, 0.0f, startAngle, angle, true);
    g.setColour (kEmber);
    g.strokePath (value, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // body
    const float bodyR = radius * 0.74f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff46464b), centre.x, centre.y - bodyR,
                                             juce::Colour (0xff121214), centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (juce::Colour (0xff050506));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.2f);

    // pointer
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.8f, -bodyR + 3.0f, 3.6f, bodyR * 0.42f, 1.5f);
    g.setColour (juce::Colours::white);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

// ---------------------------------------------------------------- editor
BassSaucenerEditor::BassSaucenerEditor (BassSaucenerProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&laf);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 20);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                      juce::MathConstants<float>::pi * 2.8f, true);

        k.label.setText (kKnobSpecs[i].title, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);

        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.label);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            p.apvts, kKnobSpecs[i].paramId, k.slider);
    }

    addAndMakeVisible (monoButton);
    addAndMakeVisible (phoneButton);
    monoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "mono", monoButton);
    phoneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "phone", phoneButton);

    setSize (740, 360);
}

BassSaucenerEditor::~BassSaucenerEditor()
{
    setLookAndFeel (nullptr);
}

void BassSaucenerEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (kBgTop, 0.0f, 0.0f, kBgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (kEmber);
    g.setFont (26.0f);
    g.drawText ("BASS SAUCENER", 24, 14, 400, 34, juce::Justification::centredLeft);

    g.setColour (kAsh.withAlpha (0.6f));
    g.setFont (13.0f);
    g.drawText ("hard ash bass sauce", 26, 44, 400, 18, juce::Justification::centredLeft);

    g.setColour (kTrack);
    g.drawLine (24.0f, 72.0f, (float) getWidth() - 24.0f, 72.0f, 1.0f);
}

void BassSaucenerEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (62);

    auto toggles = area.removeFromBottom (44);
    auto row = area;

    const int colW = row.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto col = row.removeFromLeft (colW);
        k.label.setBounds (col.removeFromTop (20));
        k.slider.setBounds (col);
    }

    toggles = toggles.withSizeKeepingCentre (340, 32);
    monoButton.setBounds (toggles.removeFromLeft (170));
    phoneButton.setBounds (toggles);
}
