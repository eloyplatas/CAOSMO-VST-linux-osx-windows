// Caosmo — effects from the Synthstrom Audible Deluge firmware, one per FX slot.
// Copyright (C) 2026 Eloy Platas. GNU GPL v3 or later (links GPL-3.0 code from the Synthstrom Audible Deluge
// firmware; see Source/deluge/COPYING and Source/deluge/README.md).
#include "DelugeFX.h"
#include "FxTypes.h"

#include "deluge/caosmo/channel_fx.h"
#include "dsp/compressor/rms_feedback.h"
#include "dsp/delay/delay.h"
#include "dsp/granular/GranularProcessor.h"
#include "dsp/reverb/reverb.hpp"
#include "model/fx/stutterer.h"
#include "model/mod_controllable/ModFXProcessor.h"
#include "modulation/params/param_manager.h"
#include "processing/engines/audio_engine.h"

#include <algorithm>
#include <cmath>

namespace cz
{
namespace
{
    // gui/menu_item/value_scaling.cpp (Deluge firmware): menu value 0..50 -> parameter value
    constexpr int32_t kMinMenuValue = 0, kMaxMenuValue = 50, kMidMenuValue = 25, kMaxMenuRelativeValue = 25;
    int32_t finalStandard (int v)
    {
        v = std::clamp (v, kMinMenuValue, kMaxMenuValue);
        if (v == kMaxMenuValue) return 2147483647;
        if (v == kMinMenuValue) return -2147483648;
        return (int32_t) ((uint32_t) v * (2147483648u / kMidMenuValue) - 2147483648u);
    }
    int32_t finalHalfPrecision (int v)
    {
        v = std::clamp (v, kMinMenuValue, kMaxMenuValue);
        if (v == kMaxMenuValue) return 2147483647;
        if (v == kMinMenuValue) return 0;
        return (int32_t) ((uint32_t) v * (2147483648u / kMaxMenuValue));
    }
    int32_t finalPan (int v)
    {
        v = std::clamp (v, -kMaxMenuRelativeValue, kMaxMenuRelativeValue);
        if (v == kMaxMenuRelativeValue) return 2147483647;
        if (v == -kMaxMenuRelativeValue) return -2147483648;
        return (int32_t) v * (int32_t) (2147483648u / (kMaxMenuRelativeValue * 2)) * 2;
    }
    // Neutral values from util/functions.cpp getParamNeutralValue()
    constexpr int32_t kNeutralModFXRate = 121739, kNeutralModFXDepth = 526133494, kNeutralDelayFeedback = 1073741824;
    constexpr int32_t kNeutralVolume = 134217728;   // GLOBAL_VOLUME_POST_FX / GLOBAL_REVERB_AMOUNT / POST_REVERB_SEND

    inline int m50 (float v) { return (int) std::lround (std::clamp (v, 0.f, 1.f) * 50.f); }
    inline int32_t toQ (float x) { return (int32_t) std::clamp (x * DelugeSlot::kScale, -2.0e9f, 2.0e9f); }
    inline float fromQ (int32_t x, float g) { const float v = (float) x * g; return std::isfinite (v) ? v : 0.f; }

    // Delay SYNC menu (Params.cpp kDelaySyncNames): Deluge SyncLevel and type per entry
    struct SyncEntry { int level, type; };
    constexpr SyncEntry kSync[15] = { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 4, 1 }, { 4, 2 }, { 5, 0 }, { 5, 1 }, { 5, 2 },
                                      { 6, 0 }, { 6, 1 }, { 6, 2 }, { 7, 0 }, { 8, 0 } };

    ModFXType modTypeOf (int t)
    {
        switch (t)
        {
            case FX_Chorus: return ModFXType::CHORUS;   case FX_StereoChorus: return ModFXType::CHORUS_STEREO;
            case FX_Flanger: return ModFXType::FLANGER; case FX_Phaser: return ModFXType::PHASER;
            case FX_Warble: return ModFXType::WARBLE;   case FX_Dimension: return ModFXType::DIMENSION;
            default: return ModFXType::NONE;
        }
    }
    // Gain that brings each reverb model's wet output in line with the 0.7 Caosmo reverb at the same Level
    // (-2.9 dB for noise at the default settings; CaosmoTest fxgain): Freeverb, Mutable, Digital
    constexpr float kReverbWetTrim[3] = { 0.130f, 0.188f, 0.272f };
    // The Deluge master compressor adds its base gain (0.8) and the song-volume stage; trimmed so the Compressor
    // slot with its threshold at 0 (no compression) leaves the level unchanged (CaosmoTest fxgain)
    constexpr float kCompTrim = 1.f / 4.4446f;
}

