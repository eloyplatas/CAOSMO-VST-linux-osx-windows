// Caosmo UI — pages
#pragma once
#include "Visuals.h"

namespace cz
{
// Scrollable page: a Viewport around a body that lays itself out. At the default size every 0.8 page fits without
// scrolling; the scroll bar only appears when a window is made smaller.
class ScrollPage : public juce::Component
{
public:
    ScrollPage() { view.setViewedComponent (&body, false); view.setScrollBarsShown (true, false); view.setScrollBarThickness (8); addAndMakeVisible (view); }
    void resized() override { view.setBounds (getLocalBounds()); relayout(); }
    virtual void relayout() = 0;
    void scrollToFraction (float f) { view.setViewPosition (0, (int) (f * (float) juce::jmax (0, body.getHeight() - view.getHeight()))); }
protected:
    struct Body : juce::Component { Body() { setOpaque (true); } void paint (juce::Graphics& g) override { g.fillAll (Theme::c().bg); } };
    juce::Viewport view; Body body;
    int bodyWidth() const { return juce::jmax (200, view.getWidth() - (body.getHeight() > view.getHeight() ? view.getScrollBarThickness() : 0)); }
};

class TextLine : public juce::Component
{
public:
    TextLine (std::function<juce::String()> f, float size = 10.5f) : fn (std::move (f)), fontSize (size) {}
    void paint (juce::Graphics& g) override
    {
        const auto s = fn();
        g.setColour (Theme::c().dim); g.setFont (juce::FontOptions (fontSize)); g.drawFittedText (s, getLocalBounds().reduced (2, 0), juce::Justification::centredLeft, 3, 1.f);
    }
    void refresh() { const auto s = fn(); if (s != last) { last = s; repaint(); } }
    std::function<juce::String()> fn; float fontSize; juce::String last;
};

//==============================================================================
class LaneColumn : public juce::Component, private juce::Timer
{
public:
    LaneColumn (Ctx& c, int lane);
    int layoutFor (int width, int fillHeight = 0);   // returns height; fillHeight: grow the EQ / scope view to reach it
    std::function<void()> onHeightChanged;
private:
    void timerCallback() override;
    void buildMotor(); void buildEnv(); void setView (int v);
    Ctx& ctx; int lane; int engine = -1, envMode = -1;
    Panel header, tune, motor, filter, env, view, out;
    juce::Array<Knob*> motorKnobs; int motorChoice0 = -1;
    ChoiceChip* engineChip = nullptr;
    std::unique_ptr<EqCurve> curve; std::unique_ptr<Scope> scopeView;
    juce::OwnedArray<ActionChip> eqChips, scopeChips, tabChips;
    Knob* morph = nullptr;
};

class MainPage : public ScrollPage
{
public:
    explicit MainPage (Ctx& c);
    void relayout() override;
private:
    Ctx& ctx; juce::OwnedArray<LaneColumn> cols;
};

//==============================================================================
class ModulatorsPage : public ScrollPage, private juce::Timer
{
public:
    explicit ModulatorsPage (Ctx& c);
    void relayout() override;
private:
    void timerCallback() override;
    void shapeMenu (int i, juce::Component* target);
    Ctx& ctx; Panel loop;
    juce::OwnedArray<Panel> lfo, venv, attr, trig;
    juce::Array<Knob*> attrP1, attrP2;
    juce::OwnedArray<juce::Component> extras;
    juce::Array<VenvCanvas*> canvases; juce::Array<AttractorView*> attrViews; juce::Array<LfoPreview*> previews; juce::Array<TextLine*> routing;
    LinkScope* linkScope = nullptr;
};

//==============================================================================
class MatrixRow : public juce::Component
{
public:
    MatrixRow (Ctx& c, int slot);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
    static int status (Ctx& c, int slot);   // 0 off, 1 active, 2 loop, 3 engine missing, 4 invalid
    static const int kCols[13]; static const char* const kColNames[13];
private:
    void destMenu();
    Ctx& ctx; int slot;
    std::unique_ptr<ChoiceChip> src, pol, curve, quant;
    std::unique_ptr<Knob> cc, amt, lag, fin, fout, jit;
    juce::TextButton dst, del { "x" };
    int lastStatus = -1;
};

class MatrixPage : public ScrollPage, private juce::Timer
{
public:
    explicit MatrixPage (Ctx& c);
    void relayout() override;
private:
    void timerCallback() override;
    Ctx& ctx; juce::OwnedArray<MatrixRow> rows; Panel table, keyPanel, macroPanel, distPanel; std::unique_ptr<KeyEditor> keyEd, distEd;
    std::unique_ptr<TextLine> macroRoutes, header, keyHelp, distHelp;
    struct ColumnHeader : juce::Component { void paint (juce::Graphics&) override; };
    std::unique_ptr<ColumnHeader> columns;
};

//==============================================================================
class MasterPage : public ScrollPage, private juce::Timer
{
public:
    explicit MasterPage (Ctx& c);
    void relayout() override;
    void setView (int v) { view = v; relayout(); }
private:
    void timerCallback() override;
    void updateSlot (int chain, int slot);
    Ctx& ctx; int view = 0; juce::String typeSig;   // 0 chain, 1 fx
    ActionChip chainBtn, fxBtn;
    Panel eqP, satP, compP, widthP, limP, outP, visP;
    std::unique_ptr<EqCurve> curve; std::unique_ptr<VuMeter> vu; std::unique_ptr<Waterfall> water; std::unique_ptr<SquareVis> square;
    std::unique_ptr<LevelMeter> compGr, limGr;
    juce::OwnedArray<Panel> busP, slotP;
    struct SlotUi { ChoiceChip* type = nullptr; ChoiceChip* mode = nullptr; Chip* opt[2] {}; Knob* knobs[kFxParams] {}; LevelMeter* gr = nullptr; int shownType = -1; };
    SlotUi slotUi[kNumChains][kSlotsPerBus];
    juce::OwnedArray<juce::Component> extras;
};
} // namespace cz
