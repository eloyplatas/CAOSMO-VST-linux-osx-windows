// Caosmo UI — theme, shared context, controls
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../PluginProcessor.h"
#include "../PresetManager.h"

namespace cz
{
//==============================================================================
struct Theme
{
    juce::Colour bg, panel, panelHi, header, line, text, dim, accent, accent2, warn, red, green, blue;
    static Theme& c();
    static void set (int which);
    static juce::Colour engine (int e);
};

struct UiPrefs
{
    float scale = 1.f; int wheel = 0, theme = 0; bool visuals = true; int scopeMode[kNumLanes] {}; int laneView[kNumLanes] {}; int camera = 0, squareMode = 0, palette = 0;
    void load(); void save() const;
};

class LookAndFeelCz : public juce::LookAndFeel_V4
{
public:
    LookAndFeelCz();
    void refresh();
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (12.f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (11.5f, juce::Font::bold); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getPopupMenuFont() override { return juce::FontOptions (13.f); }
};

class Knob;

//==============================================================================
struct Ctx
{
    CaosmoProcessor& proc; juce::AudioProcessorValueTreeState& s; PresetManager& pm; UiPrefs& prefs;
    int assignSource = -1;
    std::function<void()> openBrowser, openSave, refreshAll;
    std::function<void (juce::Component*, const juce::String&)> openFloating;

    Ctx (CaosmoProcessor& p, PresetManager& m, UiPrefs& u) : proc (p), s (p.apvts), pm (m), prefs (u) {}
    juce::RangedAudioParameter* param (const juce::String& id) const { return s.getParameter (id); }
    float norm (const juce::String& id) const { auto* p = param (id); return p ? p->getValue() : 0.f; }
    float real (const juce::String& id) const { auto* v = s.getRawParameterValue (id); return v ? v->load() : 0.f; }
    int  choice (const juce::String& id) const { return juce::roundToInt (real (id)); }
    void setNorm (const juce::String& id, float v) const;
    void setReal (const juce::String& id, float v) const { if (auto* p = param (id)) setNorm (id, p->convertTo0to1 (v)); }

    int destOf (const juce::String& paramId) const;
    juce::Array<int> slotsFor (int dest) const;
    int addRoute (int src, int dest, float amt);
    void removeRoute (int slot);
    static float defaultAmountFor (int dest);
    void buildModMenu (juce::PopupMenu& m, int dest, std::function<void()> afterChange);
    void handleModMenuResult (int r, int dest, const juce::String& pid);
    int learnBlinkSlot = -1;

    // 0.8: one timer for every knob. The routing summary (modulation range per destination) is rebuilt once per
    // tick from the 16 slots, and only the knobs whose live modulation moved are repainted (0.7 ran a timer per
    // knob, each scanning the whole matrix).
    struct ModSummary { float pos[kNumDests] {}, neg[kNumDests] {}; uint32_t stamp = 0; } mods;
    std::vector<Knob*> knobs;
    void tick();
};

//==============================================================================
// Rotary control bound to a parameter: modulation halo, right-click modulation menu, fine drag (Shift),
// double-click typed entry. The label sits under the knob; while it is hovered or dragged the label shows the value.
class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (Ctx& c, const juce::String& paramId, const juce::String& label, bool compact = false);
    ~Knob() override;
    void setLabel (const juce::String& l) { if (l != label) { label = l; repaint(); } }
    void setTextFn (std::function<juce::String (float)> f) { textFn = std::move (f); repaint(); }
    void setColour (juce::Colour c) { col = c; hasCol = true; }
    const juce::String& getParamId() const { return pid; }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void beginTyping();
    void tick();                       // called by Ctx::tick
    static constexpr int W = 50, H = 50;
private:
    juce::String valueText() const;
    Ctx& ctx; juce::String pid, label; bool compact; juce::RangedAudioParameter* p;
    std::unique_ptr<juce::ParameterAttachment> att; float shown = 0, startV = 0; juce::Point<float> startPos; bool dragging = false;
    std::function<juce::String (float)> textFn; juce::Colour col; bool hasCol = false; float lastLive = 0, lastRange = 0; int dest = -2; bool lastBlink = false;
    std::unique_ptr<juce::TextEditor> editor;
};

// Compact choice: caption and value on one 22 px chip, the menu opens on click
class ChoiceChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceChip (Ctx& c, const juce::String& paramId, const juce::String& caption, int width = 0);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    // optional: item labels that replace the parameter's own (the FX MODE menu), and a menu builder with submenus
    std::function<juce::String (int)> labelFn;
    std::function<int()> countFn;
    std::function<void (juce::PopupMenu&)> menuFn;      // item ids are index + 1
    std::function<void (int)> onUserChange;
    juce::Colour accent;
    const juce::String& getParamId() const { return pid; }
private:
    juce::String valueText() const;
    Ctx& ctx; juce::String pid, caption; juce::AudioParameterChoice* p;
    std::unique_ptr<juce::ParameterAttachment> att; int idx = 0;
};

