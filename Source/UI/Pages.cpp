#include "Pages.h"

using namespace juce;

namespace cz
{
namespace
{
    template <typename T> T* own (OwnedArray<Component>& o, T* c) { o.add (c); return c; }

    // full lane EQ editor in its own window
    class EqEditor : public Component
    {
    public:
        EqEditor (Ctx& c, int lane) : curve (c, laneId (lane, ""), lane), knobs (c, "EQ  /  LANE " + String (lane + 1))
        {
            addAndMakeVisible (curve); addAndMakeVisible (knobs);
            knobs.chip (laneId (lane, "eqon"), "ON");
            for (auto kv : { std::pair<const char*, const char*> { "hpf", "HPF" }, { "lsf", "Low F" }, { "lsg", "Low G" }, { "mf", "Mid F" }, { "mg", "Mid G" },
                             { "mq", "Mid Q" }, { "hsf", "High F" }, { "hsg", "High G" }, { "lpf", "LPF" } }) knobs.knob (laneId (lane, kv.first), kv.second);
            auto* st = knobs.stack (120); knobs.stackMenu (st, laneId (lane, "hpfs"), "HPF"); knobs.stackMenu (st, laneId (lane, "lpfs"), "LPF");
            knobs.knob (laneId (lane, "eqmorph"), "Morph");
            setSize (720, 380);
        }
        void resized() override { auto r = getLocalBounds().reduced (8); curve.setBounds (r.removeFromTop (240)); r.removeFromTop (8); knobs.setBounds (r.withHeight (knobs.layoutFlow (r.getWidth()))); }
        void paint (Graphics& g) override { g.fillAll (Theme::c().bg); }
        EqCurve curve; Panel knobs;
    };

    // places `left` at the panel's top-left and flows the other controls in the space to its right
    int layoutBeside (Panel& p, Component* left, int width)
    {
        const int pad = 7, gapX = 3, gapY = 4;
        left->setTopLeftPosition (pad, Panel::titleH + 5);
        const int x0 = pad + left->getWidth() + 8;
        int x = x0, y = Panel::titleH + 5, rowH = 0;
        for (auto* c : p.flow)
        {
            if (c == left || ! c->isVisible()) continue;
            const int w = c->getWidth(), h = c->getHeight();
            if (x + w > width - pad && x > x0) { x = x0; y += rowH + gapY; rowH = 0; }
            c->setTopLeftPosition (x, y); x += w + gapX; rowH = jmax (rowH, h);
        }
        return jmax (y + rowH, Panel::titleH + 5 + left->getHeight()) + pad;
    }

