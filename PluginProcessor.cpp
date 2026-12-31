#include "PluginEditor.h"

const juce::StringArray RoaProcessor::presets { "Roa Hall","Roa Room","Roa Plate","Roa Space","Roa Vibe",
    "Roa Dream","Roa Trap","Roa Cloud","Roa Dark","Roa Infinity" };
static const char* ids[] { "predelay","size","mix","decay","damping","lowcut","highcut","rate","depth" };
static const float table[10][9] {
    {20,75,100,2.8f,60,20,18000,0.6f,25},   {8,35,25,0.9f,50,80,14000,0.4f,10},
    {12,55,30,1.8f,25,150,17000,0.9f,18},   {45,90,40,5.5f,35,100,15000,0.3f,40},
    {30,65,30,2.2f,55,180,11000,1.2f,35},   {60,85,45,6.0f,40,200,12000,0.5f,60},
    {70,45,22,1.4f,45,300,13000,0.8f,15},   {90,95,50,7.5f,30,250,16000,0.25f,70},
    {25,80,35,4.0f,90,60,4500,0.35f,20},    {40,100,55,10.0f,15,120,16000,0.2f,50} };

static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    auto add = [&p] (const char* id, const char* name, float lo, float hi, float def, float mid, juce::String unit, int dec) {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (mid);
        p.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([unit, dec] (float v, int) {
                if (unit == "Hz" && v >= 1000) return juce::String (v / 1000, 1) + " kHz";
                return (dec ? juce::String (v, dec) : juce::String (juce::roundToInt (v))) + " " + unit; })
            .withValueFromStringFunction ([] (const juce::String& t) {
                return t.getFloatValue() * (t.containsIgnoreCase ("k") ? 1000.0f : 1.0f); })));
    };
    add ("predelay","Pre-Delay",0,200,20,40,"ms",0);
    add ("size","Size",0,100,75,50,"%",1);
    add ("mix","Mix",0,100,100,50,"%",1);
    add ("decay","Decay",0.2f,10,2.8f,2.8f,"s",1);
    add ("damping","Damping",0,100,60,50,"%",1);
    add ("lowcut","Low Cut",20,1000,20,150,"Hz",0);
    add ("highcut","High Cut",1000,20000,18000,6000,"Hz",0);
    add ("rate","Rate",0.05f,5,0.6f,1,"Hz",2);
    add ("depth","Depth",0,100,25,50,"%",1);
    add ("gain","Gain",-24,12,0,-6,"dB",1);
    p.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "eqon", 1 }, "EQ", true));
    p.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "modon", 1 }, "Modulation", true));
    return p;
}

RoaProcessor::RoaProcessor()
    : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                       .withOutput ("Out", juce::AudioChannelSet::stereo())),
      state (*this, nullptr, "ROA", layout()) {}

void RoaProcessor::loadPreset (int i) {
    if (! juce::isPositiveAndBelow (i, presets.size())) return;
    for (int k = 0; k < 9; ++k) {
        auto* p = state.getParameter (ids[k]);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (table[i][k]));
        p->endChangeGesture();
    }
    state.state.setProperty ("preset", i, nullptr);
}

void RoaProcessor::prepareToPlay (double rate, int block) {
    sr = rate;
    juce::dsp::ProcessSpec spec { rate, (juce::uint32) block, 2 };
    delay.setMaximumDelayInSamples ((int) (rate * 0.25));
    delay.prepare (spec); lowCut.prepare (spec); highCut.prepare (spec);
    lowCut.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    highCut.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    reverb.setSampleRate (rate); reverb.reset();
    for (auto* s : { &preSm, &mixSm, &gainSm }) s->reset (rate, 0.05);
    dry.setSize (2, block);
}

void RoaProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int n = b.getNumSamples();
    dry.makeCopyOf (b, true);
    preSm.setTargetValue (get ("predelay") * 0.001f * (float) sr);
    mixSm.setTargetValue (get ("mix") * 0.01f);
    gainSm.setTargetValue (juce::Decibels::decibelsToGain (get ("gain")));
    const float depth = get ("modon") > 0.5f ? get ("depth") * 0.01f * 0.003f * (float) sr : 0.0f;
    const float inc = juce::MathConstants<float>::twoPi * get ("rate") / (float) sr;
    auto* l = b.getWritePointer (0);
    auto* r = b.getWritePointer (1);
    for (int i = 0; i < n; ++i) {
        const float d = preSm.getNextValue();
        delay.pushSample (0, l[i]); delay.pushSample (1, r[i]);
        l[i] = delay.popSample (0, d + depth * (1.0f + std::sin (phase)));
        r[i] = delay.popSample (1, d + depth * (1.0f + std::cos (phase)));
        phase = std::fmod (phase + inc, juce::MathConstants<float>::twoPi);
    }
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.3f * get ("size") * 0.01f + 0.7f * std::sqrt ((get ("decay") - 0.2f) / 9.8f);
    rp.damping = get ("damping") * 0.01f;
    rp.wetLevel = 0.33f; rp.dryLevel = 0.0f; rp.width = 1.0f;
    reverb.setParameters (rp);
    reverb.processStereo (l, r, n);
    if (get ("eqon") > 0.5f) {
        lowCut.setCutoffFrequency (get ("lowcut"));
        highCut.setCutoffFrequency (juce::jmin (get ("highcut"), (float) sr * 0.45f));
        juce::dsp::AudioBlock<float> block (b);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        lowCut.process (ctx); highCut.process (ctx);
    }
    for (int i = 0; i < n; ++i) {
        const float m = mixSm.getNextValue(), g = gainSm.getNextValue();
        l[i] = (dry.getSample (0, i) * (1 - m) + l[i] * m) * g;
        r[i] = (dry.getSample (1, i) * (1 - m) + r[i] * m) * g;
    }
    peakL = juce::jmax (peakL.load(), b.getMagnitude (0, 0, n));
    peakR = juce::jmax (peakR.load(), b.getMagnitude (1, 0, n));
}

void RoaProcessor::getStateInformation (juce::MemoryBlock& m) {
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, m);
}
void RoaProcessor::setStateInformation (const void* d, int size) {
    if (auto xml = getXmlFromBinary (d, size)) state.replaceState (juce::ValueTree::fromXml (*xml));
}
juce::AudioProcessorEditor* RoaProcessor::createEditor() { return new RoaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RoaProcessor(); }
