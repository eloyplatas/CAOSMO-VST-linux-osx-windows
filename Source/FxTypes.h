// Caosmo — FX slot types (shared by the parameter catalogue and the Deluge effect slots; no JUCE here)
#pragma once

namespace cz
{
constexpr int kFxParams = 6;          // knobs per FX slot; the last one is Level for every effect that has one

// Effect types of the FX slots (0.8). The DELUGE FX rack is gone: its effects are slot types now, and where
// Caosmo had an effect of its own doing the same job (reverb, delay, granular) the Deluge one replaced it.
enum FxType
{
    FX_Empty,
    // effects from the Synthstrom Audible Deluge firmware (GPL-3.0)
    FX_Reverb, FX_Delay, FX_Grain, FX_Chorus, FX_StereoChorus, FX_Flanger, FX_Phaser, FX_Warble, FX_Dimension,
    FX_BassTreble, FX_LoFi, FX_Saturation, FX_Compressor, FX_Stutter,
    // Caosmo's own
    FX_FreqShift, FX_Howl, FX_RingMod, FX_Diffuse, FX_MagNoise, FX_RandComb, FX_NoiseSynth, FX_WaveLoss, FX_Squiz,
    FX_Count
};
} // namespace cz