    String routesOf (Ctx& ctx, int src)
    {
        const auto dn = destNames(); StringArray s;
        for (int i = 0; i < kNumSlots; ++i) if (ctx.choice (slotId (i, "src")) == src && ctx.choice (slotId (i, "dst")) > 0) s.add (dn[ctx.choice (slotId (i, "dst"))]);
        return s.isEmpty() ? String ("not routed") : String::fromUTF8 ("\xe2\x86\x92 ") + s.joinIntoString (",  ");
    }
}

//==============================================================================
LaneColumn::LaneColumn (Ctx& c, int l)
    : ctx (c), lane (l), header (c, "LANE " + String (l + 1), l, true), tune (c, "TUNE", l), motor (c, "MOTOR", l), filter (c, "FILTER", l),
      env (c, "ENVELOPE", l), view (c, "", l), out (c, "OUTPUT", l)
{
    for (auto* p : { &header, &tune, &motor, &filter, &env, &view, &out }) addAndMakeVisible (p);
    // header: engine, power, solo, mute, MIDI channel
    engineChip = new ChoiceChip (c, laneId (l, "engine"), "", 170); header.addHeader (engineChip, true); header.pids.add (laneId (l, "engine"));
    for (auto kv : { std::pair<const char*, const char*> { "power", "PWR" }, { "solo", "S" }, { "mute", "M" } })
    { auto* ch = new Chip (c, laneId (l, kv.first), kv.second); header.addHeader (ch, true); }
    header.addHeader (new ChoiceChip (c, laneId (l, "chan"), "CH", 74), true);

    // tune: drift menus in the title bar, pitch and subs below
    tune.titleW = 52;
    for (auto kv : { std::pair<const char*, const char*> { "driftp", "Drift P" }, { "driftf", "Drift F" }, { "driftl", "Drift L" } })
    { auto* ch = new ChoiceChip (c, laneId (l, kv.first), kv.second, 112); tune.addHeader (ch, true); tune.pids.add (laneId (l, kv.first)); }
    tune.knob (laneId (l, "pitch"), "Semi"); tune.knob (laneId (l, "fine"), "Fine");
    tune.knob (laneId (l, "sub1lev"), "Sub 1"); tune.knob (laneId (l, "sub2lev"), "Sub 2");
    auto* so = tune.stack (100); tune.stackMenu (so, laneId (l, "sub1oct"), "Sub 1 oct"); tune.stackMenu (so, laneId (l, "sub2oct"), "Sub 2 oct");

    // filter
    filter.knob (laneId (l, "cut"), "Cutoff"); filter.knob (laneId (l, "res"), "Res");
    auto* fs = filter.stack (150); filter.stackMenu (fs, laneId (l, "ftype"), "Type"); filter.stackMenu (fs, laneId (l, "fslope"), "Slope");
    auto* fl = filter.stack (150); filter.stackMenu (fl, laneId (l, "lpg"), "LPG");

    // EQ / SCOPE view
    view.titleW = 10;
    for (int v = 0; v < 2; ++v)
    {
        auto* t = tabChips.add (new ActionChip (v == 0 ? "EQ" : "SCOPE", [this, v] { setView (v); }));
        t->isOn = [this, v] { return ctx.prefs.laneView[lane] == v; }; t->onCol = Theme::c().accent2; t->setSize (v == 0 ? 34 : 52, 18); view.addHeader (t);
    }
    auto* eqon = new Chip (c, laneId (l, "eqon"), "ON"); view.addHeader (eqon, true);
    for (int s = 0; s < 4; ++s)
    {
        auto* ch = eqChips.add (new ActionChip (String::charToString ((juce_wchar) ('A' + s)), [this, s] { ctx.proc.undo.beginNewTransaction(); ctx.setReal (laneId (lane, "eqsnap"), (float) s); }));
        ch->isOn = [this, s] { return ctx.choice (laneId (lane, "eqsnap")) == s; }; ch->setSize (22, 18); view.addHeader (ch);
    }
    auto* rst = eqChips.add (new ActionChip ("RST", [this] { ctx.proc.undo.beginNewTransaction(); ctx.proc.eqResetSnapshots (lane); })); rst->setSize (36, 18); view.addHeader (rst);
    rst->setTooltip ("Reset the four EQ snapshots to flat");
    auto* ed = eqChips.add (new ActionChip ("EDIT", [this] { if (ctx.openFloating) ctx.openFloating (new EqEditor (ctx, lane), "Lane " + String (lane + 1) + " EQ"); })); ed->setSize (40, 18); view.addHeader (ed);
    ed->setTooltip ("Open the full EQ editor in its own window");
    static const char* sm[4] = { "2D", "WAVE", "PHASE", "GRAIN" };
    for (int m = 0; m < 4; ++m)
    {
        auto* ch = scopeChips.add (new ActionChip (sm[m], [this, m] { ctx.prefs.scopeMode[lane] = m; ctx.prefs.save(); }));
        ch->isOn = [this, m] { return ctx.prefs.scopeMode[lane] == m; }; ch->setSize (m == 0 ? 30 : 50, 18); view.addHeader (ch);
    }
    curve = std::make_unique<EqCurve> (c, laneId (l, ""), l); view.addCustom (curve.get());
    morph = view.knob (laneId (l, "eqmorph"), "Morph");
    scopeView = std::make_unique<Scope> (c, l); view.addCustom (scopeView.get());
    for (auto k : { "eqon", "hpf", "hpfs", "lsf", "lsg", "mf", "mg", "mq", "hsf", "hsg", "lpf", "lpfs" }) view.pids.add (laneId (l, k));

    // output
    out.knob (laneId (l, "level"), "Level"); out.knob (laneId (l, "pan"), "Pan"); out.knob (laneId (l, "width"), "Width"); out.knob (laneId (l, "vspread"), "V.Spread");
    out.knob (laneId (l, "drive"), "Drive");
    auto* df = out.stack (150); out.stackMenu (df, laneId (l, "dflav"), "Drive");
    out.knob (laneId (l, "mono"), "Mono"); out.knob (laneId (l, "fx1"), "Send A"); out.knob (laneId (l, "fx2"), "Send B"); out.knob (laneId (l, "fx3"), "Send C");
    setView (ctx.prefs.laneView[lane]);
    timerCallback();
    startTimerHz (8);
}

void LaneColumn::setView (int v)
{
    ctx.prefs.laneView[lane] = v; ctx.prefs.save();
    const bool eq = v == 0;
    curve->setVisible (eq); morph->setVisible (eq); scopeView->setVisible (! eq);
    for (auto* h : view.header)
    {
        const bool isTab = tabChips.contains (dynamic_cast<ActionChip*> (h));
        const bool isScope = scopeChips.contains (dynamic_cast<ActionChip*> (h));
        h->setVisible (isTab || (eq ? ! isScope : isScope));
    }
    view.layoutHeader();
    for (auto* t : tabChips) t->repaint();
    if (onHeightChanged) onHeightChanged();
}

void LaneColumn::buildMotor()
{
    motor.clearControls();
    const int e = ctx.proc.engineOfLane (lane);
    const auto& sp = engineSpecs()[(size_t) jmax (0, e)];
    motor.title = e > 0 ? String ("MOTOR  /  ") + String (sp.name).toUpperCase() : String ("MOTOR");
    motor.stripe = Theme::engine (e);
    motorKnobs.clear(); motorChoice0 = -1;
    for (auto& p : sp.p) { auto* k = motor.knob (engId (lane, e, p.key), p.name); k->setColour (Theme::engine (e)); motorKnobs.add (k); }
    for (size_t i = 0; i < sp.c.size(); i += 2)
    {
        auto* st = motor.stack (150);
        for (size_t j = i; j < std::min (sp.c.size(), i + 2); ++j) motor.stackMenu (st, engId (lane, e, sp.c[j].key), sp.c[j].name)->accent = Theme::engine (e);
    }
    header.stripe = Theme::engine (e);
    engineChip->accent = Theme::engine (e);
    engineChip->setTooltip (e > 0 ? String (sp.blurb) : String ("No engine: pick one to bring this lane to life."));
    header.repaint(); motor.repaint();
}

void LaneColumn::buildEnv()
{
    env.header.clear();          // the header chips are owned by the panel: clearControls deletes them
    env.clearControls();
    const int m = ctx.choice (laneId (lane, "emode"));
    env.titleW = 78;
    auto* mc = new ChoiceChip (ctx, laneId (lane, "emode"), "Mode", 120); env.owned.add (mc); env.addHeader (mc); env.pids.add (laneId (lane, "emode"));
    auto* sc = new ChoiceChip (ctx, laneId (lane, "esub"), "", 112); env.owned.add (sc); env.addHeader (sc); env.pids.add (laneId (lane, "esub"));
    auto K = [&] (const char* k, const char* l) { env.knob (laneId (lane, k), l); };
    if (m == 0)
    {
        K ("edel", "Delay"); K ("eatt", "Attack"); K ("edec", "Decay"); K ("esus", "Sustain"); K ("erel", "Release");
        auto* st = env.stack (88); env.stackMenu (st, laneId (lane, "ecatt"), "Att"); env.stackMenu (st, laneId (lane, "ecdec"), "Dec");
        auto* s2 = env.stack (88); env.stackMenu (s2, laneId (lane, "ecrel"), "Rel");
    }
    else if (m == 1) { K ("vrf", "Rise F"); K ("vff", "Fall F"); K ("vrs", "Rise S"); K ("vfs", "Fall S"); K ("vmix", "Mix"); K ("vmem", "Memory"); K ("vshape", "Shape"); K ("vdrift", "Drift"); }
    else if (m == 2) { K ("elrate", "Rate"); K ("erel", "Release"); auto* st = env.stack (130); env.stackMenu (st, laneId (lane, "elshape"), "Shape"); }
    else { K ("evtime", "Time"); K ("erel", "Release"); auto* st = env.stack (130); env.stackMenu (st, laneId (lane, "evsrc"), "Shape"); }
    env.layoutHeader();
}

void LaneColumn::timerCallback()
{
    const int e = ctx.proc.engineOfLane (lane), m = ctx.choice (laneId (lane, "emode"));
    bool changed = false;
    if (e != engine) { engine = e; buildMotor(); changed = true; }
    if (m != envMode) { envMode = m; buildEnv(); changed = true; }
    if (engine > 0 && ! engineSpecs()[(size_t) engine].c.empty())
    {   // Maps / Ecosystems: knob names follow the selected map or model
        const int c0 = ctx.choice (engId (lane, engine, engineSpecs()[(size_t) engine].c[0].key));
        if (c0 != motorChoice0) { motorChoice0 = c0; for (int k = 0; k < motorKnobs.size(); ++k) motorKnobs[k]->setLabel (engineParamLabel (engine, k, c0)); }
    }
    for (auto* c : eqChips) c->repaint();
    for (auto* c : scopeChips) c->repaint();
    if (changed && onHeightChanged) onHeightChanged();
}

int LaneColumn::layoutFor (int w, int fillH)
{
    const int gap = 6;
    const bool eq = ctx.prefs.laneView[lane] == 0;
    auto run = [&] (int viewH)
    {
        int y = 0;
        curve->setSize (w - 14 - (eq ? Knob::W + 3 : 0), viewH);
        scopeView->setSize (w - 14, viewH);
        auto place = [&] (Panel& p) { const int h = p.flow.isEmpty() ? Panel::titleH : p.layoutFlow (w); p.setBounds (0, y, w, h); y += h + gap; };
        for (auto* p : { &header, &tune, &motor, &filter, &env, &view, &out }) place (*p);
        return y - gap;
    };
    int h = run (96);
    if (fillH > h) h = run (jmin (96 + fillH - h, 300));   // 0.8: the spare height goes to the EQ curve / scope
    setSize (w, h);
    return h;
}

MainPage::MainPage (Ctx& c) : ctx (c)
{
    for (int l = 0; l < kNumLanes; ++l)
    {
        auto* col = cols.add (new LaneColumn (c, l));
        col->onHeightChanged = [this] { relayout(); };
        body.addAndMakeVisible (col);
    }
}
void MainPage::relayout()
{
    const int w = bodyWidth(), gap = 8;
    const int cw = (w - gap * (kNumLanes + 1)) / kNumLanes;
    int maxH = 0;
    const int fill = jmax (0, view.getHeight() - 2 * gap);
    for (int l = 0; l < kNumLanes; ++l) { const int h = cols[l]->layoutFor (cw, fill); cols[l]->setTopLeftPosition (gap + l * (cw + gap), gap); maxH = jmax (maxH, h); }
    body.setSize (w, maxH + gap * 2);
}

//==============================================================================
ModulatorsPage::ModulatorsPage (Ctx& c) : ctx (c), loop (c, "LFO LOOP")
{
    body.addAndMakeVisible (loop);
    loop.titleW = 74;
    loop.addHeader (new Chip (c, "lfo_loop", "LOCK"), true);
    loop.addHeader (new ChoiceChip (c, "lfo_loopsync", "Sync", 96), true);
    loop.addHeader (new ChoiceChip (c, "lfo_loopdiv", "Length", 124), true);
    loop.knob ("lfo_looplen", "Len (s)");
    for (int i = 0; i < kNumLfo; i += 2)
    {   // LINK is a bank setting: LFO 1 can lead 2 or 4 LFOs, LFO 3 can lead LFO 4
        auto* st = loop.stack (150); loop.stackMenu (st, lfoId (i, "link"), "LFO " + String (i + 1) + " link"); loop.stackMenu (st, lfoId (i, "linkrel"), "Relation");
    }
    linkScope = own (extras, new LinkScope (c)); loop.addCustom (linkScope);

    auto headerChips = [this] (Panel* p, const String& onId, int src, const String& retrigId)
    {
        p->addHeader (new Chip (ctx, onId, "ON"), true);
        auto* a = own (extras, new ActionChip ("ASSIGN", [this, src] { ctx.assignSource = ctx.assignSource == src ? -1 : src; }));
        a->isOn = [this, src] { return ctx.assignSource == src; }; a->onCol = Theme::c().warn; a->setSize (56, 18);
        a->setTooltip ("Click, then click any knob to route this modulator to it"); p->addHeader (a);
        if (retrigId.isNotEmpty()) p->addHeader (new Chip (ctx, retrigId, "RETRIG"), true);
    };
    auto routeLine = [this] (Panel* p, int src) { auto* rt = own (extras, new TextLine ([this, src] { return routesOf (ctx, src); }, 10.f)); routing.add (rt); p->addCustom (rt); };

    for (int i = 0; i < kNumLfo; ++i)
    {
        auto* p = lfo.add (new Panel (c, "LFO " + String (i + 1))); body.addAndMakeVisible (p);
        p->stripe = Theme::engine (i + 1); p->titleW = 54;
        headerChips (p, lfoId (i, "on"), S_Lfo1 + i, lfoId (i, "retrig"));
        previews.add (own (extras, new LfoPreview (c, i))); p->addCustom (previews.getLast());
        p->knob (lfoId (i, "rate"), "Rate"); p->knob (lfoId (i, "level"), "Level"); p->knob (lfoId (i, "phase"), "Phase");
        p->knob (lfoId (i, "slew"), "Slew"); p->knob (lfoId (i, "skew"), "Skew"); p->knob (lfoId (i, "afade"), "Fade In");
        p->knob (lfoId (i, "rfade"), "Fade Out");
        p->addHeader (new ChoiceChip (c, lfoId (i, "wave"), "", 118), true); p->pids.add (lfoId (i, "wave"));
        auto* s1 = p->stack (128); p->stackMenu (s1, lfoId (i, "sync"), "Sync"); p->stackMenu (s1, lfoId (i, "div"), "Div");
        auto* s2 = p->stack (128); p->stackMenu (s2, lfoId (i, "mode"), "Voice"); p->stackMenu (s2, lfoId (i, "dist"), "Dist");
        routeLine (p, S_Lfo1 + i);
    }
    for (int i = 0; i < kNumVenv; ++i)
    {
        auto* p = venv.add (new Panel (c, "VENV " + String (i + 1))); body.addAndMakeVisible (p);
        p->stripe = Theme::c().accent2; p->titleW = 62;
        headerChips (p, venvId (i, "on"), S_Venv1 + i, venvId (i, "retrig"));
        auto* sh = own (extras, new ActionChip ("SHAPE", {})); sh->setSize (56, 18);
        sh->fn = [this, i, sh] { shapeMenu (i, sh); }; p->addHeader (sh);
        auto* cv = own (extras, new VenvCanvas (c, i)); canvases.add (cv);
        auto* lines = own (extras, new ActionChip ("LINES", [cv] { cv->freeDraw = false; })); lines->isOn = [cv] { return ! cv->freeDraw; }; lines->setSize (50, 18); p->addHeader (lines);
        auto* fr = own (extras, new ActionChip ("DRAW", [cv] { cv->freeDraw = true; })); fr->isOn = [cv] { return cv->freeDraw; }; fr->setSize (48, 18); p->addHeader (fr);
        auto* nm = own (extras, new TextLine ([this, i] { return ctx.proc.venvTree (i).getProperty ("name").toString(); }, 11.f)); nm->setSize (190, 18); p->addHeader (nm);
        p->addCustom (cv);
        p->knob (venvId (i, "time"), "Time"); p->knob (venvId (i, "level"), "Level");
        p->knob (venvId (i, "za"), "A Lvl"); p->knob (venvId (i, "zd"), "D Lvl"); p->knob (venvId (i, "zs"), "S Lvl"); p->knob (venvId (i, "zr"), "R Lvl");
        p->knob (venvId (i, "pa"), "Att Pt"); p->knob (venvId (i, "pd"), "Dec Pt"); p->knob (venvId (i, "ps"), "S/R Pt");
        auto* s1 = p->stack (150); p->stackMenu (s1, venvId (i, "sync"), "Sync"); p->stackMenu (s1, venvId (i, "div"), "Div");
        auto* s2 = p->stack (150); p->stackMenu (s2, venvId (i, "mode"), "Mode"); p->stackMenu (s2, venvId (i, "voicing"), "Voice");
        routeLine (p, S_Venv1 + i);
    }
    for (int i = 0; i < kNumAttr; ++i)
    {
        auto* p = attr.add (new Panel (c, "ATTR " + String (i + 1))); body.addAndMakeVisible (p);
        p->stripe = Theme::c().warn; p->titleW = 58;
        headerChips (p, attrId (i, "on"), S_Attr1 + i, attrId (i, "retrig"));
        p->addHeader (new ChoiceChip (c, attrId (i, "type"), "", 112), true); p->pids.add (attrId (i, "type"));
        attrViews.add (own (extras, new AttractorView (c, i))); p->addCustom (attrViews.getLast());
        p->knob (attrId (i, "rate"), "Rate");
        attrP1.add (p->knob (attrId (i, "p1"), "P1")); attrP2.add (p->knob (attrId (i, "p2"), "P2"));
        p->knob (attrId (i, "smooth"), "Smooth"); p->knob (attrId (i, "level"), "Level");
        auto* s1 = p->stack (86); p->stackMenu (s1, attrId (i, "out"), "Out"); p->stackMenu (s1, attrId (i, "mode"), "Voice");
        auto* s2 = p->stack (86); p->stackMenu (s2, attrId (i, "sync"), "Sync"); p->stackMenu (s2, attrId (i, "div"), "Div");
        routeLine (p, S_Attr1 + i);
    }
    for (int i = 0; i < kNumTrig; ++i)
    {
        auto* p = trig.add (new Panel (c, "TRIGGER " + String (i + 1))); body.addAndMakeVisible (p);
        p->stripe = Theme::c().red; p->titleW = 84;
        headerChips (p, trigId (i, "on"), S_Trig1 + i, {});
        auto* lamp = own (extras, new LevelMeter ([this, i] { return ctx.proc.ui.trigVal[i].load(); })); lamp->setSize (10, Knob::H); p->addCustom (lamp);
        p->knob (trigId (i, "rate"), "Rate"); p->knob (trigId (i, "dev"), "Deviation"); p->knob (trigId (i, "prob"), "Prob");
        p->knob (trigId (i, "len"), "Length"); p->knob (trigId (i, "level"), "Level");
        auto* s1 = p->stack (128); p->stackMenu (s1, trigId (i, "mode"), "Mode"); p->stackMenu (s1, trigId (i, "shape"), "Out");
        auto* s2 = p->stack (128); p->stackMenu (s2, trigId (i, "sync"), "Sync"); p->stackMenu (s2, trigId (i, "div"), "Div");
        auto* s3 = p->stack (140); p->stackMenu (s3, trigId (i, "dist"), "Dist"); p->stackMenu (s3, trigId (i, "action"), "Action");
        routeLine (p, S_Trig1 + i);
    }
    startTimerHz (8);
}

void ModulatorsPage::shapeMenu (int i, Component* target)
{
    PopupMenu m, fac, usr;
    for (int b = 0; b < 10; ++b)
    {
        PopupMenu bank;
        for (int k = 0; k < 10; ++k) bank.addItem (100 + b * 10 + k, factoryShapeName (b * 10 + k));
        fac.addSubMenu ("Bank " + String::charToString ((juce_wchar) ('A' + b)), bank);
    }
    const auto names = ctx.pm.userShapeNames();
    for (int k = 0; k < names.size(); ++k) usr.addItem (1000 + k, names[k]);
    m.addSubMenu ("Factory shapes", fac);
    m.addSubMenu ("User shapes", usr, names.size() > 0);
    m.addSeparator();
    m.addItem (1, "Save", names.contains (ctx.proc.venvTree (i).getProperty ("name").toString()));
    m.addItem (2, "Save As...");
    m.addItem (3, "Browse shapes folder");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [this, i, names] (int r)
    {
        if (r >= 100 && r < 200) { ctx.proc.undo.beginNewTransaction(); ctx.proc.setShape (i, factoryShape (r - 100), factoryShapeName (r - 100)); }
        else if (r >= 1000) { VShape s; if (ctx.pm.loadUserShape (names[r - 1000], s)) { ctx.proc.undo.beginNewTransaction(); ctx.proc.setShape (i, s, names[r - 1000]); } }
        else if (r == 1) ctx.pm.saveUserShape (ctx.proc.venvTree (i).getProperty ("name").toString(), ctx.proc.getShape (i));
        else if (r == 2)
        {
            auto* w = new AlertWindow ("Save VENV shape", "Name for this shape:", MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", "My shape"); w->addButton ("Save", 1, KeyPress (KeyPress::returnKey)); w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
            w->enterModalState (true, ModalCallbackFunction::create ([this, i, w] (int res)
            {
                if (res == 1) { const auto n = w->getTextEditorContents ("name").trim(); if (n.isNotEmpty() && ctx.pm.saveUserShape (n, ctx.proc.getShape (i))) ctx.proc.setShape (i, ctx.proc.getShape (i), n); }
            }), true);
        }
        else if (r == 3) { PresetManager::venvDir().createDirectory(); PresetManager::venvDir().revealToUser(); }
    });
}

void ModulatorsPage::timerCallback()
{
    for (int i = 0; i < kNumAttr; ++i)
    {
        const int t = ctx.choice (attrId (i, "type"));
        attrP1[i]->setLabel (attrPName (t, 0)); attrP2[i]->setLabel (attrPName (t, 1));
    }
    for (auto* r : routing) r->refresh();
    for (auto* e : extras) if (auto* a = dynamic_cast<ActionChip*> (e)) if (a->isOn) a->repaint();
}

void ModulatorsPage::relayout()
{
    const int w = bodyWidth(), gap = 8; int y = gap;
    linkScope->setSize (jmax (200, w - 2 * gap - 14 - Knob::W - 3 - 2 * 153), Knob::H);
    const int lh = loop.layoutFlow (w - 2 * gap); loop.setBounds (gap, y, w - 2 * gap, lh); y += lh + gap;
    auto row = [&] (OwnedArray<Panel>& ps, std::function<int (int, int)> layout)
    {
        const int n = ps.size(), cw = (w - gap * (n + 1)) / n;
        int rowH = 0;
        for (int k = 0; k < n; ++k) rowH = jmax (rowH, layout (k, cw));
        for (int k = 0; k < n; ++k) ps[k]->setBounds (gap + k * (cw + gap), y, cw, rowH);
        y += rowH + gap;
    };
    int ri = 0;
    row (lfo, [&] (int k, int cw) { previews[k]->setSize (cw - 14, 30); routing[ri + k]->setSize (cw - 14, 14); return lfo[k]->layoutFlow (cw); });
    ri += kNumLfo;
    row (venv, [&] (int k, int cw)
    {
        canvases[k]->setSize (jmin (270, cw / 2 - 20), Knob::H * 2 + 4 + 14);
        routing[ri + k]->setSize (cw - 14 - canvases[k]->getWidth() - 8, 14);
        return layoutBeside (*venv[k], canvases[k], cw);
    });
    ri += kNumVenv;
    row (attr, [&] (int k, int cw)
    {
        attrViews[k]->setSize (jmin (110, cw / 3), Knob::H * 2 + 4);
        routing[ri + k]->setSize (cw - 14 - attrViews[k]->getWidth() - 8, 14);
        return layoutBeside (*attr[k], attrViews[k], cw);
    });
    ri += kNumAttr;
    row (trig, [&] (int k, int cw) { routing[ri + k]->setSize (cw - 14, 14); return trig[k]->layoutFlow (cw); });
    body.setSize (w, y);
}

//==============================================================================
MatrixRow::MatrixRow (Ctx& c, int s) : ctx (c), slot (s)
{
    src = std::make_unique<ChoiceChip> (c, slotId (s, "src"), "", 176); addAndMakeVisible (*src);
    src->menuFn = [this] (PopupMenu& m)
    {
        const auto names = sourceNames(); const int cur = ctx.choice (slotId (slot, "src"));
        m.addItem (1, "None", true, cur == 0);
        for (auto grp : { "LFOs", "VENV", "Attractors", "Triggers", "Lane Envelopes", "MIDI / MPE", "Macros", "Other" })
        {
            PopupMenu sub;
            for (int i = 1; i < S_Count; ++i) if (sourceGroup (i) == grp) sub.addItem (i + 1, names[i], true, i == cur);
            m.addSubMenu (grp, sub);
        }
    };
    pol = std::make_unique<ChoiceChip> (c, slotId (s, "pol"), "", 84); addAndMakeVisible (*pol);
    curve = std::make_unique<ChoiceChip> (c, slotId (s, "curve"), "", 84); addAndMakeVisible (*curve);
    quant = std::make_unique<ChoiceChip> (c, slotId (s, "quant"), "", 92); addAndMakeVisible (*quant);
    for (auto* k : { &cc, &amt, &lag, &fin, &fout, &jit })
    {
        static const char* keys[6] = { "cc", "amt", "lag", "fin", "fout", "jit" };
        const int idx = (int) (k - &cc);
        *k = std::make_unique<Knob> (c, slotId (s, keys[idx]), "", true); addAndMakeVisible (k->get());
    }
    addAndMakeVisible (dst); addAndMakeVisible (del);
    dst.onClick = [this] { destMenu(); };
    del.onClick = [this] { ctx.removeRoute (slot); };
    del.setTooltip ("Remove this route");
    refresh();
}
int MatrixRow::status (Ctx& c, int s)
{
    const int si = c.choice (slotId (s, "src")), di = c.choice (slotId (s, "dst"));
    if (si <= 0 || di <= 0 || std::abs (c.real (slotId (s, "amt"))) < 1e-6f) return 0;
    if (di >= kDestLaneBase && di < kDestLfoRate)
    {
        const int l = (di - kDestLaneBase) / LD_Count, k = (di - kDestLaneBase) % LD_Count;
        const int e = c.proc.engineOfLane (l);
        if (e <= 0) return 3;
        if (k >= LD_M1 && k <= LD_M6 && k - LD_M1 >= (int) engineSpecs()[(size_t) e].p.size()) return 3;
    }
    // modulator graph: LFOs, VENVs, attractors and triggers can modulate each other; a loop is flagged
    constexpr int oV = kNumLfo, oA = oV + kNumVenv, oT = oA + kNumAttr, N = oT + kNumTrig;
    auto modOfSrc = [&] (int x) { if (x >= S_Lfo1 && x < S_Venv1) return x - S_Lfo1; if (x >= S_Venv1 && x < S_Attr1) return oV + x - S_Venv1;
                                  if (x >= S_Attr1 && x < S_Env1) return oA + x - S_Attr1; if (x >= S_Trig1 && x < S_Trig1 + kNumTrig) return oT + x - S_Trig1; return -1; };
    auto modOfDst = [&] (int d)
    {
        if (d >= kDestLfoRate && d < kDestVenvTime) return (d - kDestLfoRate) % kNumLfo;
        if (d >= kDestVenvTime && d < kDestAttrRate) return oV + (d - kDestVenvTime) % kNumVenv;
        if (d >= kDestAttrRate && d < kDestLoopLen) return oA + (d - kDestAttrRate) % kNumAttr;
        if (d >= kDestTrigRate && d < kNumDests) return oT + (d - kDestTrigRate) % kNumTrig;
        return -1;
    };
    const bool polySrc = isPolySourceKind (si)
                         || (si >= S_Lfo1 && si < S_Venv1 && c.choice (lfoId (si - S_Lfo1, "mode")) == 1)
                         || (si >= S_Venv1 && si < S_Attr1 && c.choice (venvId (si - S_Venv1, "voicing")) == 1)
                         || (si >= S_Attr1 && si < S_Env1 && c.choice (attrId (si - S_Attr1, "mode")) == 1);
    bool globalDest = di >= kDestLfoRate;
    if (di < kDestLfoRate) { const int k = (di - kDestLaneBase) % LD_Count; globalDest = k == LD_Pan || k == LD_Width || k == LD_Drive || (k >= LD_Fx1 && k <= LD_EqMorph); }
    if (polySrc && globalDest) return 4;
    const int a = modOfSrc (si), b = modOfDst (di);
    if (a >= 0 && b >= 0)
    {
        bool adj[N][N] = {};
        for (int i = 0; i < kNumSlots; ++i)
        {
            const int x = modOfSrc (c.choice (slotId (i, "src"))), y = modOfDst (c.choice (slotId (i, "dst")));
            if (x >= 0 && y >= 0) adj[x][y] = true;
        }
        bool seen[N] = {}; Array<int> stack { b };
        while (! stack.isEmpty()) { const int n = stack.removeAndReturn (stack.size() - 1); if (n == a) return 2; if (seen[n]) continue; seen[n] = true; for (int m = 0; m < N; ++m) if (adj[n][m]) stack.add (m); }
    }
    return 1;
}
void MatrixRow::refresh()
{
    const int d = ctx.choice (slotId (slot, "dst"));
    const String t = d > 0 ? destNames()[d] : String ("-");
    if (dst.getButtonText() != t) dst.setButtonText (t);
    const bool isCC = ctx.choice (slotId (slot, "src")) == S_CC;
    cc->setAlpha (isCC ? 1.f : 0.25f);
    const int st = status (ctx, slot);
    if (st != lastStatus) { lastStatus = st; repaint(); }
}
void MatrixRow::destMenu()
{
    PopupMenu m; const auto dn = destNames();
    StringArray groups; for (int d = 1; d < kNumDests; ++d) groups.addIfNotAlreadyThere (destGroup (d));
    const int cur = ctx.choice (slotId (slot, "dst"));
    m.addItem (1000, "None");
    for (auto& gname : groups)
    {
        PopupMenu sub;
        if (gname == "FX")
        {
            for (int b = 0; b < kNumBuses; ++b) sub.addItem (1000 + kDestBusLevel + b, dn[kDestBusLevel + b], true, cur == kDestBusLevel + b);
            for (int b = 0; b < kNumChains; ++b)
            {
                PopupMenu bs;
                for (int s = 0; s < kSlotsPerBus; ++s)
                {
                    const int t = ctx.choice (fxId (b, s, "type"));
                    for (int k = 0; k < kFxParams; ++k)
                    {
                        const int d = fxDest (b, s, k);
                        const String nm = t > 0 && *fxParamName (t, k) ? String (kFxTypeNames[t]) + " " + fxParamName (t, k) : String();
                        if (nm.isNotEmpty()) bs.addItem (1000 + d, "Slot " + String (s + 1) + "  " + nm, true, cur == d);
                    }
                }
                sub.addSubMenu (b == kInsertChain ? String ("Insert") : "Bus " + chainName (b), bs);
            }
        }
        else for (int d = 1; d < kNumDests; ++d) if (destGroup (d) == gname) sub.addItem (1000 + d, dn[d], true, cur == d);
        m.addSubMenu (gname, sub);
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&dst), [this] (int r) { if (r >= 1000) { ctx.proc.undo.beginNewTransaction(); ctx.setReal (slotId (slot, "dst"), (float) (r - 1000)); } });
}
const int MatrixRow::kCols[13] = { 34, 180, 30, 236, 34, 90, 90, 36, 36, 36, 36, 98, 26 };
const char* const MatrixRow::kColNames[13] = { "", "SOURCE", "CC", "DESTINATION", "AMT", "POLARITY", "CURVE", "LAG", "IN", "OUT", "JIT", "QUANTISE", "" };
void MatrixRow::resized()
{
    auto r = getLocalBounds().reduced (0, 6); r.removeFromLeft (kCols[0]);
    int c = 1;
    auto put = [&] (Component& comp, int py = 0) { comp.setBounds (r.removeFromLeft (kCols[c++]).reduced (2, py)); };
    put (*src); put (*cc); put (dst); put (*amt);
    put (*pol); put (*curve); put (*lag); put (*fin); put (*fout); put (*jit);
    put (*quant); put (del, 1);
}
void MatrixRow::paint (Graphics& g)
{
    auto& t = Theme::c();
    g.setColour (t.line.withAlpha (0.45f)); g.drawHorizontalLine (getHeight() - 1, 4.f, (float) getWidth() - 4.f);
    const Colour cols[5] = { t.dim.withAlpha (0.4f), t.green, t.blue, t.warn, t.red };
    g.setColour (cols[jlimit (0, 4, lastStatus)]); g.fillEllipse (6.f, getHeight() * 0.5f - 4.f, 8.f, 8.f);
    g.setColour (t.dim); g.setFont (FontOptions (10.f)); g.drawText (String (slot + 1), 16, 0, 16, getHeight(), Justification::centred);
}

