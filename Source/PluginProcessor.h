#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "SaucenerDSP.h"

class BassSaucenerProcessor : public juce::AudioProcessor
{
public:
    BassSaucenerProcessor();
    ~BassSaucenerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Bass Saucener"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

private:
    static constexpr int kMaxChannels = 2;
    static constexpr int kOversampleOrder = 2; // 2^2 = 4x

    void updateFilters (float lowCutHz, float mudHz, float mudDb);

    juce::dsp::Oversampling<float> oversampler { (size_t) kMaxChannels, (size_t) kOversampleOrder,
                                                 juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
                                                 true, true };

    saucener::Biquad hp1[kMaxChannels], hp2[kMaxChannels], mud[kMaxChannels];
    saucener::Biquad phoneHp[kMaxChannels], phoneLp[kMaxChannels];
    saucener::PhaseWidener widener;
    saucener::Smoothed driveSm, sauceSm, outSm;

    double sampleRateHz = 44100.0;
    int currentProgram = 0;

    std::atomic<float>* pDrive = nullptr;
    std::atomic<float>* pSauce = nullptr;
    std::atomic<float>* pLowCut = nullptr;
    std::atomic<float>* pMudHz = nullptr;
    std::atomic<float>* pMud = nullptr;
    std::atomic<float>* pPhase = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pMono = nullptr;
    std::atomic<float>* pPhone = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassSaucenerProcessor)
};