class Choice : public juce::Component
{
public:
    Choice (Ctx& c, const juce::String& paramId, const juce::String& label);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::ComboBox box;
    std::function<void (int)> onUserChange;
private:
    juce::String label; std::unique_ptr<juce::ComboBoxParameterAttachment> att;
};

class Chip : public juce::Component, public juce::SettableTooltipClient
{
public:
    Chip (Ctx& c, const juce::String& paramId, const juce::String& text, juce::Colour on = {});
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh() { repaint(); }
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
private:
    Ctx& ctx; juce::String pid, text; juce::Colour onCol;
    std::unique_ptr<juce::ParameterAttachment> att;
};

// Plain clickable chip not bound to a parameter
class ActionChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ActionChip (const juce::String& t, std::function<void()> f) : text (t), fn (std::move (f)) { setRepaintsOnMouseActivity (true); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (fn) fn(); }
    juce::String text; std::function<void()> fn; std::function<bool()> isOn; juce::Colour onCol;
};

// Two or three chips stacked in the height of a knob
class Stack : public juce::Component
{
public:
    explicit Stack (int width) { setSize (width, Knob::H); }
    void add (juce::Component* c) { items.add (c); addAndMakeVisible (c); resized(); }
    void resized() override
    {
        const int n = juce::jmax (1, items.size()), gap = 3, h = juce::jmin (22, (getHeight() - gap * (n - 1)) / n);
        int y = (getHeight() - (h * n + gap * (n - 1))) / 2;
        for (auto* c : items) { c->setBounds (0, y, getWidth(), h); y += h + gap; }
    }
    juce::OwnedArray<juce::Component> items;
};

//==============================================================================
// Titled container. Its title is a menu (Copy / Paste / Vary / Randomise [/ Copy to Lane]); controls in the
// title bar (headerItems) sit right of the title.
class Panel : public juce::Component
{
public:
    Panel (Ctx& c, const juce::String& title, int laneIndex = -1, bool laneMenu = false);
    juce::String title; juce::Colour stripe;
    Knob* knob (const juce::String& id, const juce::String& label);
    Choice* choice (const juce::String& id, const juce::String& label);
    ChoiceChip* menu (const juce::String& id, const juce::String& caption, int width);
    Chip* chip (const juce::String& id, const juce::String& text);
    Stack* stack (int width);
    ChoiceChip* stackMenu (Stack* s, const juce::String& id, const juce::String& caption);
    Chip* stackChip (Stack* s, const juce::String& id, const juce::String& text);
    void addCustom (juce::Component* c) { addAndMakeVisible (c); flow.add (c); }
    void addHeader (juce::Component* c, bool own = false) { addAndMakeVisible (c); header.add (c); if (own) owned.add (c); }
    void clearControls();
    void registerIds (const juce::StringArray& ids) { pids.addArray (ids); }
    int layoutFlow (int width);          // returns height
    void resized() override { layoutHeader(); }
    void layoutHeader();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::OwnedArray<juce::Component> owned; juce::Array<juce::Component*> flow, header; juce::StringArray pids;
    static constexpr int titleH = 22;
    int titleW = 0;                      // width reserved for the title text (0 = measured)
private:
    void showMenu();
    Ctx& ctx; int lane; bool laneMenu;
};
} // namespace cz