MatrixPage::MatrixPage (Ctx& c) : ctx (c), table (c, "MODULATION MATRIX  /  16 ROUTES"), keyPanel (c, "KEYTRACK"), macroPanel (c, "MACROS"), distPanel (c, "DRAWN DISTRIBUTION")
{
    for (auto* p : { &table, &keyPanel, &macroPanel, &distPanel }) body.addAndMakeVisible (p);
    distEd = std::make_unique<KeyEditor> (c, true); distPanel.addCustom (distEd.get());
    distPanel.addHeader (new ChoiceChip (c, "nrand_dist", "Note Random", 170), true);
    distHelp = std::make_unique<TextLine> ([] { return String ("Density used by every 'Drawn' choice (LFO, trigger and Note Random). Higher = more likely."); }, 10.f);
    distPanel.addCustom (distHelp.get());
    header = std::make_unique<TextLine> ([] { return String(); }, 9.5f);
    table.addAndMakeVisible (*header);
    columns = std::make_unique<ColumnHeader>(); table.addAndMakeVisible (*columns);
    for (int i = 0; i < kNumSlots; ++i) table.addAndMakeVisible (rows.add (new MatrixRow (c, i)));
    keyEd = std::make_unique<KeyEditor> (c); keyPanel.addCustom (keyEd.get());
    keyHelp = std::make_unique<TextLine> ([] { return String ("How each MIDI note maps to the Keytrack source. Double-click adds a point, right-click removes it."); }, 10.f);
    keyPanel.addCustom (keyHelp.get());
    for (int i = 0; i < kNumMacros; ++i) macroPanel.knob ("macro" + String (i + 1), "M" + String (i + 1));
    macroRoutes = std::make_unique<TextLine> ([this]
    {
        const auto dn = destNames(); String s;
        for (int m = 0; m < kNumMacros; ++m)
        {
            StringArray d;
            for (int i = 0; i < kNumSlots; ++i) if (ctx.choice (slotId (i, "src")) == S_Macro1 + m && ctx.choice (slotId (i, "dst")) > 0)
                d.add (dn[ctx.choice (slotId (i, "dst"))] + " " + String (ctx.real (slotId (i, "amt")), 2));
            s << "M" << (m + 1) << ": " << (d.isEmpty() ? String ("-") : d.joinIntoString (", ")) << "\n";
        }
        return s;
    }, 10.f);
    macroPanel.addCustom (macroRoutes.get());
    startTimerHz (6);
}
void MatrixPage::ColumnHeader::paint (Graphics& g)
{
    g.setColour (Theme::c().dim); g.setFont (FontOptions (9.5f, Font::bold));
    int x = 0;
    for (int c = 0; c < 13; ++c)
    {
        const bool knobCol = c == 2 || c == 4 || (c >= 7 && c <= 10);
        g.drawText (MatrixRow::kColNames[c], x + 2, 0, MatrixRow::kCols[c] - 4, getHeight(), knobCol ? Justification::centred : Justification::centredLeft);
        x += MatrixRow::kCols[c];
    }
}
void MatrixPage::timerCallback() { for (auto* r : rows) r->refresh(); macroRoutes->refresh(); }
void MatrixPage::relayout()
{
    const int w = bodyWidth(), gap = 8;
    const int tableW = jmin (w - 2 * gap, 1000);
    const bool side = w - tableW - 3 * gap >= 300;
    constexpr int rowH = 36;
    header->setBounds (0, 0, 0, 0);
    columns->setBounds (4, Panel::titleH + 3, tableW - 8, 16);
    for (int i = 0; i < kNumSlots; ++i) rows[i]->setBounds (4, Panel::titleH + 21 + i * rowH, tableW - 8, rowH);
    const int th = Panel::titleH + 26 + kNumSlots * rowH;
    table.setBounds (gap, gap, tableW, th);
    const int sx = side ? tableW + 2 * gap : gap, sy = side ? gap : th + 2 * gap;
    const int sw = side ? w - tableW - 3 * gap : w - 2 * gap;
    keyEd->setSize (sw - 14, 170); keyHelp->setSize (sw - 14, 28);
    const int kh = keyPanel.layoutFlow (sw); keyPanel.setBounds (sx, sy, sw, kh);
    macroRoutes->setSize (sw - 14, 84);
    const int mh = macroPanel.layoutFlow (sw); macroPanel.setBounds (sx, sy + kh + gap, sw, mh);
    distEd->setSize (sw - 14, 130); distHelp->setSize (sw - 14, 28);
    const int dh = distPanel.layoutFlow (sw); distPanel.setBounds (sx, sy + kh + mh + 2 * gap, sw, dh);
    body.setSize (w, jmax (th + gap * 2, sy + kh + mh + dh + gap * 3));
}

