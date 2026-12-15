// Offline test harness: renders every engine, checks level / NaN / pitch, sweeps parameters, times CPU.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PresetManager.h"
#include "../Source/PluginEditor.h"
#include "../Source/DelugeFX.h"
#include <chrono>

using namespace juce;
using namespace cz;

static void setP (CaosmoProcessor& p, const String& id, float v)
{
    auto* par = p.apvts.getParameter (id);
    if (! par) { std::printf ("!! missing param %s\n", id.toRawUTF8()); return; }
    par->setValueNotifyingHost (par->convertTo0to1 (v));
}

struct RenderResult { float rms = 0, peak = 0, pitch = 0, clarity = 0, dc = 0; int nans = 0; };

static float yin (const std::vector<float>& x, int start, int len, float sr, float& clarity)
{
    const int maxLag = (int) (sr / 30.f), minLag = (int) (sr / 3000.f);
    std::vector<float> d ((size_t) maxLag + 1, 0.f);
    for (int t = 1; t <= maxLag; ++t) { double s = 0; for (int i = 0; i < len; ++i) { float a = x[(size_t) (start + i)] - x[(size_t) (start + i + t)]; s += a * a; } d[(size_t) t] = (float) s; }
    double run = 0; std::vector<float> cm ((size_t) maxLag + 1, 1.f);
    for (int t = 1; t <= maxLag; ++t) { run += d[(size_t) t]; cm[(size_t) t] = run > 0 ? (float) (d[(size_t) t] * t / run) : 1.f; }
    int best = -1;
    for (int t = minLag; t < maxLag; ++t) if (cm[(size_t) t] < 0.2f) { while (t + 1 < maxLag && cm[(size_t) t + 1] < cm[(size_t) t]) ++t; best = t; break; }
    if (best < 0) { clarity = 0; return 0; }
    clarity = 1.f - cm[(size_t) best];
    float a = cm[(size_t) best - 1], b = cm[(size_t) best], c = cm[(size_t) best + 1];
    float shift = (a - c) / (2.f * (a - 2 * b + c) + 1e-9f);
    return sr / ((float) best + shift);
}

static RenderResult render (CaosmoProcessor& p, std::vector<int> notes, float holdS, float relS, std::vector<float>* outL = nullptr, std::vector<float>* outR = nullptr)
{
    const int bs = 256; const float sr = 48000.f;
    const int total = (int) ((holdS + relS) * sr), offAt = (int) (holdS * sr);
    AudioBuffer<float> buf (2, bs); MidiBuffer mb;
    std::vector<float> L, R;
    for (int pos = 0; pos < total; pos += bs)
    {
        mb.clear();
        if (pos == 0) for (int n : notes) mb.addEvent (MidiMessage::noteOn (1, n, (uint8) 110), 0);
        if (pos <= offAt && offAt < pos + bs) for (int n : notes) mb.addEvent (MidiMessage::noteOff (1, n), offAt - pos);
        p.processBlock (buf, mb);
        for (int i = 0; i < bs; ++i) { L.push_back (buf.getSample (0, i)); R.push_back (buf.getSample (1, i)); }
    }
    RenderResult r; double s = 0, dc = 0; int a = (int) (0.3f * sr), b = std::min (offAt, (int) L.size());
    for (size_t i = 0; i < L.size(); ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) ++r.nans; r.peak = std::max (r.peak, std::max (std::fabs (L[i]), std::fabs (R[i]))); }
    for (int i = a; i < b; ++i) { s += 0.5 * (L[(size_t) i] * L[(size_t) i] + R[(size_t) i] * R[(size_t) i]); dc += 0.5 * (L[(size_t) i] + R[(size_t) i]); }
    r.rms = (float) std::sqrt (s / std::max (1, b - a)); r.dc = (float) (dc / std::max (1, b - a));
    std::vector<float> mono (L.size()); for (size_t i = 0; i < L.size(); ++i) mono[i] = 0.5f * (L[i] + R[i]);
    if (b - a > 6000) r.pitch = yin (mono, a + 2000, 2400, sr, r.clarity);
    if (outL) *outL = L; if (outR) *outR = R;
    return r;
}

static std::unique_ptr<CaosmoProcessor> fresh()
{
    auto p = std::make_unique<CaosmoProcessor>();
    p->setPlayConfigDetails (0, 2, 48000.0, 256);
    p->prepareToPlay (48000.0, 256);
    return p;
}

static void writeWav (const File& f, const std::vector<float>& L, const std::vector<float>& R)
{
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), 48000.0, 2, 24, {}, 0));
    if (! w) return;
    AudioBuffer<float> b (2, (int) L.size());
    for (size_t i = 0; i < L.size(); ++i) { b.setSample (0, (int) i, L[i]); b.setSample (1, (int) i, R[i]); }
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

//==============================================================================
// Measurements for Engine HQ, the lane Drive oversampler and the engine level trims (0.6)
static std::unique_ptr<CaosmoProcessor> freshAt (double rate, bool hq = true)
{
    auto p = std::make_unique<CaosmoProcessor>();
    p->setPlayConfigDetails (0, 2, rate, 256);
    setP (*p, "hq", hq ? 1.f : 0.f);
    p->prepareToPlay (rate, 256);
    return p;
}

static std::vector<float> renderMono (CaosmoProcessor& p, double rate, std::vector<int> notes, float holdS)
{
    const int bs = 256, total = (int) (holdS * rate);
    AudioBuffer<float> buf (2, bs); MidiBuffer mb; std::vector<float> mono; mono.reserve ((size_t) total);
    for (int pos = 0; pos < total; pos += bs)
    {
        mb.clear(); if (pos == 0) for (int n : notes) mb.addEvent (MidiMessage::noteOn (1, n, (uint8) 110), 0);
        p.processBlock (buf, mb);
        for (int i = 0; i < bs; ++i) mono.push_back (0.5f * (buf.getSample (0, i) + buf.getSample (1, i)));
    }
    return mono;
}

// Welch power spectrum (Hann, 50 % overlap) with ~5.9 Hz bins at any rate
static std::vector<double> powerSpectrum (const std::vector<float>& x, double rate, int skip)
{
    int order = 13; while ((double) (1 << order) / rate < 8192.0 / 48000.0) ++order;
    const int N = 1 << order; dsp::FFT fft (order);
    std::vector<float> w ((size_t) N), buf ((size_t) 2 * N); std::vector<double> acc ((size_t) N / 2 + 1, 0.0);
    for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N);
    int frames = 0;
    for (int st = skip; st + N <= (int) x.size(); st += N / 2, ++frames)
    {
        std::fill (buf.begin(), buf.end(), 0.f);
        for (int i = 0; i < N; ++i) buf[(size_t) i] = x[(size_t) (st + i)] * w[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (buf.data());
        for (int k = 0; k <= N / 2; ++k) acc[(size_t) k] += (double) buf[(size_t) k] * buf[(size_t) k];
    }
    for (auto& a : acc) a /= std::max (1, frames);
    return acc;
}

static double bandPowerDb (const std::vector<double>& P, double rate, double lo, double hi)
{
    const double N = (double) (P.size() - 1) * 2.0; double sum = 0;
    for (size_t k = 0; k < P.size(); ++k) { const double f = (double) k * rate / N; if (f >= lo && f < hi) sum += P[k]; }
    return 10.0 * std::log10 (sum + 1e-30);
}

static double rmsDb (const std::vector<float>& x, int skip)
{
    double sum = 0; for (size_t i = (size_t) skip; i < x.size(); ++i) sum += (double) x[i] * x[i];
    return 10.0 * std::log10 (sum / (double) std::max<size_t> (1, x.size() - (size_t) skip) + 1e-30);
}

// Spectral shape of one engine (third-octave bands 1-20 kHz relative to the total) and its level
struct Shape { double band[13] {}; double level = 0; };   // third octaves 1-20 kHz
static Shape engineShape (int engine, int note, double rate, bool hq)
{
    auto p = freshAt (rate, hq);
    setP (*p, laneId (0, "engine"), (float) engine); setP (*p, laneId (1, "engine"), 0.f); setP (*p, laneId (2, "engine"), 0.f);
    auto x = renderMono (*p, rate, { note }, 8.f);
    const int skip = (int) (0.5 * rate);
    auto P = powerSpectrum (x, rate, skip);
    Shape sh; sh.level = rmsDb (x, skip);
    const double tot = bandPowerDb (P, rate, 20, 20000);
    double f = 1000.0;
    for (int b = 0; b < 13; ++b, f *= std::pow (2.0, 1.0 / 3.0)) sh.band[b] = bandPowerDb (P, rate, f, f * std::pow (2.0, 1.0 / 3.0)) - tot;
    return sh;
}
static double shapeDistance (const Shape& a, const Shape& b)
{   // bands below -90 dB (float noise, inaudible) count as -90
    double d = 0; for (int i = 0; i < 13; ++i) d += std::fabs (std::max (a.band[i], -90.0) - std::max (b.band[i], -90.0)); return d / 13.0;
}