struct DelugeSlot::Impl
{
    double sr = 44100.0;
    ModFXProcessor modfx;
    std::unique_ptr<GranularProcessor> grain;
    DelugeChannelFX channel;
    Delay delay;
    deluge::dsp::Reverb reverb;
    RMSFeedbackCompressor compressor;
    Stutterer stutterer;
    ParamManagerForTimeline params;          // holds the unpatched values the Deluge code reads
    std::array<uint32_t, 2> satWorking { 2147483648u, 2147483648u };
    StereoSample buf[SSI_TX_BUFFER_NUM_SAMPLES];
    StereoSample dry[SSI_TX_BUFFER_NUM_SAMPLES];
    int32_t reverbIn[SSI_TX_BUFFER_NUM_SAMPLES];
    int lastType = -1, lastReverbModel = -1;
    bool stuttering = false;
    int tailSamples = 0;
    float compGR = 0.f;
};

DelugeSlot::DelugeSlot() : impl (std::make_unique<Impl>()) {}
DelugeSlot::~DelugeSlot() { if (impl && impl->stuttering) impl->stutterer.endStutter (nullptr); }

void DelugeSlot::prepare (double sampleRate)
{
    impl->sr = sampleRate;
    impl->compressor.setBaseGain (0.8f);   // "The song compressor must use 0.8" (rms_feedback.h)
    impl->modfx.setupBuffer();             // allocated here, once, instead of on the audio thread
    reset();
}

void DelugeSlot::reset()
{
    auto& I = *impl;
    I.modfx.resetMemory();
    if (I.grain) I.grain->clearGrainFXBuffer();
    I.delay.discardBuffers();
    I.compressor.reset();
    if (I.stuttering) { I.stutterer.endStutter (nullptr); I.stuttering = false; }
    I.channel = DelugeChannelFX();
    I.satWorking = { 2147483648u, 2147483648u };
    I.lastReverbModel = -1; I.tailSamples = 0;
}

float DelugeSlot::compressorReduction() const { return impl->compGR; }