//==============================================================================
MasterPage::MasterPage (Ctx& c)
    : ctx (c), chainBtn ("MASTER CHAIN", [this] { view = 0; relayout(); }), fxBtn ("FX  /  SENDS + INSERT", [this] { view = 1; relayout(); }),
      eqP (c, "EQ"), satP (c, "SATURATOR"), compP (c, "COMPRESSOR"), widthP (c, "WIDTH"), limP (c, "LIMITER"), outP (c, "OUTPUT"), visP (c, "VISUALISERS")
{
    chainBtn.isOn = [this] { return view == 0; }; fxBtn.isOn = [this] { return view == 1; };
    body.addAndMakeVisible (chainBtn); body.addAndMakeVisible (fxBtn);
    for (auto* p : { &eqP, &satP, &compP, &widthP, &limP, &outP, &visP }) body.addAndMakeVisible (p);
    eqP.titleW = 34; eqP.addHeader (new Chip (c, "m_eqon", "ON"), true); eqP.addHeader (new ChoiceChip (c, "m_analyzer", "Analyzer", 140), true);
    curve = std::make_unique<EqCurve> (c, "m_", -1); eqP.addCustom (curve.get());
    for (auto kv : { std::pair<const char*, const char*> { "m_hpf", "HPF" }, { "m_lsf", "Low F" }, { "m_lsg", "Low G" }, { "m_mf", "Mid F" }, { "m_mg", "Mid G" },
                     { "m_mq", "Mid Q" }, { "m_hsf", "High F" }, { "m_hsg", "High G" }, { "m_lpf", "LPF" } }) eqP.knob (kv.first, kv.second);
    auto* sl = eqP.stack (110); eqP.stackMenu (sl, "m_hpfs", "HPF"); eqP.stackMenu (sl, "m_lpfs", "LPF");
    satP.titleW = 86; satP.addHeader (new Chip (c, "m_saton", "ON"), true);
    satP.knob ("m_satdrive", "Drive"); satP.knob ("m_satmix", "Mix");
    auto* ss = satP.stack (120); satP.stackMenu (ss, "m_satflav", "Flavour"); satP.stackMenu (ss, "m_satos", "Oversample");
    compP.titleW = 96; compP.addHeader (new Chip (c, "m_compon", "ON"), true); compP.addHeader (new Chip (c, "m_sc", "SIDECHAIN"), true);
    for (auto kv : { std::pair<const char*, const char*> { "m_thr", "Thresh" }, { "m_ratio", "Ratio" }, { "m_att", "Attack" }, { "m_rel", "Release" }, { "m_knee", "Knee" },
                     { "m_cgain", "Makeup" }, { "m_glue", "Glue" }, { "m_schpf", "SC HPF" } }) compP.knob (kv.first, kv.second);
    compGr = std::make_unique<LevelMeter> ([this] { return ctx.proc.masterChain().compGR.load(); }, true); compGr->setSize (14, Knob::H); compP.addCustom (compGr.get());
    widthP.titleW = 58; widthP.addHeader (new Chip (c, "m_widthon", "ON"), true); widthP.knob ("m_ms", "M/S"); widthP.knob ("m_mono", "Bass Mono");
    limP.titleW = 66; limP.addHeader (new Chip (c, "m_limon", "ON"), true); limP.knob ("m_ceil", "Ceiling"); limP.knob ("m_lrel", "Release");
    auto* lr = limP.stack (104); limP.stackMenu (lr, "m_lrelmode", "Release");
    limGr = std::make_unique<LevelMeter> ([this] { return ctx.proc.masterChain().limGR.load(); }, true); limGr->setSize (14, Knob::H); limP.addCustom (limGr.get());
    outP.titleW = 66; outP.addHeader (new Chip (c, "m_bypass", "BYPASS CHAIN"), true); outP.knob ("out_gain", "Level");
    vu = std::make_unique<VuMeter> (c); vu->setSize (130, 200); outP.addCustom (vu.get());
    water = std::make_unique<Waterfall> (c); square = std::make_unique<SquareVis> (c);
    visP.addCustom (water.get()); visP.addCustom (square.get());

    // ---- FX: three send buses and the INSERT chain ----
    for (int b = 0; b < kNumChains; ++b)
    {
        const bool ins = b == kInsertChain;
        auto* bp = busP.add (new Panel (c, ins ? String ("INSERT") : "SEND BUS " + chainName (b))); body.addAndMakeVisible (bp);
        bp->stripe = ins ? Theme::c().warn : Theme::engine (b + 1);
        if (! ins)
        {
            bp->knob (busId (b, "level"), "Return");
            auto* m = own (extras, new LevelMeter ([this, b] { return ctx.proc.ui.busPk[b].load(); })); m->setSize (10, Knob::H); bp->addCustom (m);
        }
        auto* txt = own (extras, new TextLine ([ins, b]
        {
            return ins ? String ("On the whole mix, before the master chain. Reverb, Delay, Freq Shift and Howl add their wet signal over the dry.")
                       : "Fed by each lane's Send " + chainName (b) + ". Slots run top to bottom; the bus returns only what the effects output.";
        }, 10.f));
        txt->setSize (ins ? 330 : 270, Knob::H); bp->addCustom (txt);
        for (int s = 0; s < kSlotsPerBus; ++s)
        {
            auto* sp = slotP.add (new Panel (c, String (s + 1))); body.addAndMakeVisible (sp);
            sp->titleW = 32;
            auto& U = slotUi[b][s];
            U.type = new ChoiceChip (c, fxId (b, s, "type"), "", 160); sp->addHeader (U.type, true); sp->pids.add (fxId (b, s, "type"));
            U.type->menuFn = [this, b, s] (PopupMenu& m)
            {
                const int cur = ctx.choice (fxId (b, s, "type"));
                m.addItem (1, "Empty", true, cur == 0);
                m.addSectionHeader ("Synthstrom Audible Deluge");
                for (int t = 1; t < kNumFxTypes; ++t) if (fxIsDeluge (t)) m.addItem (t + 1, kFxTypeNames[t], true, cur == t);
                m.addSectionHeader ("Caosmo");
                for (int t = 1; t < kNumFxTypes; ++t) if (! fxIsDeluge (t)) m.addItem (t + 1, kFxTypeNames[t], true, cur == t);
            };
            U.type->onUserChange = [this, b, s] (int t)
            {   // a new effect starts from its own defaults
                for (int k = 0; k < kFxParams; ++k) ctx.setNorm (fxId (b, s, ("p" + String (k + 1)).toRawUTF8()), fxParamDefault (t, k));
                ctx.setReal (fxId (b, s, "mode"), t == FX_Reverb ? 1.f : 0.f);
                ctx.setNorm (fxId (b, s, "opt"), 0.f); ctx.setNorm (fxId (b, s, "opt2"), 0.f);
            };
            sp->addHeader (new Chip (c, fxId (b, s, "on"), "ON"), true); sp->pids.add (fxId (b, s, "on"));
            for (int k = 0; k < kFxParams; ++k)
            {
                auto* kn = sp->knob (fxId (b, s, ("p" + String (k + 1)).toRawUTF8()), "P" + String (k + 1));
                kn->setTextFn ([this, b, s, k] (float v) { return fxParamText (ctx.choice (fxId (b, s, "type")), k, v); });
                U.knobs[k] = kn;
            }
            U.mode = sp->menu (fxId (b, s, "mode"), "Mode", 150);
            U.mode->labelFn = [this, b, s] (int i) { return fxModeName (ctx.choice (fxId (b, s, "type")), i); };
            U.mode->countFn = [this, b, s] { return fxModeCount (ctx.choice (fxId (b, s, "type"))); };
            for (int o = 0; o < 2; ++o) { U.opt[o] = sp->chip (fxId (b, s, o == 0 ? "opt" : "opt2"), "OPT"); }
            auto* mi = own (extras, new LevelMeter ([this, b, s] { return ctx.proc.fxSlot (b, s).inPk.load(); })); mi->setSize (6, 22); mi->setTooltip ("Slot input"); sp->addCustom (mi);
            auto* mo = own (extras, new LevelMeter ([this, b, s] { return ctx.proc.fxSlot (b, s).outPk.load(); })); mo->setSize (6, 22); mo->setTooltip ("Slot output"); sp->addCustom (mo);
            U.gr = own (extras, new LevelMeter ([this, b, s] { return ctx.proc.fxSlot (b, s).compressorReduction(); }, true)); U.gr->setSize (14, 22); sp->addCustom (U.gr);
            updateSlot (b, s);
        }
    }
    startTimerHz (6);
}

