// Caosmo — conversion of states saved before 0.8
//
// 0.7 had 8 LFOs, 4 VENVs, 4 attractors, 4 trigger generators, a 24-route matrix, FX slots with 5 knobs and a
// separate DELUGE FX rack. 0.8 keeps 4 LFOs, 2 VENVs, 4 attractors and 2 triggers, a 16-route matrix and FX slots
// with 6 knobs, two switches and a MODE menu, and the Deluge effects are slot types (with an INSERT chain that
// takes the place of the rack). This file rewrites an old state tree in place:
//   - the modulators that something uses are kept, packed into the available ones (LFO 6 may become LFO 2);
//   - routes are translated by name, through that renumbering; with more than 16, the weakest are dropped;
//   - every FX slot is converted to the 0.8 type list (the 0.7 reverb, delay and granular become the Deluge ones);
//   - an active DELUGE FX rack becomes up to three INSERT slots, in the rack's own processing order.
#include "Params.h"
#include <map>
#include <set>

namespace cz
{
using namespace juce;

namespace
{
    constexpr int oLfo = 8, oVenv = 4, oAttr = 4, oTrig = 4, oSlots = 24, oFxP = 5, oBuses = 3;

    const char* const kOldLaneDest[LD_Count] = { "Pitch", "Fine", "Cutoff", "Res", "Level", "Pan", "Width", "V.Spread", "Sub1 Lev", "Sub2 Lev", "Drive",
                                                 "Motor 1", "Motor 2", "Motor 3", "Motor 4", "Motor 5", "Motor 6", "Env Att", "Env Dec", "Env Sus", "Env Rel",
                                                 "FX1 Send", "FX2 Send", "FX3 Send", "EQ Morph" };
    StringArray oldDestNames()
    {
        StringArray s; s.add ("None");
        for (int l = 0; l < kNumLanes; ++l) for (int d = 0; d < LD_Count; ++d) s.add ("L" + String (l + 1) + " " + kOldLaneDest[d]);
        for (int i = 0; i < oLfo; ++i) s.add ("LFO" + String (i + 1) + " Rate");
        for (int i = 0; i < oLfo; ++i) s.add ("LFO" + String (i + 1) + " Level");
        for (int i = 0; i < oVenv; ++i) s.add ("VENV" + String (i + 1) + " Time");
        for (int i = 0; i < oVenv; ++i) s.add ("VENV" + String (i + 1) + " Level");
        for (int i = 0; i < oAttr; ++i) s.add ("Attr" + String (i + 1) + " Rate");
        for (int i = 0; i < oAttr; ++i) s.add ("Attr" + String (i + 1) + " Level");
        s.add ("LFO Loop Len"); s.add ("Glide");
        for (auto* n : { "Master Low Gain", "Master Mid Gain", "Master High Gain", "Sat Drive", "Sat Mix", "Comp Thresh", "Master Width", "Output Gain" }) s.add (n);
        static const char* bn[] = { "A", "B", "C" };
        for (int b = 0; b < oBuses; ++b) s.add (String ("FX ") + bn[b] + " Level");
        for (int b = 0; b < oBuses; ++b) for (int sl = 0; sl < 3; ++sl) for (int k = 0; k < oFxP; ++k) s.add (String ("FX ") + bn[b] + String (sl + 1) + " P" + String (k + 1));
        for (int i = 0; i < oTrig; ++i) s.add ("Trig" + String (i + 1) + " Rate");
        for (int i = 0; i < oTrig; ++i) s.add ("Trig" + String (i + 1) + " Prob");
        return s;
    }
    StringArray oldSourceNames()
    {
        StringArray s; s.add ("None");
        for (int i = 0; i < oLfo; ++i) s.add ("LFO " + String (i + 1));
        for (int i = 0; i < oVenv; ++i) s.add ("VENV " + String (i + 1));
        for (int i = 0; i < oAttr; ++i) s.add ("Attractor " + String (i + 1));
        for (int l = 0; l < kNumLanes; ++l) s.add ("Lane " + String (l + 1) + " Env");
        s.addArray (StringArray { "Velocity", "Release Vel", "Keytrack", "Mod Wheel", "Aftertouch", "Pitch Bend", "Expression", "Sustain", "CC",
                                  "MPE Pressure", "MPE Slide", "MPE Bend" });
        for (int i = 0; i < kNumMacros; ++i) s.add ("Macro " + String (i + 1));
        s.add ("Note Random");
        for (int i = 0; i < oTrig; ++i) s.add ("Trig " + String (i + 1));
        return s;
    }

