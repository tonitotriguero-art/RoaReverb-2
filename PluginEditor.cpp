#include "PluginEditor.h"
using namespace juce;
static const Colour violet (0xff9b30ff), lilac (0xffd9a8ff), ink (0xffe8e4f5);
static Font font (float h, int style = Font::plain) { return Font (FontOptions (h, style)); }

RoaLook::RoaLook() {
    for (int id : { (int) ComboBox::backgroundColourId, (int) PopupMenu::backgroundColourId,
                    (int) TextButton::buttonColourId }) setColour (id, Colour (0xff0b0910));
    setColour (ComboBox::outlineColourId, violet);
    setColour (ComboBox::arrowColourId, lilac);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff35155a));
    setColour (Slider::textBoxOutlineColourId, Colour (0xff4a3d66));
    setColour (Slider::textBoxTextColourId, ink);
}

void RoaLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) {
    const bool big = s.getWidth() > 150;
    const float gap = big ? 30.0f : 0.0f;
    auto c = Rectangle<float> ((float) x, (float) y, (float) w, h - gap).getCentre();
    const float R = jmin ((float) w, h - gap) * 0.5f - 8, angle = a0 + pos * (a1 - a0);
    g.setColour (Colour (0xff6d6488));
    for (int i = 0; i <= 20; ++i) {
        const float t = a0 + i * (a1 - a0) / 20;
        g.drawLine ({ c.getPointOnCircumference (R + 2, t), c.getPointOnCircumference (R + 7, t) }, 1.5f);
    }
    Path arc; arc.addCentredArc (c.x, c.y, R - 4, R - 4, 0, a0, angle, true);
    const float glow = s.isMouseOverOrDragging() ? 0.4f : 0.22f;
    g.setColour (violet.withAlpha (glow)); g.strokePath (arc, PathStrokeType (12));
    g.setColour (lilac.interpolatedWith (violet, 0.4f)); g.strokePath (arc, PathStrokeType (4));
    auto cap = Rectangle<float> (2 * (R - 12), 2 * (R - 12)).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xff6a6872), cap.getTopLeft(), Colour (0xff08080b), cap.getBottomRight(), false));
    g.fillEllipse (cap);
    g.setColour (Colour (0xff1c1b22)); g.fillEllipse (cap.reduced (cap.getWidth() * 0.09f));
    g.setColour (lilac);
    g.drawLine ({ c.getPointOnCircumference (R * 0.4f, angle), c.getPointOnCircumference (R - 16, angle) }, 4);
}

void RoaLook::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool) {
    g.setColour (violet.withAlpha (b.getToggleState() ? 0.35f : 0.0f)); g.fillEllipse (2, 4, 26, 26);
    g.setColour (b.getToggleState() ? violet : Colour (over ? 0xff555066 : 0xff322e3f)); g.fillEllipse (7, 9, 16, 16);
    g.setColour (lilac); g.setFont (font (20, Font::bold));
    g.drawText (b.getButtonText(), 40, 0, b.getWidth() - 40, b.getHeight(), Justification::centredLeft);
}

// centro x, centro y, tamano
static const int pos[10][3] { {273,525,180},{513,525,180},{769,522,230},{1023,525,180},{1276,527,180},
    {167,822,104},{378,822,104},{630,822,104},{828,822,104},{1312,822,104} };
static const char* pid[10] { "predelay","size","mix","decay","damping","lowcut","highcut","rate","depth","gain" };

