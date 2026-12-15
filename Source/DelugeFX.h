// Caosmo — effects from the Synthstrom Audible Deluge firmware, one per FX slot.
//
// Copyright (C) 2026 Eloy Platas
//
// This file drives effects taken from the Synthstrom Audible Deluge firmware
// (https://github.com/SynthstromAudible/DelugeFirmware), which is licensed under the GNU General Public
// License v3 or later. Because it links that code, this file is also distributed under the GNU GPL v3 or later.
// See Source/deluge/COPYING and Source/deluge/README.md.
//
// 0.8: the DELUGE FX rack is gone. Each Deluge effect is an FX slot type, and any slot of the three send buses or
// the INSERT chain can run one. The effects still run in the Deluge's own 32-bit fixed-point domain and every
// control is converted with the firmware's formulas (menu value -> parameter value -> final value), so "25" on a
// Caosmo knob means what 25 means on the Deluge.
#pragma once
#include <cstdint>
#include <memory>

namespace cz
{
class DelugeSlot
{
public:
    DelugeSlot();
    ~DelugeSlot();
    void prepare (double sampleRate);
    void reset();
    // In place, any block size. type: an FxType of the Deluge group. p: the slot's 6 knobs (0..1). wetOnly: the
    // slot is on a send bus, so Reverb and Delay return only their echoes; on the INSERT chain they are mixed back
    // over the dry signal. stutterGate: a trigger generator asks the Stutter slots to stutter.
    void process (float* left, float* right, int numSamples, int type, const float* p, int mode, bool opt, bool opt2,
                  bool wetOnly, double bpm, bool stutterGate);
    float compressorReduction() const;   // for the meter, in dB

    // Fixed-point scale: the Deluge writes (sample << 8) to its 24-bit codec, so 1.0f full scale == 2^23 internally.
    static constexpr float kScale = 8388608.f;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// Deluge delay RATE menu value (0..50, fractional) whose free-running echo is closest to `ms`
float delugeDelayRateFor (float ms);
} // namespace cz