    // PARAM children of the state, by id
    struct Params
    {
        ValueTree& st; std::map<String, ValueTree> byId;
        explicit Params (ValueTree& s) : st (s) { for (auto c : st) if (c.hasType ("PARAM")) byId[c.getProperty ("id").toString()] = c; }
        bool has (const String& id) const { return byId.count (id) > 0; }
        float get (const String& id, float def = 0.f) const { auto it = byId.find (id); return it == byId.end() ? def : (float) (double) it->second.getProperty ("value"); }
        int geti (const String& id, int def = 0) const { return roundToInt (get (id, (float) def)); }
        void set (const String& id, float v)
        {
            auto it = byId.find (id);
            if (it != byId.end()) { it->second.setProperty ("value", v, nullptr); return; }
            ValueTree c ("PARAM"); c.setProperty ("id", id, nullptr); c.setProperty ("value", v, nullptr);
            st.appendChild (c, nullptr); byId[id] = c;
        }
        void remove (const String& id) { auto it = byId.find (id); if (it == byId.end()) return; st.removeChild (it->second, nullptr); byId.erase (it); }
        // copies every "<from>_*" parameter to "<to>_*" (values only for ids that exist in both forms)
        void copyPrefix (const String& from, const String& to)
        {
            std::vector<std::pair<String, float>> v;
            for (auto& kv : byId) if (kv.first.startsWith (from + "_")) v.push_back ({ to + kv.first.substring (from.length()), (float) (double) kv.second.getProperty ("value") });
            for (auto& p : v) set (p.first, p.second);
        }
        void removePrefix (const String& pre)
        {
            std::vector<String> ids; for (auto& kv : byId) if (kv.first.startsWith (pre)) ids.push_back (kv.first);
            for (auto& id : ids) remove (id);
        }
    };

    // keeps the used modules of one kind, packed into n slots; old index -> new index (or -1)
    std::vector<int> packMap (const std::vector<bool>& used, int n)
    {
        std::vector<int> m (used.size(), -1);
        std::vector<bool> taken ((size_t) n, false);
        for (size_t i = 0; i < used.size() && (int) i < n; ++i) if (used[i]) { m[i] = (int) i; taken[i] = true; }   // keep the same number where possible
        for (size_t i = (size_t) n; i < used.size(); ++i)
            if (used[i]) for (int j = 0; j < n; ++j) if (! taken[(size_t) j]) { m[i] = j; taken[(size_t) j] = true; break; }
        return m;
    }