void MasterPage::updateSlot (int b, int s)
{
    auto& U = slotUi[b][s];
    const int t = ctx.choice (fxId (b, s, "type"));
    if (t == U.shownType) return;
    U.shownType = t;
    for (int k = 0; k < kFxParams; ++k) { const String n = fxParamName (t, k); U.knobs[k]->setVisible (n.isNotEmpty()); U.knobs[k]->setLabel (n); }
    U.mode->setVisible (fxModeCount (t) > 0);
    if (auto* mt = fxModeTitle (t)) U.mode->setTooltip (mt);
    for (int o = 0; o < 2; ++o) { const char* l = fxOptLabel (t, o == 1); U.opt[o]->setVisible (l != nullptr); if (l) { U.opt[o]->setText (l); U.opt[o]->setSize (jmax (40, (int) GlyphArrangement::getStringWidth (FontOptions (10.5f, Font::bold), l) + 18), 22); } }
    U.gr->setVisible (t == FX_Compressor);
    auto* sp = slotP[b * kSlotsPerBus + s];
    sp->stripe = t == 0 ? Colour() : (fxIsDeluge (t) ? Theme::c().warn : Theme::c().accent);
    sp->repaint();
}

void MasterPage::timerCallback()
{
    String sig;
    for (int b = 0; b < kNumChains; ++b) for (int s = 0; s < kSlotsPerBus; ++s) { sig << ctx.choice (fxId (b, s, "type")) << ","; updateSlot (b, s); }
    chainBtn.repaint(); fxBtn.repaint();
    if (sig != typeSig) { typeSig = sig; relayout(); }
}