void DelugeSlot::process (float* L, float* R, int numSamples, int type, const float* p, int mode, bool opt, bool opt2,
                          bool wetOnly, double bpm, bool stutterGate)
{
    auto& I = *impl;
    using namespace deluge::modulation::params;
    if (type != I.lastType)
    {   // a new effect starts from silence
        if (I.stuttering) { I.stutterer.endStutter (&I.params); I.stuttering = false; }
        I.modfx.resetMemory(); I.delay.discardBuffers(); I.compressor.reset(); I.channel = DelugeChannelFX();
        I.satWorking = { 2147483648u, 2147483648u }; I.lastReverbModel = -1; I.tailSamples = 0;
        if (I.grain) I.grain->clearGrainFXBuffer();
        I.lastType = type;
    }
    const double rateScale = 44100.0 / I.sr;     // the Deluge code assumes 44.1 kHz; keep times and rates in Hz/ms
    bpm = std::clamp (bpm, 20.0, 999.0);
    // Song::setBPMInner / setTimePerTimerTick with the default tick magnitude (2): 96 ticks per quarter note
    const double samplesPerTick = I.sr * 60.0 / (bpm * 96.0);
    const uint32_t timePerTickInverse = (uint32_t) std::min (4294967295.0, 2147483648.0 / (1.5 * samplesPerTick));
    constexpr int32_t kMagnitude = 2;
    UnpatchedParamSet& up = *I.params.getUnpatchedParamSet();
    const float level = p[kFxParams - 1];

    // ---- parameter conversion (the chains of GlobalEffectable::processFXForGlobalEffectable / AudioEngine) ----
    int32_t modFXRate = 0, modFXDepth = 0;
    const ModFXType modType = modTypeOf (type);
    if (modType != ModFXType::NONE || type == FX_Grain)
    {
        up.params[UNPATCHED_MOD_FX_OFFSET].value = finalStandard (m50 (type == FX_Grain ? p[2] : p[3]));
        up.params[UNPATCHED_MOD_FX_FEEDBACK].value = finalStandard (m50 (type == FX_Grain ? p[3] : p[2]));
        modFXRate = getFinalParameterValueExp (kNeutralModFXRate, cableToExpParamShortcut (finalStandard (m50 (p[0]))));
        modFXRate = (int32_t) std::min (2147483647.0, modFXRate * rateScale);
        // the Flanger's sweep has a fixed depth on the Deluge; Depth only matters as "on"
        modFXDepth = getFinalParameterValueVolume (kNeutralModFXDepth, cableToLinearParamShortcut (finalStandard (type == FX_Flanger ? 25 : m50 (p[1]))));
    }
    Delay::State delayState {};
    if (type == FX_Delay)
    {
        const int amount = m50 (p[1]);
        delayState.delayFeedbackAmount = amount == 0 ? 0 : getFinalParameterValueLinear (kNeutralDelayFeedback, cableToLinearParamShortcut (finalStandard (amount)));
        delayState.userDelayRate = getFinalParameterValueExp (paramNeutralValues[GLOBAL_DELAY_RATE], cableToExpParamShortcut (finalStandard (m50 (p[0]))));
        const auto se = kSync[std::clamp (mode, 0, 14)];
        I.delay.syncLevel = static_cast<SyncLevel> (se.level);
        I.delay.syncType = se.type == 1 ? SYNC_TYPE_TRIPLET : (se.type == 2 ? SYNC_TYPE_DOTTED : SYNC_TYPE_EVEN);
        if (I.delay.syncLevel == SYNC_LEVEL_NONE) delayState.userDelayRate = (int32_t) std::min (2147483647.0, delayState.userDelayRate * rateScale);
        I.delay.pingPong = opt; I.delay.analog = opt2;
    }
    if (type == FX_Reverb)
    {
        const int model = std::clamp (mode, 0, 2);
        if (model != I.lastReverbModel) { I.lastReverbModel = model; I.reverb.setModel (static_cast<deluge::dsp::Reverb::Model> (model)); }
        I.reverb.setRoomSize (m50 (p[0]) / 50.f); I.reverb.setDamping (m50 (p[1]) / 50.f); I.reverb.setWidth (m50 (p[2]) / 50.f);
        I.reverb.setHPF (m50 (p[3]) / 50.f); I.reverb.setLPF (m50 (p[4]) / 50.f);
        const int32_t vol = (0x20000000 >> 15) * (0x20000000 >> 14);   // AudioEngine: reverb output volume, centred
        I.reverb.setPanLevels (vol, vol);
    }
    int32_t bass = 0, treble = 0, bassF = 0, trebleF = 0, srr = -2147483648, crush = -2147483648;
    if (type == FX_BassTreble)
    {
        bass = finalPan (m50 (p[0]) - 25); treble = finalPan (m50 (p[1]) - 25);
        bassF = finalStandard (m50 (p[2])); trebleF = finalStandard (m50 (p[3]));
    }
    if (type == FX_LoFi)
    {
        if (m50 (p[0]) > 0) srr = finalStandard (m50 (p[0]));
        if (m50 (p[1]) > 0) crush = finalStandard (m50 (p[1]));
    }
    if (type == FX_Compressor)
    {
        I.compressor.setThreshold (finalHalfPrecision (m50 (p[0]))); I.compressor.setRatio (finalHalfPrecision (m50 (p[1])));
        I.compressor.setAttack (finalHalfPrecision (m50 (p[2]))); I.compressor.setRelease (finalHalfPrecision (m50 (p[3])));
        I.compressor.setSidechain (finalHalfPrecision (m50 (p[4]))); I.compressor.setBlend (finalHalfPrecision (m50 (p[5])));
    }
    if (type == FX_Stutter)
    {
        if (! I.stuttering) up.params[UNPATCHED_STUTTER_RATE].value = finalStandard (m50 (p[0]));
        const bool want = opt || stutterGate;
        if (want && ! I.stuttering)
        {
            StutterConfig sc;
            sc.useSongStutter = false; sc.quantized = (mode & 1) == 0; sc.reversed = opt2; sc.pingPong = (mode & 2) != 0;
            if (I.stutterer.beginStutter (this, &I.params, sc, kMagnitude, timePerTickInverse) == Error::NONE) I.stuttering = true;
        }
        else if (! want && I.stuttering) { I.stutterer.endStutter (&I.params); I.stuttering = false; }
    }
    else if (I.stuttering) { I.stutterer.endStutter (&I.params); I.stuttering = false; }

    int32_t dummyReverb[SSI_TX_BUFFER_NUM_SAMPLES];
    AudioEngine::grainReverbBackdoor = dummyReverb;   // the grain's reverb send has no reverb to feed here

    // ---- render in Deluge-sized chunks ----
    constexpr float inv = 1.f / DelugeSlot::kScale;
    int pos = 0; float grMax = 0.f;
    while (pos < numSamples)
    {
        const int n = std::min ((int) SSI_TX_BUFFER_NUM_SAMPLES / 2, numSamples - pos);
        std::span<StereoSample> buffer { I.buf, (size_t) n };
        bool anySound = false;
        for (int k = 0; k < n; ++k)
        {
            I.buf[k].l = toQ (L[pos + k]); I.buf[k].r = toQ (R[pos + k]); I.dry[k] = I.buf[k];
            anySound = anySound || I.buf[k].l != 0 || I.buf[k].r != 0;
        }
        if (anySound) I.tailSamples = (int) (I.sr * 30.0); else I.tailSamples = std::max (0, I.tailSamples - n);
        const bool active = anySound || I.tailSamples > 0;
        int32_t postFXVolume = kNeutralVolume;
        AudioEngine::grainReverbBackdoorSize = n;
        float outGain = inv * level;
        bool wetDiff = false;                      // output = (processed - dry) for the wet-only effects

        switch (type)
        {
            case FX_Reverb:
            {
                std::span<int32_t> rin { I.reverbIn, (size_t) n };
                for (int k = 0; k < n; ++k) { I.reverbIn[k] = (I.buf[k].l >> 1) + (I.buf[k].r >> 1); I.buf[k] = StereoSample { 0, 0 }; }
                if (active) I.reverb.process (rin, buffer);
                outGain *= kReverbWetTrim[std::clamp (mode, 0, 2)];
            } break;
            case FX_Delay:
            {
                Delay::State st = delayState;
                I.delay.setupWorkingState (st, timePerTickInverse, anySound);
                if (st.doDelay) I.delay.process (buffer, st);
                wetDiff = true;
            } break;
            case FX_Grain:
                if (! I.grain) I.grain = std::make_unique<GranularProcessor>();
                I.grain->processGrainFX (buffer, modFXRate, modFXDepth, up.getValue (UNPATCHED_MOD_FX_OFFSET), up.getValue (UNPATCHED_MOD_FX_FEEDBACK),
                                         &postFXVolume, active, (float) bpm, 0);
                break;
            case FX_BassTreble: I.channel.processEQ (buffer, bass, treble, bassF, trebleF); break;
            case FX_LoFi:
                // the bit-crusher's steps are sized for the firmware's signal level (full scale near 2^28),
                // 32x above the level this host feeds the slot: scale up around it, or every setting crushes to silence
                for (auto& s : buffer) { s.l = (int32_t) std::clamp ((int64_t) s.l << 5, (int64_t) INT32_MIN, (int64_t) INT32_MAX); s.r = (int32_t) std::clamp ((int64_t) s.r << 5, (int64_t) INT32_MIN, (int64_t) INT32_MAX); }
                I.channel.processSRRAndBitcrushing (buffer, &postFXVolume, srr, crush);
                for (auto& s : buffer) { s.l >>= 5; s.r >>= 5; }
                break;
            case FX_Saturation:
            {
                const int clip = std::clamp ((int) std::lround (std::clamp (p[0], 0.f, 1.f) * 15.f), 0, 15);
                if (clip > 0)
                {
                    const int shift = clip >= 3 ? clip - 3 : 0;
                    for (auto& s : buffer)
                    {   // GlobalEffectableForClip::saturate (anti-aliased tanh)
                        s.l = getTanHAntialiased (s.l, &I.satWorking[0], 3 + clip) << shift;
                        s.r = getTanHAntialiased (s.r, &I.satWorking[1], 3 + clip) << shift;
                    }
                }
            } break;
            case FX_Compressor:
                I.compressor.render (buffer, ONE_Q31 >> 1, ONE_Q31 >> 1, (getFinalParameterValueVolume (134217728, cableToLinearParamShortcut (0)) >> 1) >> 3);
                grMax = std::max (grMax, I.compressor.gainReduction / 4.f);   // 6.2 fixed-point dB
                outGain = inv * kCompTrim;
                break;
            case FX_Stutter:
                if (I.stuttering) I.stutterer.processStutter (buffer, &I.params, kMagnitude, timePerTickInverse);
                break;
            default:
                if (modType != ModFXType::NONE && (m50 (p[1]) > 0 || type == FX_Flanger))
                    I.modfx.processModFX (buffer, modType, modFXRate, modFXDepth, &postFXVolume, &up, active);
                break;
        }

        // post-FX volume (ModControllableAudio::processReverbSendAndVolume): the mod FX and lo-fi lower it
        if (postFXVolume != kNeutralVolume)
        {
            const int32_t outVol = multiply_32x32_rshift32 (kNeutralVolume, postFXVolume) << 5;
            for (int k = 0; k < n; ++k)
            {
                I.buf[k].l = multiply_32x32_rshift32 (I.buf[k].l, outVol) << 5;
                I.buf[k].r = multiply_32x32_rshift32 (I.buf[k].r, outVol) << 5;
            }
        }

        if (type == FX_Reverb)
        {
            if (wetOnly) for (int k = 0; k < n; ++k) { L[pos + k] = fromQ (I.buf[k].l, outGain); R[pos + k] = fromQ (I.buf[k].r, outGain); }
            else for (int k = 0; k < n; ++k) { L[pos + k] += fromQ (I.buf[k].l, outGain); R[pos + k] += fromQ (I.buf[k].r, outGain); }
        }
        else if (wetDiff)
        {   // echoes only, scaled by Level; on the INSERT chain they go back over the dry signal
            for (int k = 0; k < n; ++k)
            {
                const float wl = fromQ (I.buf[k].l - I.dry[k].l, inv * level), wr = fromQ (I.buf[k].r - I.dry[k].r, inv * level);
                if (wetOnly) { L[pos + k] = wl; R[pos + k] = wr; } else { L[pos + k] += wl; R[pos + k] += wr; }
            }
        }
        else for (int k = 0; k < n; ++k) { L[pos + k] = fromQ (I.buf[k].l, outGain); R[pos + k] = fromQ (I.buf[k].r, outGain); }
        pos += n;
    }
    I.compGR = grMax;
}

// Echo time of the free-running Deluge delay is inversely proportional to its rate parameter; the reference is
// the echo measured at menu value 25 (CaosmoTest delaytimes).
float delugeDelayRateFor (float ms)
{
    using namespace deluge::modulation::params;
    constexpr double kMsAt25 = 371.6;     // measured: free-running echo at menu 25 (CaosmoTest delaytimes)
    auto rateOf = [] (double m)
    {
        const int a = (int) std::floor (m), b = std::min (50, a + 1); const double f = m - a;
        auto r = [] (int v) { return (double) getFinalParameterValueExp (paramNeutralValues[GLOBAL_DELAY_RATE], cableToExpParamShortcut (finalStandard (v))); };
        return std::exp (std::log (r (a)) * (1.0 - f) + std::log (r (b)) * f);
    };
    const double r25 = rateOf (25.0);
    double best = 25.0, bestErr = 1e30;
    for (double m = 0.0; m <= 50.0; m += 0.25)
    {
        const double t = kMsAt25 * r25 / rateOf (m);
        const double e = std::abs (std::log (t / std::max (1.0, (double) ms)));
        if (e < bestErr) { bestErr = e; best = m; }
    }
    return (float) best;
}
} // namespace cz