Canvas::Canvas (RoaProcessor& p) : proc (p) {
    setLookAndFeel (&look);
    for (int i = 0; i < 10; ++i) {
        auto& k = knobs[i];
        const int cx = pos[i][0], cy = pos[i][1], d = pos[i][2];
        const bool big = i < 5;
        k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (Slider::TextBoxBelow, false, big ? 170 : 116, big ? 40 : 32);
        addAndMakeVisible (k);
        const int top = cy - d / 2 - (big ? 0 : 6), bottom = big ? 684 : 904;
        k.setBounds (cx - d / 2 - 10, top, d + 20, bottom - top);
        att[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.state, pid[i], k);
        auto* par = p.state.getParameter (pid[i]);
        k.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
    }
    box.addItemList (RoaProcessor::presets, 1);
    box.setSelectedItemIndex ((int) p.state.state.getProperty ("preset", 0), dontSendNotification);
    box.onChange = [this] { proc.loadPreset (box.getSelectedItemIndex()); };
    prev.onClick = [this] { box.setSelectedItemIndex ((box.getSelectedItemIndex() + 9) % 10); };
    next.onClick = [this] { box.setSelectedItemIndex ((box.getSelectedItemIndex() + 1) % 10); };
    for (Component* c : std::initializer_list<Component*> { &box, &prev, &next, &eq, &mod }) addAndMakeVisible (c);
    box.setBounds (1181, 92, 266, 60);
    prev.setBounds (1101, 97, 50, 50); next.setBounds (1461, 97, 46, 50);
    eq.setBounds (45, 710, 120, 34); mod.setBounds (532, 710, 220, 34);
    eqAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.state, "eqon", eq);
    modAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.state, "modon", mod);
    setSize (1536, 1024);
    startTimerHz (30);
}

void Canvas::timerCallback() {
    meterL = jmax (proc.peakL.exchange (0), meterL * 0.82f);
    meterR = jmax (proc.peakR.exchange (0), meterR * 0.82f);
    anim += 0.21f * proc.state.getRawParameterValue ("rate")->load();
    repaint (930, 750, 160, 140); repaint (1140, 710, 370, 205);
}