void MasterPage::relayout()
{
    const int w = bodyWidth(), gap = 8; int y = gap;
    chainBtn.setBounds (gap, y, 130, 24); fxBtn.setBounds (gap + 136, y, 170, 24); y += 32;
    for (auto* p : { &eqP, &satP, &compP, &widthP, &limP, &outP, &visP }) p->setVisible (view == 0);
    for (auto* p : busP) p->setVisible (view == 1);
    for (auto* p : slotP) p->setVisible (view == 1);
    if (view == 0)
    {
        int x = gap, rowH = 0;
        auto put = [&] (Panel& p, int pw)
        {
            pw = jmin (pw, w - 2 * gap);
            if (x + pw > w - gap && x > gap) { x = gap; y += rowH + gap; rowH = 0; }
            const int h = p.layoutFlow (pw); p.setBounds (x, y, pw, h); x += pw + gap; rowH = jmax (rowH, h);
        };
        const int eqW = 560;
        curve->setSize (eqW - 14, 150);
        put (eqP, eqW); put (outP, 214);
        const int rest = w - x - gap;
        put (satP, jmin (rest, 300));
        {   // compressor, width and limiter stacked to the right of the EQ
            const int cx = satP.getX(), cw = w - cx - gap;
            int cy = satP.getBottom() + gap;
            const int ch = compP.layoutFlow (cw); compP.setBounds (cx, cy, cw, ch); cy += ch + gap;
            const int ww = (cw - gap) / 2;
            const int wh = widthP.layoutFlow (ww), lh = limP.layoutFlow (cw - ww - gap);
            widthP.setBounds (cx, cy, ww, jmax (wh, lh)); limP.setBounds (cx + ww + gap, cy, cw - ww - gap, jmax (wh, lh)); cy += jmax (wh, lh) + gap;
            rowH = jmax (rowH, cy - y - gap);
        }
        y += rowH + gap;
        const int vw = w - 2 * gap;
        const int vh = jmax (140, 794 - 32 - y - 2 * gap - Panel::titleH - 12);
        square->setSize (jmin (260, vw / 3), vh); water->setSize (vw - 14 - square->getWidth() - 3, vh);
        const int vph = visP.layoutFlow (vw); visP.setBounds (gap, y, vw, vph); y += vph + gap;
    }
    else
    {
        const int cw = (w - gap * (kNumChains + 1)) / kNumChains;
        int maxY = y;
        for (int b = 0; b < kNumChains; ++b)
        {
            int yy = y; const int x = gap + b * (cw + gap);
            if (auto* tl = dynamic_cast<TextLine*> (busP[b]->flow.getLast())) tl->setSize (cw - 14 - (b == kInsertChain ? 0 : Knob::W + 16), Knob::H);
            const int bh = busP[b]->layoutFlow (cw); busP[b]->setBounds (x, yy, cw, bh); yy += bh + gap;
            for (int s = 0; s < kSlotsPerBus; ++s) { auto* sp = slotP[b * kSlotsPerBus + s]; const int h = sp->layoutFlow (cw); sp->setBounds (x, yy, cw, h); yy += h + gap; }
            maxY = jmax (maxY, yy);
        }
        y = maxY;
    }
    body.setSize (w, y);
}
} // namespace cz
