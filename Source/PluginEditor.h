#pragma once

#include <array>
#include <memory>
#include "PluginProcessor.h"

// Dark "ash" look with an ember accent. Knobs are drawn in code for now, so the AI-made
// knob art can be swapped in later without touching the audio side.
class AshLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AshLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
};

class BassSaucenerEditor : public juce::AudioProcessorEditor
{
public:
    explicit BassSaucenerEditor (BassSaucenerProcessor&);
    ~BassSaucenerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    BassSaucenerProcessor& processor;
    AshLookAndFeel laf;

    std::array<Knob, 7> knobs;
    juce::ToggleButton monoButton { "MONO CHECK" };
    juce::ToggleButton phoneButton { "PHONE CHECK" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAttachment, phoneAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassSaucenerEditor)
};
