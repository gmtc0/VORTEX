#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

// Paleta del documento de concepto
namespace vcol
{
const juce::Colour bg (0xff08080d), panel (0xff0f0f19), panel2 (0xff171726), line (0xff2a2a44),
    purple (0xff8b5cf6), green (0xff39f58a), cyan (0xff37dfff), pink (0xffff5cc8),
    text (0xfff5f5fa), dim (0xff8b8bab);

inline juce::Colour forType (int t)
{
    switch (t) { case vortex::Grain: return purple; case vortex::Portal: return cyan;
                 case vortex::Morph: return green; case vortex::Fracture: return pink; default: return dim; }
}
} // namespace vcol

juce::Font vortexFont (float height, bool bold = false);
float vortexTextWidth (const juce::Font& f, const juce::String& s);
void drawSpacedText (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> area, const juce::Font& f,
                     float spacing, juce::Justification just);

// -------------------------------------------------------------------- estilo
class VortexLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VortexLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1,
                           juce::Slider&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return vortexFont (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return vortexFont (12.0f, true); }
    juce::Font getPopupMenuFont() override { return vortexFont (14.0f); }
};

// -------------------------------------------------------------------- mando con nombre y valor
class KnobComp : public juce::Component
{
public:
    KnobComp();
    void setAccent (juce::Colour c);
    void resized() override;
    void paint (juce::Graphics&) override;

    juce::Slider slider;
    juce::String label;
    std::function<juce::String()> valueText;
    juce::Colour accent { vcol::purple };
};

// -------------------------------------------------------------------- visualizador
class VortexVisualizer : public juce::Component
{
public:
    explicit VortexVisualizer (vortex::VisualTap& t) : tap (t) {}
    void update();                 // se llama a 30 Hz
    void paint (juce::Graphics&) override;

private:
    struct Particle { float angle, radius, vr, va, life, size; juce::Colour colour; };
    vortex::VisualTap& tap;
    std::vector<Particle> particles;
    uint32_t lastGrains = 0;
    float phase = 0.0f, level = 0.0f, grainsPerSec = 0.0f;
    juce::Random rng;
};

// -------------------------------------------------------------------- cadena de modulos
class ChainView : public juce::Component
{
public:
    explicit ChainView (VortexProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void()> onSelectionChanged;
    int selectedSlot = -1;

private:
    static constexpr int cardW = 116, cardH = 82, gap = 12, x0 = 14, y0 = 30;
    enum class Hit { None, Card, Bypass, Dup, Remove, Add };
    juce::Rectangle<int> cardRect (int pos) const;
    juce::Rectangle<int> iconRect (int pos, int which) const; // 0 bypass, 1 dup, 2 remove
    Hit hitTest (juce::Point<int> pt, int& pos) const;
    void drawCard (juce::Graphics&, juce::Rectangle<int> r, int slot, int pos, bool ghost);
    void select (int slot);

    VortexProcessor& proc;
    int dragPos = -1, dropPos = -1;
    bool dragging = false;
    juce::Point<int> downPt, dragPt;
};

// -------------------------------------------------------------------- editor
class VortexEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VortexEditor (VortexProcessor&);
    ~VortexEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshStructure();
    void rebuildPanel();
    void populatePresets();
    void stepPreset (int dir);
    void saveDialog();
    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    VortexProcessor& proc;
    VortexLookAndFeel laf;
    VortexVisualizer visual;
    ChainView chain;

    // cabecera
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, randBtn { "RANDOM" };
    std::vector<int> presetIds;
    juce::Array<juce::File> userFiles;
    juce::String shownPreset;

    // rack
    KnobComp knobs[6];
    std::unique_ptr<SliderAtt> modAtt[6];
    int panelType = 0;

    // master
    KnobComp inKnob, wetKnob, outKnob;
    std::unique_ptr<SliderAtt> inAtt, wetAtt, outAtt;
    juce::ComboBox syncBox, qualityBox;
    std::unique_ptr<ComboAtt> syncAtt, qualityAtt;
    float inLevel = 0.0f, outLevel = 0.0f;

    uint32_t lastHash = 0;
    juce::Rectangle<int> visualR, rackR, chainR, masterR, meterR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VortexEditor)
};