    // 0.7 FX type -> 0.8 FX type
    int newFxType (int t)
    {
        static const int m[13] = { FX_Empty, FX_Reverb, FX_Delay, FX_FreqShift, FX_Grain, FX_Howl, FX_RingMod,
                                   FX_Diffuse, FX_MagNoise, FX_RandComb, FX_NoiseSynth, FX_WaveLoss, FX_Squiz };
        return m[jlimit (0, 12, t)];
    }
}

// Deluge delay RATE menu value whose echo is closest to `ms` (free-running delay, 48 kHz). Measured by CaosmoTest
// "delaytimes": echo time of the Deluge delay for every menu value.
float delugeDelayRateFor (float ms);

bool migrateLegacyState (ValueTree& st)
{
    if ((int) st.getProperty ("schema", 0) >= kStateSchema) return false;
    Params P (st);
    auto amt = [&] (int s) { return P.get ("S" + String (s + 1) + "_amt"); };
    auto src = [&] (int s) { return P.geti ("S" + String (s + 1) + "_src"); };
    auto dst = [&] (int s) { return P.geti ("S" + String (s + 1) + "_dst"); };
    const auto osn = oldSourceNames(), odn = oldDestNames();
    const auto nsn = sourceNames(), ndn = destNames();

    // ---- which modulators are used ----
    std::vector<bool> uL (oLfo, false), uV (oVenv, false), uA (oAttr, false), uT (oTrig, false);
    for (int s = 0; s < oSlots; ++s)
    {
        if (src (s) <= 0 || dst (s) <= 0 || amt (s) == 0.f) continue;
        const String n = osn[src (s)];
        if (n.startsWith ("LFO ")) uL[(size_t) n.getTrailingIntValue() - 1] = true;
        else if (n.startsWith ("VENV ")) uV[(size_t) n.getTrailingIntValue() - 1] = true;
        else if (n.startsWith ("Attractor ")) uA[(size_t) n.getTrailingIntValue() - 1] = true;
        else if (n.startsWith ("Trig ")) uT[(size_t) n.getTrailingIntValue() - 1] = true;
    }
    for (int l = 0; l < kNumLanes; ++l)
        if (P.geti (laneId (l, "emode")) == 3) uV[(size_t) jlimit (0, oVenv - 1, P.geti (laneId (l, "evsrc")))] = true;
    for (int i = 0; i < oTrig; ++i) if (P.geti ("TRIG" + String (i + 1) + "_action") != 0 && P.get ("TRIG" + String (i + 1) + "_on", 1.f) > 0.5f) uT[(size_t) i] = true;
    for (int i = 0; i < oLfo; i += 2)            // a used LFO keeps the LFOs it drives through LINK
    {
        const int span = std::array<int, 4> { 1, 2, 4, 8 }[(size_t) jlimit (0, 3, P.geti ("LFO" + String (i + 1) + "_link"))];
        bool any = false; for (int j = i; j < std::min (oLfo, i + span); ++j) any = any || uL[(size_t) j];
        if (any && span > 1) for (int j = i; j < std::min (oLfo, i + span); ++j) uL[(size_t) j] = true;
    }
    const auto mL = packMap (uL, kNumLfo), mV = packMap (uV, kNumVenv), mA = packMap (uA, kNumAttr), mT = packMap (uT, kNumTrig);

    // ---- move the kept modulators (copy through a temporary prefix so swaps cannot overwrite) ----
    auto moveModules = [&] (const char* pre, const std::vector<int>& m, int nNew)
    {
        for (size_t i = 0; i < m.size(); ++i) if (m[i] >= 0 && m[i] != (int) i) P.copyPrefix (pre + String ((int) i + 1), String ("TMP") + pre + String (m[i] + 1));
        for (size_t i = 0; i < m.size(); ++i) if (m[i] >= 0 && m[i] != (int) i) { P.copyPrefix (String ("TMP") + pre + String (m[i] + 1), pre + String (m[i] + 1)); P.removePrefix (String ("TMP") + pre + String (m[i] + 1) + "_"); }
        for (int i = nNew; i < (int) m.size(); ++i) P.removePrefix (pre + String (i + 1) + "_");
    };
    moveModules ("LFO", mL, kNumLfo); moveModules ("VENV", mV, kNumVenv); moveModules ("ATTR", mA, kNumAttr); moveModules ("TRIG", mT, kNumTrig);
    // LINK only survives where the block of linked LFOs kept its place and fits in 0.8 (LFO 1: up to Quad, LFO 3: Dual)
    for (int i = 0; i < kNumLfo; i += 2)
    {
        const String id = lfoId (i, "link");
        int ln = P.geti (id);
        bool same = true; const int span = std::array<int, 4> { 1, 2, 4, 8 }[(size_t) jlimit (0, 3, ln)];
        for (int j = i; j < std::min (oLfo, i + span); ++j) if (mL[(size_t) j] != j) same = false;
        if (! same) ln = 0;
        P.set (id, (float) std::min (ln, i == 0 ? 2 : 1));
    }
    for (int i = 1; i < kNumLfo; i += 2) { P.remove (lfoId (i, "link")); P.remove (lfoId (i, "linkrel")); }
    // drawn VENV shapes follow their envelopes
    {
        auto vs = st.getChildWithName ("VENVSHAPES");
        if (vs.isValid())
        {
            std::vector<ValueTree> old; for (int i = 0; i < vs.getNumChildren(); ++i) old.push_back (vs.getChild (i).createCopy());
            std::vector<ValueTree> nw ((size_t) kNumVenv);
            for (int i = 0; i < kNumVenv && i < (int) old.size(); ++i) nw[(size_t) i] = old[(size_t) i];
            for (size_t i = 0; i < mV.size() && i < old.size(); ++i) if (mV[i] >= 0) nw[(size_t) mV[i]] = old[i];
            vs.removeAllChildren (nullptr);
            for (auto& c : nw) if (c.isValid()) vs.appendChild (c, nullptr);
        }
    }
    for (int l = 0; l < kNumLanes; ++l)
    {
        const int e = jlimit (0, oVenv - 1, P.geti (laneId (l, "evsrc")));
        P.set (laneId (l, "evsrc"), (float) std::max (0, mV[(size_t) e]));
    }

    // ---- FX slots: types and knobs ----
    // param index map per old slot (old knob k -> new knob), used for the FX routes below
    int kmap[oBuses][3][oFxP];
    for (int b = 0; b < oBuses; ++b)
        for (int s = 0; s < 3; ++s)
        {
            const String pre = fxId (b, s, "");
            float op[oFxP]; for (int k = 0; k < oFxP; ++k) op[k] = P.get (pre + "p" + String (k + 1), k == 4 ? 0.8f : 0.5f);
            const int ot = P.geti (pre + "type", b == 0 && s == 0 ? 1 : (b == 1 && s == 0 ? 2 : 0));
            const bool oopt = P.get (pre + "opt") > 0.5f;
            const int nt = newFxType (ot);
            float np[kFxParams]; for (int k = 0; k < kFxParams; ++k) np[k] = fxParamDefault (nt, k);
            for (int k = 0; k < oFxP; ++k) kmap[b][s][k] = -1;
            int mode = 0; bool opt = false, opt2 = false;
            switch (ot)
            {
                case 1:   // 0.7 FDN reverb -> Deluge reverb (Mutable)
                    np[0] = op[0]; np[1] = op[1]; np[2] = 1.f; np[3] = 0.f; np[4] = 1.f - 0.5f * op[1]; np[5] = op[4];
                    kmap[b][s][0] = 0; kmap[b][s][1] = 1; kmap[b][s][4] = 5; mode = 1; break;
                case 2:   // 0.7 delay -> Deluge delay, free running
                    np[0] = delugeDelayRateFor (std::pow (2000.f, op[0])) / 50.f; np[1] = jlimit (0.f, 1.f, op[1] * 0.98f);
                    np[5] = op[4]; opt = oopt; opt2 = op[3] > 0.35f;
                    kmap[b][s][1] = 1; kmap[b][s][4] = 5; break;
                case 4:   // 0.7 granular -> Deluge grain
                    np[0] = jlimit (0.f, 1.f, 0.85f - 0.6f * op[0]); np[1] = 1.f; np[2] = op[1]; np[3] = jlimit (0.f, 1.f, std::abs (op[3] - 0.5f) * 2.f + 0.3f * op[2]);
                    np[5] = op[4]; kmap[b][s][1] = 2; kmap[b][s][4] = 5; break;
                default:  // Caosmo's own effects keep their knobs
                    for (int k = 0; k < oFxP; ++k) { np[k] = op[k]; kmap[b][s][k] = k; }
                    opt = oopt; break;
            }
            P.set (pre + "type", (float) nt);
            for (int k = 0; k < kFxParams; ++k) P.set (pre + "p" + String (k + 1), np[k]);
            P.set (pre + "opt", opt ? 1.f : 0.f); P.set (pre + "opt2", opt2 ? 1.f : 0.f); P.set (pre + "mode", (float) mode);
        }

    // ---- DELUGE FX rack -> INSERT chain ----
    for (int s = 0; s < kSlotsPerBus; ++s) P.set (fxId (kInsertChain, s, "type"), 0.f);
    if (P.get ("dl_on") > 0.5f)
    {
        struct Fx { int type; float p[kFxParams]; int mode = 0; bool opt = false, opt2 = false; };
        std::vector<Fx> list;
        auto D = [&] (const char* id, float def = 0.f) { return P.get (String ("dl_") + id, def); };
        auto add = [&] (int t) { Fx f; f.type = t; for (int k = 0; k < kFxParams; ++k) f.p[k] = fxParamDefault (t, k); list.push_back (f); return &list.back(); };
        if (D ("stutter") > 0.5f) { auto* f = add (FX_Stutter); f->p[0] = D ("sturate", 25) / 50.f; f->opt = true; f->opt2 = D ("sturev") > 0.5f;
                                    f->mode = (D ("stuquant", 1) > 0.5f ? 0 : 1) + (D ("stupp") > 0.5f ? 2 : 0); }
        const int mt = roundToInt (D ("modtype"));
        if (mt > 0 && (D ("moddepth", 25) > 0 || mt == 7))
        {
            static const int tm[8] = { 0, FX_Flanger, FX_Chorus, FX_Phaser, FX_StereoChorus, FX_Warble, FX_Dimension, FX_Grain };
            auto* f = add (tm[jlimit (0, 7, mt)]);
            const float r = D ("modrate", 25) / 50.f, dp = D ("moddepth", 25) / 50.f, fb = D ("modfb") / 50.f, of = D ("modoff", 25) / 50.f;
            if (f->type == FX_Grain) { f->p[0] = r; f->p[1] = dp; f->p[2] = of; f->p[3] = fb; }
            else { f->p[0] = r; f->p[1] = dp; f->p[2] = fb; f->p[3] = of; }
        }
        if (D ("bass") != 0 || D ("treble") != 0)
        { auto* f = add (FX_BassTreble); f->p[0] = (D ("bass") + 25) / 50.f; f->p[1] = (D ("treble") + 25) / 50.f; f->p[2] = D ("bassf", 25) / 50.f; f->p[3] = D ("treblef", 25) / 50.f; }
        if (D ("dlyamt") > 0)
        {
            auto* f = add (FX_Delay); f->p[0] = D ("dlyrate", 25) / 50.f; f->p[1] = D ("dlyamt") / 50.f; f->p[5] = 1.f;
            const int sl = roundToInt (D ("dlysync", 6)), ty = roundToInt (D ("dlysynctype"));
            static const int even[10] = { 0, 1, 2, 3, 4, 7, 10, 13, 14, 14 };
            int m = even[jlimit (0, 9, sl)];
            if (ty == 1 && (sl == 4 || sl == 5 || sl == 6)) m += 1; else if (ty == 2 && (sl == 4 || sl == 5 || sl == 6)) m += 2;
            f->mode = m; f->opt = D ("dlypp", 1) > 0.5f; f->opt2 = D ("dlyanalog") > 0.5f;
        }
        if (D ("srr") > 0 || D ("crush") > 0) { auto* f = add (FX_LoFi); f->p[0] = D ("srr") / 50.f; f->p[1] = D ("crush") / 50.f; }
        if (D ("sat") > 0) { auto* f = add (FX_Saturation); f->p[0] = D ("sat") / 15.f; f->p[5] = 1.f; }
        if (D ("rvbamt") > 0)
        {
            auto* f = add (FX_Reverb); f->mode = jlimit (0, 2, roundToInt (D ("rvbmodel")));
            f->p[0] = D ("rvbroom", 25) / 50.f; f->p[1] = D ("rvbdamp", 25) / 50.f; f->p[2] = D ("rvbwidth", 50) / 50.f;
            f->p[3] = D ("rvbhpf") / 50.f; f->p[4] = D ("rvblpf", 50) / 50.f; f->p[5] = jlimit (0.f, 1.f, D ("rvbamt") / 50.f);
        }
        if (D ("cmpthr") > 0)
        {
            auto* f = add (FX_Compressor);
            f->p[0] = D ("cmpthr") / 50.f; f->p[1] = D ("cmpratio", 25) / 50.f; f->p[2] = D ("cmpatt", 25) / 50.f; f->p[3] = D ("cmprel", 25) / 50.f;
            f->p[4] = D ("cmpsc") / 50.f; f->p[5] = D ("cmpblend", 50) / 50.f;
        }
        for (int s = 0; s < kSlotsPerBus && s < (int) list.size(); ++s)
        {
            const auto& f = list[(size_t) s]; const String pre = fxId (kInsertChain, s, "");
            P.set (pre + "type", (float) f.type); P.set (pre + "on", 1.f);
            for (int k = 0; k < kFxParams; ++k) P.set (pre + "p" + String (k + 1), jlimit (0.f, 1.f, f.p[k]));
            P.set (pre + "opt", f.opt ? 1.f : 0.f); P.set (pre + "opt2", f.opt2 ? 1.f : 0.f); P.set (pre + "mode", (float) f.mode);
        }
    }
    P.removePrefix ("dl_");

    // ---- routes ----
    auto tr = [] (const String& name, const String& pre, const std::vector<int>& m) -> String
    {   // "LFO 6" / "LFO6 Rate" -> the renumbered module, "" if it was dropped, unchanged if it names no module
        if (! name.startsWith (pre)) return name;
        String rest = name.substring (pre.length());
        const bool sp = rest.startsWithChar (' ');
        if (sp) rest = rest.substring (1);
        int nd = 0; while (nd < rest.length() && CharacterFunctions::isDigit (rest[nd])) ++nd;
        if (nd == 0) return name;
        const int i = rest.substring (0, nd).getIntValue() - 1;
        if (! isPositiveAndBelow (i, (int) m.size())) return name;
        if (m[(size_t) i] < 0) return {};
        return pre + (sp ? " " : "") + String (m[(size_t) i] + 1) + rest.substring (nd);
    };
    auto mapSrc = [&] (int s) -> int
    {
        String n = osn[s];
        for (auto pr : { std::make_pair ("LFO", &mL), std::make_pair ("VENV", &mV), std::make_pair ("Attractor", &mA), std::make_pair ("Trig", &mT) })
            if (n.startsWith (String (pr.first) + " ")) n = tr (n, pr.first, *pr.second);
        return n.isEmpty() ? -1 : nsn.indexOf (n);
    };
    auto mapDst = [&] (int d) -> int
    {
        String n = odn[d];
        if (n.startsWith ("FX ") && n.contains (" P"))
        {   // FX knob: follows the knob through the type conversion
            const int b = n[3] - 'A', sl = n[4] - '1', k = n.getTrailingIntValue() - 1;
            if (! isPositiveAndBelow (b, oBuses) || ! isPositiveAndBelow (sl, 3) || ! isPositiveAndBelow (k, oFxP) || kmap[b][sl][k] < 0) return -1;
            return fxDest (b, sl, kmap[b][sl][k]);
        }
        for (auto pr : { std::make_pair ("LFO", &mL), std::make_pair ("VENV", &mV), std::make_pair ("Attr", &mA), std::make_pair ("Trig", &mT) })
            if (n.startsWith (pr.first)) n = tr (n, pr.first, *pr.second);
        return n.isEmpty() ? -1 : ndn.indexOf (n);
    };
    struct Route { int s, d; float a; std::map<String, float> extra; };
    std::vector<Route> routes;
    static const char* keys[] = { "pol", "curve", "lag", "fin", "fout", "jit", "quant", "cc" };
    for (int s = 0; s < oSlots; ++s)
    {
        if (src (s) <= 0 || dst (s) <= 0 || amt (s) == 0.f || src (s) >= osn.size() || dst (s) >= odn.size()) continue;
        const int ns = mapSrc (src (s)), nd = mapDst (dst (s));
        if (ns <= 0 || nd <= 0) continue;
        Route r { ns, nd, amt (s), {} };
        for (auto* k : keys) { const String id = "S" + String (s + 1) + "_" + k; if (P.has (id)) r.extra[k] = P.get (id); }
        routes.push_back (r);
    }
    if ((int) routes.size() > kNumSlots)
    {   // keep the strongest routes, in their original order
        std::vector<size_t> idx (routes.size()); for (size_t i = 0; i < idx.size(); ++i) idx[i] = i;
        std::stable_sort (idx.begin(), idx.end(), [&] (size_t a, size_t b) { return std::abs (routes[a].a) > std::abs (routes[b].a); });
        std::set<size_t> keep (idx.begin(), idx.begin() + kNumSlots);
        std::vector<Route> k; for (size_t i = 0; i < routes.size(); ++i) if (keep.count (i)) k.push_back (routes[i]);
        routes = k;
    }
    for (int s = 0; s < oSlots; ++s) P.removePrefix ("S" + String (s + 1) + "_");
    for (int s = 0; s < (int) routes.size(); ++s)
    {
        const auto& r = routes[(size_t) s]; const String pre = "S" + String (s + 1) + "_";
        P.set (pre + "src", (float) r.s); P.set (pre + "dst", (float) r.d); P.set (pre + "amt", r.a);
        for (auto& kv : r.extra) P.set (pre + kv.first, kv.second);
    }
    st.setProperty ("schema", kStateSchema, nullptr);
    return true;
}
} // namespace cz