int generatePresets (const File& src, const File& out);
int auditionPresets (const File& src, const File& outDir, const String& filter, double holdS);

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const String mode = argc > 1 ? argv[1] : "basic";
    const auto& specs = engineSpecs();
    File outDir = File::getCurrentWorkingDirectory().getChildFile ("test_out"); outDir.createDirectory();

    if (mode == "basic" || mode == "wav")
    {
        std::printf ("%-18s %6s %6s %6s %8s %6s %s\n", "engine", "rms", "peak", "dc", "pitch", "clar", "nans");
        for (int e = 1; e <= kNumEngines; ++e)
            for (int note : { 45, 57, 69 })
            {
                auto p = fresh(); setP (*p, laneId (0, "engine"), (float) e);
                std::vector<float> L, R;
                auto r = render (*p, { note }, 1.6f, 0.8f, &L, &R);
                const float expect = 440.f * std::exp2 ((note - 69) / 12.f);
                std::printf ("%-18s n%-3d %6.3f %6.3f %6.3f %8.1f %6.2f %d  (expect %.1f)\n", specs[(size_t) e].name, note, r.rms, r.peak, r.dc, r.pitch, r.clarity, r.nans, expect);
                if (mode == "wav" && note == 57) writeWav (outDir.getChildFile (String (e).paddedLeft ('0', 2) + "_" + specs[(size_t) e].key + ".wav"), L, R);
            }
    }
    if (mode == "v05")
    {   // every choice of the v0.5 engines, a few notes each
        struct Case { int e; const char* key; int n; };
        for (auto cs : { Case { 3, "", 0 }, Case { 5, "clock", 4 }, Case { 13, "adist", 7 }, Case { 13, "interp", 2 }, Case { 14, "map", 10 }, Case { 14, "interp", 3 },
                         Case { 15, "model", 6 }, Case { 15, "out", 4 }, Case { 16, "type", 8 }, Case { 16, "clock", 3 }, Case { 17, "body", 4 } })
        {
            if (cs.n == 0) continue;
            for (int v = 0; v < cs.n; ++v)
                for (int note : { 36, 57, 84 })
                {
                    auto p = fresh(); setP (*p, laneId (0, "engine"), (float) cs.e);
                    setP (*p, engId (0, cs.e, cs.key), (float) v);
                    auto r = render (*p, { note }, 1.4f, 0.4f);
                    const float expect = 440.f * std::exp2 ((note - 69) / 12.f);
                    std::printf ("%-12s %-6s=%d n%-3d rms %6.3f peak %6.3f dc %6.3f pitch %8.1f clar %4.2f nans %d (expect %.1f)\n", specs[(size_t) cs.e].name, cs.key, v, note,
                                 r.rms, r.peak, r.dc, r.pitch, r.clarity, r.nans, expect);
                }
        }
    }
    if (mode == "v05fx")
    {   // every slot type on bus A: level and NaNs at three settings of its first knob
        for (int t = 0; t < kNumFxTypes; ++t)
            for (float a : { 0.f, 0.5f, 1.f })
            {
                auto p = fresh(); setP (*p, laneId (0, "engine"), 8.f); setP (*p, laneId (0, "fx1"), 0.f);
                setP (*p, fxId (0, 0, "type"), (float) t);
                for (int k = 0; k < kFxParams; ++k) setP (*p, fxId (0, 0, ("p" + String (k + 1)).toRawUTF8()), k == 0 ? a : fxParamDefault (t, k));
                auto r = render (*p, { 57 }, 1.5f, 0.3f);
                std::printf ("fx %-13s p1=%.1f rms %6.3f peak %6.3f nans %d   (dry+return; Empty = dry only)\n", kFxTypeNames[t], a, r.rms, r.peak, r.nans);
            }
    }
    if (mode == "spgain")
    {
        for (int t = 7; t <= 10; ++t)
        {
            FxSpectral sp; sp.prepare (48000.f);
            float p[5] = { 0.f, 0.f, 0.625f, 0.625f, 0.5f }; if (t == 9) { p[0] = 1.f; p[2] = 0.f; } if (t == 10) { p[0] = 0.f; }
            std::vector<float> L (48000), R (48000);
            for (int i = 0; i < 48000; ++i) L[(size_t) i] = R[(size_t) i] = 0.5f * std::sin (k2Pi * 440.f * i / 48000.f);
            for (int pos = 0; pos < 48000; pos += 64) sp.process (L.data() + pos, R.data() + pos, 64, p, t, false);
            float pk = 0; for (int i = 24000; i < 48000; ++i) pk = std::max (pk, std::fabs (L[(size_t) i]));
            std::printf ("spectral type %d gain %.3f\n", t, pk / 0.5f);
        }
    }
    if (mode == "v05mod")
    {   // triggers, new LFO waves and distributions, new attractor types: values stay in range and Loop Lock repeats
        auto p = fresh(); setP (*p, laneId (0, "engine"), 12.f);
        for (int i = 0; i < kNumTrig; ++i) { setP (*p, trigId (i, "mode"), (float) i); setP (*p, trigId (i, "rate"), 8.f); setP (*p, trigId (i, "shape"), (float) (i % 4)); }
        setP (*p, trigId (0, "action"), 1.f); setP (*p, trigId (1, "action"), 3.f); setP (*p, fxId (kInsertChain, 0, "type"), (float) FX_Stutter);
        for (int i = 0; i < 4; ++i) { setP (*p, lfoId (i, "wave"), 8.f + i); setP (*p, lfoId (i, "rate"), 6.f); setP (*p, lfoId (i, "dist"), (float) (i * 3)); }
        for (int i = 0; i < kNumAttr; ++i) { setP (*p, attrId (i, "type"), (float) (5 + i)); setP (*p, attrId (i, "rate"), 3.f); }
        setP (*p, slotId (0, "src"), (float) S_Trig1); setP (*p, slotId (0, "dst"), (float) (kDestLaneBase + LD_Cut)); setP (*p, slotId (0, "amt"), -0.4f);
        setP (*p, slotId (1, "src"), (float) S_Lfo1 + 2); setP (*p, slotId (1, "dst"), (float) (kDestLaneBase + LD_M2)); setP (*p, slotId (1, "amt"), 0.3f);
        setP (*p, slotId (2, "src"), (float) S_Attr1 + 1); setP (*p, slotId (2, "dst"), (float) kDestTrigRate); setP (*p, slotId (2, "amt"), 0.3f);
        auto r = render (*p, { 48, 55, 60 }, 4.f, 1.f);
        std::printf ("mod run: rms %.3f peak %.3f nans %d\n", r.rms, r.peak, r.nans);
        float mn[S_Count], mx[S_Count]; for (int s = 0; s < S_Count; ++s) { mn[s] = 1e9f; mx[s] = -1e9f; }
        AudioBuffer<float> buf (2, 256); MidiBuffer mb; mb.addEvent (MidiMessage::noteOn (1, 60, (uint8) 100), 0);
        for (int b = 0; b < 600; ++b) { p->processBlock (buf, mb); mb.clear(); for (int s = 1; s < S_Count; ++s) { const float v = p->ui.srcLive[s].load(); mn[s] = std::min (mn[s], v); mx[s] = std::max (mx[s], v); } }
        const auto sn = sourceNames();
        for (int s = 1; s < S_Count; ++s) if (s < S_Env1 || s >= S_Trig1) std::printf ("  %-12s %7.3f .. %7.3f\n", sn[s].toRawUTF8(), mn[s], mx[s]);
        // distribution histograms
        DistTable dt = DistTable::fromCurve (KeyCurve::fromString ("0,-1;0.25,0.2;0.5,1;0.75,0.2;1,-1"));
        for (int d = 0; d < kNumDists; ++d)
        {
            int h[10] = {}; Rng rg; rg.seed (5u + (uint32_t) d);
            for (int i = 0; i < 20000; ++i) { const float v = distSample (d, rg.next(), rg.next(), &dt); h[std::min (9, (int) (v * 10.f))]++; }
            std::printf ("  dist %-12s", kDistNames[d]); for (int i : h) std::printf (" %4d", i / 20); std::printf ("\n");
        }
        // Loop Lock repeat check for stateful waves
        for (int w = 8; w < 12; ++w)
        {
            LfoState st; st.reset (0.f, 99u); std::vector<float> a, b;
            for (int i = 0; i < 40; ++i) { st.total = i * 0.5; a.push_back (st.statefulValue (w, 0.5f, 0, nullptr)); }
            for (int i = 0; i < 40; ++i) { st.total = i * 0.5; b.push_back (st.statefulValue (w, 0.5f, 0, nullptr)); }
            float diff = 0; for (int i = 0; i < 40; ++i) diff = std::max (diff, std::fabs (a[(size_t) i] - b[(size_t) i]));
            float mnv = 9, mxv = -9; for (float v : a) { mnv = std::min (mnv, v); mxv = std::max (mxv, v); }
            std::printf ("  wave %d replay diff %.6f range %.2f..%.2f\n", w, diff, mnv, mxv);
        }
    }
    if (mode == "sweep")
    {
        const int only = argc > 2 ? String (argv[2]).getIntValue() : 0;
        for (int e = 1; e <= kNumEngines; ++e)
        {
            if (only && e != only) continue;
            const auto& sp = specs[(size_t) e];
            for (auto& pp : sp.p)
                for (float t : { 0.f, 0.25f, 0.5f, 0.75f, 1.f })
                {
                    auto p = fresh(); setP (*p, laneId (0, "engine"), (float) e);
                    auto* par = p->apvts.getParameter (engId (0, e, pp.key));
                    par->setValueNotifyingHost (t);
                    auto r = render (*p, { 57 }, 1.2f, 0.2f);
                    const bool bad = r.nans > 0 || r.rms < 0.01f || r.peak > 3.f;
                    std::printf ("%s %-16s %-12s %8.4f rms %6.3f peak %6.3f pitch %7.1f clar %4.2f %s\n", bad ? "!!" : "  ", sp.name, pp.name,
                                 par->convertFrom0to1 (t), r.rms, r.peak, r.pitch, r.clarity, r.nans ? "NAN" : "");
                }
            for (size_t ci = 0; ci < sp.c.size(); ++ci)
                for (size_t o = 0; o < sp.c[ci].opts.size(); ++o)
                {
                    auto p = fresh(); setP (*p, laneId (0, "engine"), (float) e);
                    setP (*p, engId (0, e, sp.c[ci].key), (float) o);
                    auto r = render (*p, { 57 }, 1.2f, 0.2f);
                    const bool bad = r.nans > 0 || r.rms < 0.01f || r.peak > 3.f;
                    std::printf ("%s %-16s %-12s %-12s rms %6.3f peak %6.3f pitch %7.1f\n", bad ? "!!" : "  ", sp.name, sp.c[ci].name, sp.c[ci].opts[o], r.rms, r.peak, r.pitch);
                }
        }
    }
    if (mode == "bands")
    {   // per-band detail of one engine: CaosmoTest bands <engine> <note> <rateA> <rateB> [hq]
        const int e = String (argv[2]).getIntValue(), note = String (argv[3]).getIntValue();
        const double ra = String (argv[4]).getDoubleValue(), rb = String (argv[5]).getDoubleValue();
        const bool hq = argc < 7 || String (argv[6]).getIntValue() != 0;
        auto a = engineShape (e, note, ra, hq), b = engineShape (e, note, rb, hq);
        double f = 1000.0;
        for (int i = 0; i < 13; ++i, f *= std::pow (2.0, 1.0 / 3.0)) std::printf ("%7.0f Hz %7.1f %7.1f  %+5.1f\n", f, a.band[i], b.band[i], a.band[i] - b.band[i]);
        std::printf ("level %.1f / %.1f dB\n", a.level, b.level);
    }
    if (mode == "legacy")
    {   // a session saved before 0.6 (no "levelCal") keeps the old engine levels; a new one gets the trims
        auto level = [] (CaosmoProcessor& p)
        { auto x = renderMono (p, 48000.0, { 57 }, 2.f); return rmsDb (x, 24000); };
        auto a = freshAt (48000.0); setP (*a, laneId (0, "engine"), 12.f);   // Circle Map: -6 dB trim
        MemoryBlock mb; a->getStateInformation (mb);
        auto xml = AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        xml->removeAttribute ("levelCal");
        MemoryBlock old; AudioProcessor::copyXmlToBinary (*xml, old);
        auto b = freshAt (48000.0); b->setStateInformation (old.getData(), (int) old.getSize());
        auto c = freshAt (48000.0); c->setStateInformation (mb.getData(), (int) mb.getSize());
        const double la = level (*b), lc = level (*c);
        MemoryBlock again; b->getStateInformation (again);
        auto x2 = AudioProcessor::getXmlFromBinary (again.getData(), (int) again.getSize());
        const bool ok = std::fabs ((la - lc) - 6.0) < 0.5 && ! x2->hasAttribute ("levelCal");
        std::printf ("%s old session %.1f dB, new session %.1f dB (expect +6), re-saved old session stays legacy: %s, latency %d samples\n",
                     ok ? "  " : "!!", la, lc, x2->hasAttribute ("levelCal") ? "no" : "yes", c->getLatencySamples());
        return ok ? 0 : 1;
    }
    if (mode == "levels")
    {   // level of every engine at its defaults, one note at 220 Hz: the data behind engineTrim()
        int bad = 0;
        std::printf ("%-18s %8s %8s\n", "engine", "raw dB", "trimmed");
        for (int e = 1; e <= kNumEngines; ++e)
        {
            // loudest 400 ms window, so the percussive Membrane counts like the sustained engines
            auto p = freshAt (48000.0);
            setP (*p, laneId (0, "engine"), (float) e); setP (*p, laneId (1, "engine"), 0.f); setP (*p, laneId (2, "engine"), 0.f);
            auto x = renderMono (*p, 48000.0, { 57 }, 4.f);
            double lv = -200.0;
            for (size_t st = 0; st + 19200 <= x.size(); st += 4800)
            { double sum = 0; for (size_t i = st; i < st + 19200; ++i) sum += (double) x[i] * x[i]; lv = std::max (lv, 10.0 * std::log10 (sum / 19200.0 + 1e-30)); }
            const double untrimmed = lv - 20.0 * std::log10 (engineTrim (e));   // the processor applies the trim
            const bool b = std::fabs (lv + 15.0) > 1.5;     // target -15 dB (engineTrim)
            bad += b ? 1 : 0;
            std::printf ("%s %-16s %7.1f %8.1f\n", b ? "!!" : "  ", specs[(size_t) e].name, untrimmed, lv);
        }
        std::printf ("%d engines outside -15 +-1.5 dB\n", bad);
        return bad > 0 ? 1 : 0;
    }
    if (mode == "srcheck")
    {   // Engine HQ: an engine should sound the same at 44.1, 48 and 96 kHz (mean third-octave difference, dB)
        int bad = 0;
        std::printf ("%-18s %9s %9s %9s %9s\n", "engine", "44>96 A3", "48>96", "44>96 A5", "HQ off");
        for (int e = 1; e <= kNumEngines; ++e)
        {
            double d[4] {};
            for (int note : { 57, 81 })
            {
                const auto r96 = engineShape (e, note, 96000.0, true);
                d[note == 57 ? 0 : 2] = std::max (d[note == 57 ? 0 : 2], shapeDistance (engineShape (e, note, 44100.0, true), r96));
                d[1] = std::max (d[1], shapeDistance (engineShape (e, note, 48000.0, true), r96));
                if (note == 81) d[3] = shapeDistance (engineShape (e, note, 48000.0, false), engineShape (e, note, 96000.0, false));
            }
            const double worst = std::max ({ d[0], d[1], d[2] });
            const bool b = worst > 2.0;
            bad += b ? 1 : 0;
            std::printf ("%s %-16s %8.1f %9.1f %9.1f %9.1f\n", b ? "!!" : "  ", specs[(size_t) e].name, d[0], d[1], d[2], d[3]);
            std::fflush (stdout);
        }
        std::printf ("%d engines over 2 dB\n", bad);
        return bad > 0 ? 1 : 0;
    }
    if (mode == "drivealias")
    {   // near-sine (locked Kuramoto) at 1760 Hz through the lane Drive: power off the harmonic series
        const char* fl[] = { "Tape", "Clip", "Fold", "Transformer", "Wavefolder" };
        int bad = 0;
        for (int f = -1; f < 5; ++f)
        {
            auto p = freshAt (48000.0);
            setP (*p, laneId (0, "engine"), 1.f); setP (*p, engId (0, 1, "k"), 15.f); setP (*p, engId (0, 1, "spread"), 0.f);
            setP (*p, engId (0, 1, "nosc"), 3.f); setP (*p, laneId (1, "engine"), 0.f); setP (*p, laneId (2, "engine"), 0.f);
            if (f >= 0) { setP (*p, laneId (0, "drive"), 1.f); setP (*p, laneId (0, "dflav"), (float) f); }
            auto x = renderMono (*p, 48000.0, { 93 }, 3.f);
            auto P = powerSpectrum (x, 48000.0, 24000);
            const double N = (double) (P.size() - 1) * 2.0, f0 = 1760.0;
            double harm = 0, inh = 0;
            for (size_t k = 1; k < P.size(); ++k)
            {
                const double fr = (double) k * 48000.0 / N; if (fr > 20000) break;
                const double h = fr / f0;
                (std::fabs (h - std::round (h)) * f0 < 30.0 ? harm : inh) += P[k];
            }
            const double db = 10.0 * std::log10 (inh / harm);
            const bool b = db > -35.0;
            bad += b ? 1 : 0;
            std::printf ("%s %-12s off-harmonic %6.1f dB\n", b ? "!!" : "  ", f < 0 ? "no drive" : fl[f], db);
        }
        return bad > 0 ? 1 : 0;
    }
    if (mode == "bench")
    {   // best of 5 runs: engines (3 lanes, 8 notes, sub 1 on), then a busy patch with sends, matrix and modulators
        auto timeIt = [] (std::function<void()> f) { double best = 1e9; for (int r = 0; r < 5; ++r) { auto t0 = std::chrono::steady_clock::now(); f(); best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count()); } return best; };
        double tot = 0;
        for (int e = 1; e <= kNumEngines; ++e)
        {
            const double el = timeIt ([&] { auto p = fresh(); for (int l = 0; l < 3; ++l) setP (*p, laneId (l, "engine"), (float) e); setP (*p, laneId (0, "sub1lev"), 0.5f);
                                             render (*p, { 48, 52, 55, 59, 62, 64, 67, 71 }, 2.f, 0.f); });
            tot += el / 2.0 * 100.0;
            std::printf ("%-18s %5.1f%%\n", specs[(size_t) e].name, el / 2.0 * 100.0);
        }
        std::printf ("ENGINES TOTAL %.1f%%\n", tot);
        const double busy = timeIt ([&] {
            auto p = fresh();
            setP (*p, laneId (0, "engine"), 1); setP (*p, laneId (1, "engine"), 3); setP (*p, laneId (2, "engine"), 12);
            for (int l = 0; l < 3; ++l) { setP (*p, laneId (l, "fx1"), -6.f); setP (*p, laneId (l, "fx2"), -9.f); setP (*p, laneId (l, "drive"), 0.3f); }
            setP (*p, "m_limon", 1);
            for (int i = 0; i < 4; ++i) { setP (*p, slotId (i, "src"), (float) (S_Lfo1 + i)); setP (*p, slotId (i, "dst"), (float) (kDestLaneBase + LD_Cut + (i % 3) * LD_Count)); setP (*p, slotId (i, "amt"), 0.2f); setP (*p, lfoId (i, "mode"), 1); }
            for (int i = 4; i < 8; ++i) { setP (*p, slotId (i, "src"), (float) (S_Attr1 + i - 4)); setP (*p, slotId (i, "dst"), (float) (kDestLaneBase + LD_M1 + (i % 3) * LD_Count)); setP (*p, slotId (i, "amt"), 0.2f); }
            render (*p, { 48, 52, 55, 59, 62, 64, 67, 71 }, 3.f, 1.f); });
        std::printf ("BUSY PATCH %.1f%%\n", busy / 4.0 * 100.0);
        for (float drv : { 0.f, 0.3f })
        {
            const double el = timeIt ([&] { auto p = fresh(); for (int l = 0; l < 3; ++l) { setP (*p, laneId (l, "engine"), 16.f); setP (*p, laneId (l, "drive"), drv); }
                                            render (*p, { 60 }, 4.f, 0.f); });
            std::printf ("3 lanes Noise, drive %.1f: %.2f%%\n", drv, el / 4.0 * 100.0);
        }
    }
    if (mode == "prof")
    {   // short run for callgrind: engine argv[2] on three lanes, sends A/B, drive, 4 poly LFOs and 4 attractors routed
        const int e = argc > 2 ? String (argv[2]).getIntValue() : 1;
        auto p = fresh();
        for (int l = 0; l < 3; ++l) { setP (*p, laneId (l, "engine"), (float) e); setP (*p, laneId (l, "fx1"), -6.f); setP (*p, laneId (l, "fx2"), -9.f); setP (*p, laneId (l, "drive"), 0.3f); }
        setP (*p, "m_limon", 1);
        for (int i = 0; i < 4; ++i) { setP (*p, slotId (i, "src"), (float) (S_Lfo1 + i)); setP (*p, slotId (i, "dst"), (float) (kDestLaneBase + LD_Cut + (i % 3) * LD_Count)); setP (*p, slotId (i, "amt"), 0.2f); setP (*p, lfoId (i, "mode"), 1); }
        for (int i = 4; i < 8; ++i) { setP (*p, slotId (i, "src"), (float) (S_Attr1 + i - 4)); setP (*p, slotId (i, "dst"), (float) (kDestLaneBase + LD_M1 + (i % 3) * LD_Count)); setP (*p, slotId (i, "amt"), 0.2f); }
        render (*p, { 48, 55, 60, 64 }, 0.6f, 0.f);
    }
    if (mode == "duffalias")
    {   // Duffing driven by square / saw at a high note: how far the 1-20 kHz spectrum at 48 kHz is from the same
        // patch rendered at 192 kHz (where aliasing cannot reach the audible band), in dB per third octave
        for (int dw : { 1, 3 })
            for (int note : { 84, 96 })
            {
                Shape sh[2];
                for (int r = 0; r < 2; ++r)
                {
                    const double rate = r == 0 ? 48000.0 : 192000.0;
                    auto p = freshAt (rate, true);
                    setP (*p, laneId (0, "engine"), 2.f); setP (*p, laneId (1, "engine"), 0.f); setP (*p, laneId (2, "engine"), 0.f);
                    setP (*p, engId (0, 2, "drive"), (float) dw); setP (*p, engId (0, 2, "gamma"), argc > 2 ? String (argv[2]).getFloatValue() : 0.8f);
                    auto x = renderMono (*p, rate, { note }, 4.f);
                    const int skip = (int) (0.5 * rate);
                    auto P = powerSpectrum (x, rate, skip);
                    const double tot = bandPowerDb (P, rate, 20, 20000);
                    double fq = 1000.0;
                    for (int b = 0; b < 13; ++b, fq *= std::pow (2.0, 1.0 / 3.0)) sh[r].band[b] = bandPowerDb (P, rate, fq, fq * std::pow (2.0, 1.0 / 3.0)) - tot;
                }
                std::printf ("Duffing drive %s note %d: 48 vs 192 kHz %.2f dB\n", dw == 1 ? "Square" : "Saw   ", note, shapeDistance (sh[0], sh[1]));
            }
    }
    if (mode == "cpu")
    {
        for (int e = 1; e <= kNumEngines; ++e)
        {
            auto p = fresh();
            for (int l = 0; l < 3; ++l) setP (*p, laneId (l, "engine"), (float) e);
            setP (*p, laneId (0, "sub1lev"), 0.5f);
            auto t0 = std::chrono::steady_clock::now();
            render (*p, { 48, 52, 55, 59, 62, 64, 67, 71 }, 2.f, 0.f);
            const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("%-18s 8 notes x 3 lanes (+sub on L1): %5.1f%% of one core\n", specs[(size_t) e].name, el / 2.0 * 100.0);
        }
    }
    if (mode == "features")
    {
        auto run = [&] (const char* name, std::function<void (CaosmoProcessor&)> setup, std::vector<int> notes = { 57 })
        {
            auto p = fresh(); setup (*p);
            auto r = render (*p, notes, 1.2f, 1.0f);
            std::printf ("%-36s rms %6.3f peak %6.3f pitch %7.1f nans %d\n", name, r.rms, r.peak, r.pitch, r.nans);
        };
        const char* ft[] = { "LPF", "HPF", "BPF", "Notch", "Peak", "LowShelf", "HighShelf", "AllPass", "Ladder", "Comb", "Formant", "Phaser" };
        for (int t = 0; t < 12; ++t)
            run ((String ("filter ") + ft[t]).toRawUTF8(), [t] (CaosmoProcessor& p) { setP (p, laneId (0, "engine"), 2); setP (p, laneId (0, "ftype"), (float) t);
                                                       setP (p, laneId (0, "cut"), 1200.f); setP (p, laneId (0, "res"), 0.7f); setP (p, laneId (0, "fslope"), 3); });
        run ("env vactrol + LPG", [] (CaosmoProcessor& p) { setP (p, laneId (0, "emode"), 1); setP (p, laneId (0, "lpg"), 1); setP (p, laneId (0, "cut"), 6000.f); });
        run ("env LFO", [] (CaosmoProcessor& p) { setP (p, laneId (0, "emode"), 2); setP (p, laneId (0, "elrate"), 4.f); });
        run ("env one-shot", [] (CaosmoProcessor& p) { setP (p, laneId (0, "esub"), 1); setP (p, laneId (0, "esus"), 0.f); setP (p, laneId (0, "edec"), 400.f); });
        run ("3 lanes stacked", [] (CaosmoProcessor& p) { setP (p, laneId (1, "engine"), 10); setP (p, laneId (2, "engine"), 12); });
        run ("subs", [] (CaosmoProcessor& p) { setP (p, laneId (0, "sub1lev"), 1.f); setP (p, laneId (0, "sub2lev"), 1.f); });
        run ("LFO1 -> cutoff + macro -> M1", [] (CaosmoProcessor& p) {
            setP (p, laneId (0, "cut"), 2000.f); setP (p, slotId (0, "src"), (float) S_Lfo1); setP (p, slotId (0, "dst"), (float) (kDestLaneBase + LD_Cut)); setP (p, slotId (0, "amt"), 0.4f);
            setP (p, "macro1", 0.8f); setP (p, slotId (1, "src"), (float) S_Macro1); setP (p, slotId (1, "dst"), (float) (kDestLaneBase + LD_M1)); setP (p, slotId (1, "amt"), 0.5f); });
        run ("poly LFO perlin -> pitch quant", [] (CaosmoProcessor& p) {
            setP (p, lfoId (0, "mode"), 1); setP (p, lfoId (0, "wave"), 7); setP (p, slotId (0, "src"), (float) S_Lfo1);
            setP (p, slotId (0, "dst"), (float) (kDestLaneBase + LD_Pitch)); setP (p, slotId (0, "amt"), 0.1f); setP (p, slotId (0, "quant"), 2); }, { 57, 60, 64 });
        run ("drive all + EQ + width + mono", [] (CaosmoProcessor& p) {
            setP (p, laneId (0, "drive"), 0.6f); setP (p, laneId (0, "dflav"), 4); setP (p, laneId (0, "hpf"), 80.f); setP (p, laneId (0, "mg"), 6.f);
            setP (p, laneId (0, "width"), 1.8f); setP (p, laneId (0, "mono"), 150.f); setP (p, laneId (0, "vspread"), -1.f); }, { 48, 55, 64 });
        run ("mono legato glide", [] (CaosmoProcessor& p) { setP (p, "voices", 0); setP (p, "legato", 1); setP (p, "glide", 200.f); }, { 57, 64 });
        run ("64 voices chord", [] (CaosmoProcessor& p) { setP (p, "voices", 5); }, { 36, 40, 43, 48, 52, 55, 60, 64, 67, 72 });
        run ("lane channel filter (L1 ch2)", [] (CaosmoProcessor& p) { setP (p, laneId (0, "chan"), 2); });
        run ("velocity -> level, keytrack -> cut", [] (CaosmoProcessor& p) {
            setP (p, slotId (0, "src"), (float) S_Velocity); setP (p, slotId (0, "dst"), (float) (kDestLaneBase + LD_Cut)); setP (p, slotId (0, "amt"), 0.3f);
            setP (p, slotId (1, "src"), (float) S_Key); setP (p, slotId (1, "dst"), (float) (kDestLaneBase + LD_Res)); setP (p, slotId (1, "amt"), 0.3f); });
    }
    if (mode == "grid" && argc > 4)
    {
        const int e = String (argv[2]).getIntValue(); const String a = argv[3], b = argv[4];
        const int note = argc > 5 ? String (argv[5]).getIntValue() : 57;
        const float expect = 440.f * std::exp2 ((note - 69) / 12.f);
        std::printf ("rows %s, cols %s  (ratio pitch/expected, '.' = unpitched)\n", a.toRawUTF8(), b.toRawUTF8());
        for (float ta : { 0.f, 0.2f, 0.4f, 0.6f, 0.8f, 1.f })
        {
            std::printf ("%4.1f |", ta);
            for (float tb : { 0.f, 0.2f, 0.4f, 0.6f, 0.8f, 1.f })
            {
                auto p = fresh(); setP (*p, laneId (0, "engine"), (float) e);
                p->apvts.getParameter (engId (0, e, a.toRawUTF8()))->setValueNotifyingHost (ta);
                p->apvts.getParameter (engId (0, e, b.toRawUTF8()))->setValueNotifyingHost (tb);
                auto r = render (*p, { note }, 1.2f, 0.1f);
                if (r.pitch > 0 && r.clarity > 0.6f) std::printf (" %5.2f", r.pitch / expect); else std::printf ("   .  ");
                std::printf ("/%.2f", r.rms);
            }
            std::printf ("\n");
        }
    }
    if (mode == "set" && argc > 2)   // set <engine> key=val key=val ... [note=57]
    {
        const int e = String (argv[2]).getIntValue(); int note = 57;
        auto p = fresh(); setP (*p, laneId (0, "engine"), (float) e);
        for (int i = 3; i < argc; ++i)
        {
            const String kv = argv[i]; const String k = kv.upToFirstOccurrenceOf ("=", false, false); const float v = kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
            if (k == "note") note = (int) v; else if (k.startsWith ("L1_") || ! k.containsChar ('.')) { if (p->apvts.getParameter (k)) setP (*p, k, v); else setP (*p, engId (0, e, k.toRawUTF8()), v); }
        }
        auto r = render (*p, { note }, 1.6f, 0.3f);
        std::printf ("rms %.3f peak %.3f pitch %.1f (expect %.1f) clar %.2f nans %d\n", r.rms, r.peak, r.pitch, 440.f * std::exp2 ((note - 69) / 12.f), r.clarity, r.nans);
    }
    if (mode == "ui")
    {
        auto p = fresh();
        { PresetManager pm (*p); pm.load (argc > 2 ? String (argv[2]).getIntValue() : 2); }
        p->prepareToPlay (48000.0, 256);
        render (*p, { 48, 55, 60, 64 }, 1.0f, 0.0f);   // fill scopes and meters
        std::unique_ptr<AudioProcessorEditor> ed (p->createEditor());
        auto* ce = dynamic_cast<CaosmoEditor*> (ed.get());
        auto snap = [&] (const String& n)
        {
            for (int i = 0; i < 3; ++i) { MessageManager::getInstance()->runDispatchLoopUntil (120); }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds());
            PNGImageFormat png; auto f = outDir.getChildFile ("ui_" + n + ".png"); f.deleteFile();
            FileOutputStream os (f); png.writeImageToStream (img, os);
        };
        for (int pg = 0; pg < 4; ++pg) { ce->showPage (pg); snap (String (pg)); }
        ce->showPage (3);
        {
            std::function<MasterPage* (Component*)> find = [&] (Component* c) -> MasterPage* {
                if (auto* m = dynamic_cast<MasterPage*> (c)) return m;
                for (auto* ch : c->getChildren()) if (auto* m = find (ch)) return m;
                return nullptr; };
            if (auto* mp = find (ed.get()))
            {
                setP (*p, fxId (0, 1, "type"), FX_Chorus); setP (*p, fxId (1, 1, "type"), FX_FreqShift); setP (*p, fxId (2, 0, "type"), FX_Grain);
                setP (*p, fxId (kInsertChain, 0, "type"), FX_Compressor); setP (*p, fxId (kInsertChain, 1, "type"), FX_Stutter);
                mp->setView (1); snap ("fx"); mp->setView (0);
            }
        }
        ce->testOverlay (0); snap ("browser"); ce->testOverlay (-1);
        ce->testOverlay (1); snap ("save"); ce->testOverlay (-1);
        ce->testOverlay (2); snap ("settings"); ce->testOverlay (-1);
        std::printf ("ui snapshots written\n");
    }
    if (mode == "ui05")
    {
        auto p = fresh();
        setP (*p, laneId (0, "engine"), 13.f); setP (*p, laneId (1, "engine"), 14.f); setP (*p, laneId (2, "engine"), 15.f);
        setP (*p, engId (1, 14, "map"), 6.f); setP (*p, engId (2, 15, "model"), 1.f);
        setP (*p, fxId (0, 1, "type"), (float) FX_Diffuse); setP (*p, fxId (1, 1, "type"), (float) FX_NoiseSynth); setP (*p, fxId (2, 0, "type"), (float) FX_Squiz);
        for (int i = 0; i < 4; ++i) setP (*p, attrId (i, "type"), (float) (5 + i * 2));
        setP (*p, laneId (0, "fx1"), -6.f); setP (*p, laneId (1, "fx2"), -6.f);
        render (*p, { 48, 55, 60, 64 }, 1.0f, 0.0f);
        std::unique_ptr<AudioProcessorEditor> ed (p->createEditor());
        auto* ce = dynamic_cast<CaosmoEditor*> (ed.get());
        auto snap = [&] (const String& n)
        {
            for (int i = 0; i < 3; ++i) { MessageManager::getInstance()->runDispatchLoopUntil (120); }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds());
            PNGImageFormat png; auto f = outDir.getChildFile ("ui05_" + n + ".png"); f.deleteFile();
            FileOutputStream os (f); png.writeImageToStream (img, os);
        };
        std::function<ScrollPage* (Component*)> findPage = [&] (Component* c) -> ScrollPage* {
            if (auto* m = dynamic_cast<ScrollPage*> (c)) if (m->isVisible()) return m;
            for (auto* ch : c->getChildren()) if (auto* m = findPage (ch)) return m;
            return nullptr; };
        for (int pg = 0; pg < 4; ++pg)
        {
            ce->showPage (pg);
            if (pg == 3) { std::function<MasterPage* (Component*)> fm = [&] (Component* c) -> MasterPage* { if (auto* m = dynamic_cast<MasterPage*> (c)) return m; for (auto* ch : c->getChildren()) if (auto* m = fm (ch)) return m; return nullptr; };
                           if (auto* mp = fm (ed.get())) mp->setView (1); }
            snap (String (pg) + "a");
            if (auto* sp = findPage (ed.get())) { sp->scrollToFraction (1.f); snap (String (pg) + "b"); sp->scrollToFraction (0.5f); snap (String (pg) + "c"); }
        }
        std::printf ("ui05 snapshots written\n");
    }
    if (mode == "features2")
    {
        auto run = [&] (const char* name, std::function<void (CaosmoProcessor&)> setup, std::vector<int> notes = { 57 }, float hold = 1.2f, float rel = 1.0f)
        {
            auto p = fresh(); setup (*p);
            auto r = render (*p, notes, hold, rel);
            std::printf ("%-40s rms %6.3f peak %6.3f pitch %7.1f nans %d\n", name, r.rms, r.peak, r.pitch, r.nans);
            return r;
        };
        for (int t = 1; t < kNumFxTypes; ++t)
            run ((String ("FX A slot1 ") + kFxTypeNames[t]).toRawUTF8(), [t] (CaosmoProcessor& p) {
                setP (p, fxId (0, 0, "type"), (float) t); setP (p, laneId (0, "fx1"), 0.f); setP (p, "macro1", 1.f); });
        run ("FX chain delay>reverb>grain", [] (CaosmoProcessor& p) {
            setP (p, fxId (1, 0, "type"), FX_Delay); setP (p, fxId (1, 1, "type"), FX_Reverb); setP (p, fxId (1, 2, "type"), FX_Grain);
            setP (p, laneId (0, "fx2"), -6.f); });
        for (int t = 1; t < kNumFxTypes; ++t)
            run ((String ("INSERT slot1 ") + kFxTypeNames[t]).toRawUTF8(), [t] (CaosmoProcessor& p) { setP (p, fxId (kInsertChain, 0, "type"), (float) t); });
        run ("master sat tube x4 + comp", [] (CaosmoProcessor& p) {
            setP (p, "m_satdrive", 0.7f); setP (p, "m_satflav", 1); setP (p, "m_satos", 2); setP (p, "m_thr", -30.f); setP (p, "m_ratio", 6.f); setP (p, "m_cgain", 6.f); setP (p, "m_glue", 0.5f); });
        auto r = run ("limiter -3 dBTP on hot stack", [] (CaosmoProcessor& p) {
            setP (p, laneId (1, "engine"), 2); setP (p, laneId (2, "engine"), 12); setP (p, "out_gain", 0.f); setP (p, "m_limon", 1); setP (p, "m_ceil", -3.f);
            for (int l = 0; l < 3; ++l) setP (p, laneId (l, "level"), 9.f); }, { 48, 55, 60, 64 });
        std::printf ("   -> limiter peak %.3f (ceiling %.3f)\n", r.peak, std::pow (10.f, -3.f / 20.f));
        run ("lane env = VENV 2 sustain-loop", [] (CaosmoProcessor& p) { p.setShape (1, factoryShape (22), factoryShapeName (22)); setP (p, laneId (0, "emode"), 3); setP (p, laneId (0, "evsrc"), 1); setP (p, laneId (0, "esub"), 2); setP (p, laneId (0, "evtime"), 0.5f); });
        run ("VENV1 poly -> cutoff", [] (CaosmoProcessor& p) { setP (p, laneId (0, "cut"), 300.f);
            setP (p, slotId (0, "src"), (float) S_Venv1); setP (p, slotId (0, "dst"), (float) (kDestLaneBase + LD_Cut)); setP (p, slotId (0, "amt"), 0.6f); });
        run ("VENV2 global, host sync", [] (CaosmoProcessor& p) { setP (p, venvId (1, "voicing"), 0); setP (p, venvId (1, "sync"), 1);
            setP (p, slotId (0, "src"), (float) S_Venv1 + 1); setP (p, slotId (0, "dst"), (float) (kDestLaneBase + LD_Level)); setP (p, slotId (0, "amt"), -0.4f); });
        for (int t = 0; t < 5; ++t)
            run ((String ("attractor ") + kAttrTypeNames[t] + " -> pitch & motor1").toRawUTF8(), [t] (CaosmoProcessor& p) {
                setP (p, attrId (0, "type"), (float) t); setP (p, attrId (0, "rate"), 3.f);
                setP (p, slotId (0, "src"), (float) S_Attr1); setP (p, slotId (0, "dst"), (float) (kDestLaneBase + LD_Pitch)); setP (p, slotId (0, "amt"), 0.05f);
                setP (p, slotId (1, "src"), (float) S_Attr1); setP (p, slotId (1, "dst"), (float) (kDestLaneBase + LD_M1)); setP (p, slotId (1, "amt"), 0.3f); });
        run ("attractor poly + LFO Quad link pendulum", [] (CaosmoProcessor& p) {
            setP (p, attrId (1, "mode"), 1); setP (p, lfoId (0, "link"), 2); setP (p, lfoId (0, "linkrel"), 3);
            for (int i = 0; i < 4; ++i) { setP (p, slotId (i, "src"), (float) (S_Lfo1 + i)); setP (p, slotId (i, "dst"), (float) (kDestLaneBase + LD_Cut)); setP (p, slotId (i, "amt"), 0.1f); }
            setP (p, slotId (5, "src"), (float) (S_Attr1 + 1)); setP (p, slotId (5, "dst"), (float) (kDestLaneBase + LD_Res)); setP (p, slotId (5, "amt"), 0.3f); }, { 50, 57, 62 });
        run ("loop lock perlin, fade-in, jitter", [] (CaosmoProcessor& p) {
            setP (p, "lfo_loop", 1); setP (p, "lfo_looplen", 0.3f); setP (p, lfoId (2, "wave"), 7); setP (p, lfoId (2, "rate"), 5.f);
            setP (p, slotId (0, "src"), (float) (S_Lfo1 + 2)); setP (p, slotId (0, "dst"), (float) (kDestLaneBase + LD_Pitch)); setP (p, slotId (0, "amt"), 0.04f);
            setP (p, slotId (0, "fin"), 500.f); setP (p, slotId (0, "jit"), 0.5f); });
        run ("EQ morph mod by LFO", [] (CaosmoProcessor& p) {
            setP (p, slotId (0, "src"), (float) S_Lfo1); setP (p, slotId (0, "dst"), (float) (kDestLaneBase + LD_EqMorph)); setP (p, slotId (0, "amt"), 0.5f); });
        run ("HQ off (additive)", [] (CaosmoProcessor& p) { setP (p, laneId (0, "engine"), 8); setP (p, "hq", 0); });
        run ("FX param mod + bus level mod", [] (CaosmoProcessor& p) { setP (p, laneId (0, "fx1"), -3.f);
            setP (p, slotId (0, "src"), (float) S_Lfo1); setP (p, slotId (0, "dst"), (float) kDestFxParam); setP (p, slotId (0, "amt"), 0.3f);
            setP (p, slotId (1, "src"), (float) S_ModWheel); setP (p, slotId (1, "dst"), (float) kDestBusLevel); setP (p, slotId (1, "amt"), -0.5f); });
        {   // MPE: two notes on member channels, per-note bend
            auto p = fresh(); setP (*p, "mpe", 1);
            const int bs = 256; AudioBuffer<float> buf (2, bs); MidiBuffer mb; double s = 0; int cnt = 0; int nans = 0;
            for (int pos = 0; pos < 48000; pos += bs)
            {
                mb.clear();
                if (pos == 0) { mb.addEvent (MidiMessage::noteOn (2, 57, (uint8) 100), 0); mb.addEvent (MidiMessage::noteOn (3, 64, (uint8) 100), 0); }
                if (pos == 12032) { mb.addEvent (MidiMessage::pitchWheel (2, 12000), 0); mb.addEvent (MidiMessage::channelPressureChange (3, 100), 0); }
                p->processBlock (buf, mb);
                for (int i = 0; i < bs; ++i) { float v = buf.getSample (0, i); if (! std::isfinite (v)) ++nans; s += v * v; ++cnt; }
            }
            std::printf ("%-40s rms %6.3f nans %d voices %d\n", "MPE lower zone, member bend/pressure", std::sqrt (s / cnt), nans, p->ui.activeVoices.load());
        }
        {   // VENV shapes + keytrack curve round-trip through state
            auto p = fresh();
            p->setShape (0, factoryShape (41), factoryShapeName (41));
            KeyCurve k; k.n = 3; k.x[0] = 0; k.y[0] = 1; k.x[1] = 0.5f; k.y[1] = -1; k.x[2] = 1; k.y[2] = 1; p->setKeyCurve (k);
            MemoryBlock mbk; p->getStateInformation (mbk);
            auto q = fresh(); q->setStateInformation (mbk.getData(), (int) mbk.getSize());
            std::printf ("state round-trip: shape '%s' pts %d, key pts %d\n", q->venvTree (0).getProperty ("name").toString().toRawUTF8(), q->getShape (0).n, q->getKeyCurve().n);
        }
    }
    if (mode == "audition")
        return auditionPresets (File::getCurrentWorkingDirectory().getChildFile (argv[2]),
                                File::getCurrentWorkingDirectory().getChildFile (argc > 3 ? argv[3] : "test_out/audition"), argc > 4 ? String (argv[4]) : String(), argc > 5 ? String (argv[5]).getDoubleValue() : 8.0) > 0 ? 1 : 0;
    if (mode == "genpresets")
        return generatePresets (File::getCurrentWorkingDirectory().getChildFile ("presets/factory.txt"),
                                File::getCurrentWorkingDirectory().getChildFile ("presets/factory_presets.xml")) > 0 ? 1 : 0;
    if (mode == "loadpresets")
    {
        auto probe = fresh(); PresetManager pm0 (*probe);
        int bad = 0; const int n = pm0.all().size();
        for (int i = 0; i < n; ++i)
        {
            auto p = fresh(); PresetManager pm (*p);
            if (! pm.load (i)) { std::printf ("!! load failed %d\n", i); ++bad; continue; }
            p->prepareToPlay (48000.0, 256);
            auto r = render (*p, { 48, 60 }, 1.5f, 0.5f);
            const bool b = r.nans > 0 || r.peak < 0.005f || r.peak > 0.95f;
            if (b) ++bad;
            if (b || i % 16 == 0) std::printf ("%s %3d %-24s rms %.3f peak %.3f current='%s'\n", b ? "!!" : "  ", i, pm.all()[i].name.toRawUTF8(), r.rms, r.peak, pm.currentName().toRawUTF8());
        }
        std::printf ("%d presets loaded, %d problems\n", n, bad);
    }
    if (mode == "demos")
    {
        auto probe = fresh(); PresetManager pm0 (*probe);
        const auto& all = pm0.all();
        for (int i = (argc > 2 ? String (argv[2]).getIntValue() : 0); i < all.size(); i += 8)
        {
            auto p = fresh(); PresetManager pm (*p); pm.load (i); p->prepareToPlay (48000.0, 256);
            const String t = all[i].tags.joinIntoString (";");
            std::vector<int> notes = t.contains ("Bass") ? std::vector<int> { 36 } : (t.contains ("Pad") || t.contains ("Drone") || t.contains ("Texture") ? std::vector<int> { 48, 55, 60, 64 } : std::vector<int> { 60, 67 });
            std::vector<float> L, R;
            render (*p, notes, i >= 128 ? 9.0f : 3.0f, 3.0f, &L, &R);
            writeWav (outDir.getChildFile ("demo_" + String (i).paddedLeft ('0', 3) + "_" + File::createLegalFileName (all[i].name).replace (" ", "_") + ".wav"), L, R);
            std::printf ("demo %s\n", all[i].name.toRawUTF8());
        }
    }
    if (mode == "delaytimes")
    {   // echo time of the free-running Deluge delay per RATE menu value, and the menu value delugeDelayRateFor picks
        for (int m : { 0, 10, 20, 25, 30, 40, 50 })
        {
            FxSlot sl; sl.prepare (48000.f); sl.setType (FX_Delay);
            float p[kFxParams] = { m / 50.f, 0.3f, 0.f, 0.f, 0.f, 1.f };
            std::vector<float> L (96000, 0.f), R (96000, 0.f);
            for (int i = 100; i < 340; ++i) L[(size_t) i] = R[(size_t) i] = 0.5f * std::sin (6.2831853f * 1000.f * (i - 100) / 48000.f);
            for (int pos = 0; pos < 96000; pos += 16) sl.process (L.data() + pos, R.data() + pos, 16, p, 0, false, false, false, 120.0, false);
            float mx = 0; for (float v : L) mx = std::max (mx, std::fabs (v));
            int at = -1; for (int i = 0; i < 96000; ++i) if (std::fabs (L[(size_t) i]) > 0.3f * mx) { at = i; break; }
            std::printf ("rate %2d: echo at %.1f ms (peak %.3f)\n", m, (at - 100) / 48.0, mx);
        }
        for (float ms : { 30.f, 125.f, 250.f, 500.f, 1000.f, 2000.f }) std::printf ("%.0f ms -> menu %.2f\n", ms, delugeDelayRateFor (ms));
    }
    if (mode == "fxgain")
    {   // gain of every slot type at its defaults, on a send (wet) and on the INSERT chain (pink-ish noise, -18 dBFS)
        for (int t = 1; t < kNumFxTypes; ++t)
            for (int ins = 0; ins < (t == FX_Reverb ? 6 : 2); ++ins)
            {
                const int mode = t == FX_Reverb ? ins / 2 : 0;
                FxSlot sl; sl.prepare (48000.f); sl.setType (t);
                float p[kFxParams]; for (int k = 0; k < kFxParams; ++k) p[k] = fxParamDefault (t, k);
                if (t == FX_Stutter) p[kFxParams - 1] = 1.f;
                const int N = 48000 * 3; std::vector<float> L ((size_t) N), R ((size_t) N); Rng rg; rg.seed (3u); float lp = 0;
                for (int i = 0; i < N; ++i) { lp += (rg.bi() - lp) * 0.3f; L[(size_t) i] = R[(size_t) i] = lp * 0.25f; }
                const auto dry = L;
                for (int pos = 0; pos < N; pos += 16) sl.process (L.data() + pos, R.data() + pos, 16, p, mode, false, false, (ins & 1) == 1, 120.0, false);
                double a = 0, b = 0; int nans = 0;
                for (int i = N / 3; i < N; ++i) { a += dry[(size_t) i] * dry[(size_t) i]; if (! std::isfinite (L[(size_t) i])) ++nans; else b += L[(size_t) i] * L[(size_t) i]; }
                std::printf ("%-13s %-6s mode %d gain %+6.1f dB nans %d\n", kFxTypeNames[t], (ins & 1) ? "insert" : "send", mode, 10.0 * std::log10 ((b + 1e-20) / a), nans);
            }
    }
    if (mode == "compcal")
    {   // Compressor slot with threshold 0 (no compression) must leave the level unchanged
        for (float amp : { 0.05f, 0.2f, 0.5f })
        {
            FxSlot sl; sl.prepare (48000.f); sl.setType (FX_Compressor);
            float p[kFxParams] = { 0.f, 0.5f, 0.5f, 0.5f, 0.f, 1.f };
            std::vector<float> l (48000), r (48000);
            for (int i = 0; i < 48000; ++i) l[(size_t) i] = r[(size_t) i] = amp * std::sin (6.2831853f * 220.f * i / 48000.f);
            const auto l0 = l;
            for (int pos = 0; pos < 48000; pos += 16) sl.process (l.data() + pos, r.data() + pos, 16, p, 0, false, false, true, 120.0, false);
            double a = 0, b = 0; for (int i = 24000; i < 48000; ++i) { a += l0[(size_t) i] * l0[(size_t) i]; b += l[(size_t) i] * l[(size_t) i]; }
            std::printf ("compressor thr 0 gain at amp %.2f: %.2f dB\n", amp, 10.0 * std::log10 (b / a));
        }
    }
    if (mode == "fxalias")
    {   // Ring Mod (3.5 kHz carrier) and Freq Shift (+2 kHz) fed 9 kHz + 22.5 kHz tones. The upper products of the
        // 22.5 kHz tone lie above Nyquist: they must vanish, not fold back. Reported: audible (20 Hz - 18 kHz) energy
        // away from the wanted partials, relative to them, for 0.7 (plain) and 0.8 (anti-aliased).
        const double sr = 48000.0; const int N = 48000 * 2; int fails = 0;
        for (int t : { (int) FX_RingMod, (int) FX_FreqShift })
            for (int fix = 0; fix < 2; ++fix)
            {
                FxSlot sl; sl.prepare ((float) sr); sl.setType (t);
                sl.rm.oversample = fix == 1; sl.fs.antiAlias = fix == 1;
                float p[kFxParams] = { 0.f, 0.f, 1.f, 0.5f, 0.5f, 0.5f };   // Freq Shift: knob at 0 = +2 kHz (upward)
                if (t == FX_RingMod) { p[0] = (float) (std::log (3500.0) / std::log (4000.0)); p[1] = 1.f; }
                std::vector<float> L ((size_t) N), R ((size_t) N);
                for (int i = 0; i < N; ++i) L[(size_t) i] = R[(size_t) i] = (float) (0.25 * std::sin (2 * M_PI * 9000.0 * i / sr) + 0.25 * std::sin (2 * M_PI * 22500.0 * i / sr));
                for (int pos = 0; pos < N; pos += 16) sl.process (L.data() + pos, R.data() + pos, 16, p, 0, false, false, false, 120.0, false);
                auto P = powerSpectrum (L, sr, 4800);
                std::vector<double> want = t == FX_RingMod ? std::vector<double> { 5500, 12500, 19000 } : std::vector<double> { 11000 };   // ring: 22.5k + 3.5k = 26k must not fold to 22k
                double good = 0; for (double e : want) good += std::pow (10.0, bandPowerDb (P, sr, e - 80, e + 80) / 10.0);
                // everything that is neither a wanted partial nor the shifter's (unchanged) image leakage below the input tones
                double aud = std::pow (10.0, bandPowerDb (P, sr, 20, 24000) / 10.0);
                for (double e : want) aud -= std::pow (10.0, bandPowerDb (P, sr, e - 80, e + 80) / 10.0);
                if (t == FX_FreqShift) for (double e : { 7000.0, 20500.0 }) aud -= std::pow (10.0, bandPowerDb (P, sr, e - 80, e + 80) / 10.0);
                if (argc > 2) { std::vector<std::pair<double, int>> pk; for (size_t k = 1; k < P.size(); ++k) pk.push_back ({ P[k], (int) k }); std::sort (pk.rbegin(), pk.rend());
                                for (int q = 0; q < 6; ++q) std::printf ("   peak %.0f Hz %.1f dB\n", pk[(size_t) q].second * sr / ((P.size() - 1) * 2.0), 10 * std::log10 (pk[(size_t) q].first)); }
                const double below = -10.0 * std::log10 (std::max (aud, 1e-30) / good);
                std::printf ("%-10s %s: aliased energy %6.1f dB below the wanted partials\n", kFxTypeNames[t], fix ? "0.8" : "0.7", below);
                if (fix && below < (t == FX_RingMod ? 20.0 : 50.0)) ++fails;
            }
        std::printf ("%s\n", fails ? "FAIL" : "PASS");
        return fails ? 1 : 0;
    }
    if (mode == "migrate")
    {   // a 0.7-style state: LFO 6 and VENV 3 routed, a Deluge rack with chorus + reverb, 20 routes, the 0.7 FX types
        auto p = fresh();
        ValueTree st ("CAOSMO");
        auto P = [&] (const String& id, float v) { ValueTree c ("PARAM"); c.setProperty ("id", id, nullptr); c.setProperty ("value", v, nullptr); st.appendChild (c, nullptr); };
        P ("L1_engine", 3); P ("LFO6_rate", 3.3f); P ("LFO6_wave", 7); P ("VENV3_time", 4.5f); P ("TRIG4_action", 1); P ("TRIG4_rate", 7.f);
        P ("L1_emode", 3); P ("L1_evsrc", 2);
        // 0.7 sources: LFO 6 = 6, VENV 3 = 11, Velocity = 20; 0.7 dests: L1 Cutoff = 3, LFO6 Rate = 76+5 ... built from names
        P ("S1_src", 6); P ("S1_dst", 3); P ("S1_amt", 0.4f);
        P ("S2_src", 11); P ("S2_dst", 5); P ("S2_amt", -0.3f);
        for (int i = 3; i <= 20; ++i) { P ("S" + String (i) + "_src", 20); P ("S" + String (i) + "_dst", 1 + (i % 25)); P ("S" + String (i) + "_amt", 0.01f * i); }
        P ("FXA1_type", 1); P ("FXA1_p1", 0.7f); P ("FXA1_p5", 0.6f); P ("FXB1_type", 2); P ("FXB1_p1", 0.5f); P ("FXC2_type", 9); P ("FXC2_p4", 0.9f);
        P ("dl_on", 1); P ("dl_modtype", 2); P ("dl_moddepth", 30); P ("dl_rvbamt", 25); P ("dl_rvbmodel", 2);
        ValueTree vs ("VENVSHAPES"); for (int i = 0; i < 4; ++i) { ValueTree c ("SHAPE"); c.setProperty ("name", "shape" + String (i), nullptr); c.setProperty ("pts", factoryShape (i * 10).toString(), nullptr); vs.appendChild (c, nullptr); }
        st.appendChild (vs, nullptr);
        std::unique_ptr<XmlElement> x (st.createXml()); MemoryBlock mb; AudioProcessor::copyXmlToBinary (*x, mb);
        p->setStateInformation (mb.getData(), (int) mb.getSize());
        const auto sn = sourceNames(), dn = destNames();
        for (int s = 0; s < kNumSlots; ++s)
        {
            const int a = roundToInt (p->apvts.getRawParameterValue (slotId (s, "src"))->load()), d = roundToInt (p->apvts.getRawParameterValue (slotId (s, "dst"))->load());
            if (a > 0) std::printf ("route %2d: %-12s > %-18s %.2f\n", s + 1, sn[a].toRawUTF8(), dn[d].toRawUTF8(), p->apvts.getRawParameterValue (slotId (s, "amt"))->load());
        }
        auto v = [&] (const String& id) { return p->apvts.getRawParameterValue (id)->load(); };
        std::printf ("LFO? rate: LFO1 %.2f LFO2 %.2f; VENV1 time %.2f VENV2 %.2f; L1 evsrc %.0f; TRIG1 action %.0f rate %.1f\n",
                     v ("LFO1_rate"), v ("LFO2_rate"), v ("VENV1_time"), v ("VENV2_time"), v ("L1_evsrc"), v ("TRIG1_action"), v ("TRIG1_rate"));
        for (int b = 0; b < kNumChains; ++b) for (int s = 0; s < kSlotsPerBus; ++s)
        {
            const int t = roundToInt (v (fxId (b, s, "type")));
            if (t) std::printf ("FX %s%d: %-13s p = %.2f %.2f %.2f %.2f %.2f %.2f mode %.0f\n", chainName (b).toRawUTF8(), s + 1, kFxTypeNames[t],
                                v (fxId (b, s, "p1")), v (fxId (b, s, "p2")), v (fxId (b, s, "p3")), v (fxId (b, s, "p4")), v (fxId (b, s, "p5")), v (fxId (b, s, "p6")), v (fxId (b, s, "mode")));
        }
        std::printf ("VENV shapes: '%s', '%s'; schema %d\n", p->venvTree (0).getProperty ("name").toString().toRawUTF8(), p->venvTree (1).getProperty ("name").toString().toRawUTF8(),
                     (int) p->apvts.state.getProperty ("schema"));
        auto r = render (*p, { 57 }, 1.f, 0.5f);
        std::printf ("renders: rms %.3f nans %d\n", r.rms, r.nans);
        int used = 0; for (int s = 0; s < kNumSlots; ++s) if (roundToInt (v (slotId (s, "src"))) > 0) ++used;
        const bool ok = r.nans == 0 && r.rms > 0.01f && used == kNumSlots && (int) p->apvts.state.getProperty ("schema") == kStateSchema
                        && roundToInt (v (fxId (kInsertChain, 0, "type"))) != 0;
        std::printf ("%s\n", ok ? "PASS" : "FAIL");
        return ok ? 0 : 1;
    }
    return 0;
}