void Canvas::paint (Graphics& g) {
    g.fillAll (Colours::black);
    g.setGradientFill (ColourGradient (Colour (0xff2a0f4a), 0, 200, Colours::black, 620, 300, true));
    g.fillRect (12, 60, 1512, 345);
    Random rnd (7);                                   // ciudad
    for (int x = 20; x < 420; x += 44) {
        const int h = 70 + rnd.nextInt (150);
        g.setColour (Colour (0xff0d0816)); g.fillRect (x, 405 - h, 38, h);
        g.setColour (violet.withAlpha (0.6f));
        for (int y = 415 - h; y < 395; y += 14)
            for (int w = 5; w < 34; w += 9) if (rnd.nextFloat() > 0.65f) g.fillRect (x + w, y, 3, 4);
    }
    Path palm; palm.startNewSubPath (335, 405); palm.quadraticTo (345, 320, 325, 235);
    for (auto end : { Point<float> (260,250), Point<float> (275,200), Point<float> (335,180), Point<float> (385,215), Point<float> (395,265) }) {
        palm.startNewSubPath (325, 235); palm.quadraticTo ((325 + end.x) / 2, end.y - 30, end.x, end.y); }
    g.setColour (Colour (0xff05030a)); g.strokePath (palm, PathStrokeType (9));

    auto text = [&g] (const String& s, int x, int y, int w, int h, float size, Colour c, int style = Font::plain) {
        g.setColour (c); g.setFont (font (size, style)); g.drawText (s, x, y, w, h, Justification::centred); };
    auto crown = [&g] (float x, float y, float s, Colour c) {
        Path p; p.startNewSubPath (x, y + 20 * s);
        for (auto q : { Point<float> (0,0), {30,35}, {50,-10}, {70,35}, {100,0}, {88,65}, {14,65} })
            p.lineTo (x + q.x * s, y + q.y * s);
        p.closeSubPath(); g.setColour (c); g.strokePath (p, PathStrokeType (7 * s + 2)); };
    crown (710, 48, 1.2f, violet);
    text ("ROA", 420, 100, 700, 170, 190, Colour (0xffd8d6de), Font::bold | Font::italic);
    text ("REVERB", 450, 250, 700, 100, 105, violet, Font::bold | Font::italic);
    text ("P R E M I U M    R E V E R B    P L U G I N", 440, 362, 660, 36, 22, ink);
    crown (170, 92, 0.55f, Colour (0xffbdb9c9));
    text ("Roa", 60, 118, 180, 60, 58, Colour (0xffbdb9c9), Font::italic);
    text ("Audio Plugins", 90, 174, 180, 28, 22, ink);
    g.setColour (violet); g.strokePath ([] { Path p; p.startNewSubPath (28, 42);
        p.lineTo (45, 42); p.lineTo (62, 14); p.lineTo (72, 38); p.lineTo (88, 30); return p; }(), PathStrokeType (4));
    text ("Roa Reverb", 95, 14, 130, 32, 22, ink);

    for (auto r : { Rectangle<int> (20,408,1496,532), Rectangle<int> (28,702,470,215),
                    Rectangle<int> (518,702,592,215), Rectangle<int> (1134,702,374,216) }) {
        g.setColour (Colour (0xcc08070d)); g.fillRoundedRectangle (r.toFloat(), 14);
        g.setColour (Colour (0xff4a3d66)); g.drawRoundedRectangle (r.toFloat(), 14, 1.5f); }
    g.setColour (violet); g.fillEllipse (45, 423, 18, 18); g.fillEllipse (1157, 718, 18, 18);
    text ("PRESETS", 76, 415, 110, 32, 20, lilac, Font::bold);
    text ("OUTPUT", 1185, 710, 100, 34, 20, lilac, Font::bold);
    const char* big[] { "PRE-DELAY","SIZE","MIX","DECAY","DAMPING" };
    for (int i = 0; i < 5; ++i) text (big[i], pos[i][0] - 90, 612, 180, 28, 24, ink, Font::bold);
    const char* lower[] { "LOW CUT","HIGH CUT","RATE","DEPTH","GAIN" };
    for (int i = 0; i < 5; ++i) text (lower[i], pos[i + 5][0] - 70, 745, 140, 26, 21, ink, Font::bold);

    Path wave;
    for (int x = 0; x <= 145; ++x) {
        const bool on = proc.state.getRawParameterValue ("modon")->load() > 0.5f;
        const float amp = on ? 0.5f * proc.state.getRawParameterValue ("depth")->load() : 0.0f;
        const float y = 820 + amp * std::sin (x * 0.07f + anim);
        if (x == 0) wave.startNewSubPath (936, y); else wave.lineTo (936.0f + x, y);
    }
    g.setColour (violet); g.strokePath (wave, PathStrokeType (3));

    for (int ch = 0; ch < 2; ++ch) {
        const float db = Decibels::gainToDecibels (ch == 0 ? meterL : meterR, -60.0f);
        for (int s = 0; s < 14; ++s) {
            const bool lit = db > -60.0f + s * 60.0f / 14;
            g.setColour (lit ? (s == 13 ? Colours::red : violet) : Colour (0xff1d1a28));
            g.fillRect (1448 + ch * 28, 892 - s * 12, 15, 8); } }
    g.setColour (meterL + meterR > 0.002f ? lilac : Colour (0xff322e3f)); g.fillEllipse (1463, 720, 14, 14);
    text ("VST3", 30, 955, 95, 36, 30, lilac, Font::bold | Font::italic);
    text ("R E A L    R O A    S O U N D", 530, 958, 480, 32, 22, violet, Font::bold);
    text ("Roa Style", 1340, 950, 170, 45, 34, Colour (0xffbdb9c9), Font::italic);
}

RoaEditor::RoaEditor (RoaProcessor& p) : AudioProcessorEditor (p), canvas (p) {
    addAndMakeVisible (canvas);
    setResizable (true, true);
    setResizeLimits (768, 512, 1536, 1024);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (1152, 768);
}
