#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

class RoaProcessor : public juce::AudioProcessor {
public:
    RoaProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Roa Reverb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    void loadPreset (int);
    static const juce::StringArray presets;
    juce::AudioProcessorValueTreeState state;
    std::atomic<float> peakL { 0 }, peakR { 0 };
private:
    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }
    double sr = 44100.0;
    float phase = 0;
    juce::Reverb reverb;   // motor provisional: sustituir aqui por el DSP propio
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay;
    juce::dsp::StateVariableTPTFilter<float> lowCut, highCut;
    juce::SmoothedValue<float> preSm, mixSm, gainSm;
    juce::AudioBuffer<float> dry;
};
