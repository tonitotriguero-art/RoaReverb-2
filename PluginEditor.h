#pragma once
#include "PluginProcessor.h"

struct RoaLook : juce::LookAndFeel_V4 {
    RoaLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

class Canvas : public juce::Component, private juce::Timer {
public:
    explicit Canvas (RoaProcessor&);
    ~Canvas() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    RoaProcessor& proc;
    RoaLook look;
    juce::Slider knobs[10];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att[10];
    juce::ComboBox box;
    juce::TextButton prev { "<" }, next { ">" };
    juce::ToggleButton eq { "EQ" }, mod { "MODULATION" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqAtt, modAtt;
    float meterL = 0, meterR = 0, anim = 0;
};

class RoaEditor : public juce::AudioProcessorEditor {
public:
    explicit RoaEditor (RoaProcessor&);
    void resized() override { canvas.setTransform (juce::AffineTransform::scale (getWidth() / 1536.0f)); }
private:
    Canvas canvas;
};
