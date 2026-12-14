# Caosmo 0.7 — Polyphonic Chaos Synth (VST3 Linux · Windows · macOS)

<img width="1428" height="885" alt="Captura de pantalla_2026-11-07_12-04-52" src="https://github.com/user-attachments/assets/7697db2b-5df2-47c7-a374-c2047aad66f1" />


Caosmo is a polyphonic synthesizer that plays no fixed waveforms and no samples. Each note starts a dynamical system, and what you hear is that system's trajectory, solved sample by sample. Oscillators that synchronise with each other, non-linear springs pushed to their limit, strange attractors, iterated maps, a chaotic electronic circuit, a chemical reaction on a ring of cells, a bowed string, a delay loop with memory and a map that meshes frequencies like the teeth of a gear. The result is an instrument that behaves more like a physical object than an oscillator. It has calm regions and turbulent regions, it responds differently depending on how you arrive at a setting, and it never sounds exactly the same twice.

Caosmo is a functional reimplementation of the concept described in the public documentation of Fragua by Pura Belia: a three-lane-per-note chaos synthesizer with twelve engines. All the code, names, interface, pre‐ sets and this manual are original; it contains no code or assets from Fragua. It is an independent work with no connection to Pura Belia.

What it offers:
- Up to 64 voices.
- Each note plays through 3 independent lanes.
- Engines: 17 chaotic and stochastic systems, plus None to switch a lane off.
- Per lane 2 sub-oscillators, analogue drift, a 14-type filter, an envelope with 4 modes (ADSR, Vactrol, LFO, VENV), a 5-band EQ with 4 snapshots and morph, drive with 5 flavours, 3 sends.
- 8 linkable LFOs, 4 drawable envelopes (VENV), 4 attractors of 12 types, 4 random trigger generators, 10 probability distributions (one drawable), a 24-route matrix, a drawable keytrack, 5 macros, MIDI learn and MPE.
- Master EQ with analyser, saturator, compressor with sidechain, width and a true-peak limiter. Effects 3 buses with 3 slots (12 effect types, 4 of them spectral) and the DELUGE FX rack with the effects from the open-source Synthstrom Audible Deluge firmware.
- 512 factory presets in 29 categories, with tags, favourites and search.
-Formats VST3 and a standalone application for Linux, Windows and macOS (universal).


## New in 0.7: 224 living presets

The factory bank grows from 288 to 512. The 224 new presets are organic sounds that are never quite still: many sit halfway between an acoustic instrument and a synthesizer.

- **Every preset moves on two time scales.** Micro-variation inside each note (analogue drift, slow random wander on the engine, vibrato that fades in, per-note randomness) and large variation over tens of seconds (looping drawn envelopes, very slow LFOs and attractors, and a master tilt EQ that drifts darker and brighter over a minute or so).
- **Strings (34):** solo violin, viola, cello and double bass, string quartet, chamber and symphonic strings, celli and basses, con sordino, sul ponticello, flautando, harmonics, tremolo, pizzicato, spiccato, col legno, divisi and quarter-tone clusters, swells, portamento, baroque consort, erhu, sympathetic strings and processed sections (granular, frozen, frequency-shifted, worn tape). The bowed string gets its bridge resonance from the lane EQ and a band of hair noise follows each note.
- **Hurdy-Gurdy (10):** zanfona and vielle with drones that stay on their own note whatever key you play (D, G, C and A tunings), the trompette buzz under the wheel hand (free or locked to the host), and processed versions (grains, shifted bourdons, echo, rust, a drone-only cathedral and a polyphonic gurdy that no real instrument could play).
- **Acoustic Hybrids (56):** flutes, reeds, brass, voices and choirs, mallets, plucked strings, keyboards and instruments from around the world (shakuhachi, ney, sheng, sitar, koto, oud, gamelan, kalimba, mbira, handpan, waterphone, singing bowl, didgeridoo...).
- **Organic Pads (28), Living Textures (30), Organic Keys (18), Organic Bass (16), Organic Leads (16), Organic Percussion (16).**
- Velocity, mod wheel and aftertouch are mapped on every preset, and the five macros are named for what they do.
- The bank generator gains an `audition` mode that renders any preset file to WAV for listening: `CaosmoTest audition presets/factory4.txt <dir> [filter] [hold seconds]`.

## New in 0.6: cleaner and consistent

- **Lane Drive without aliasing.** The five Drive flavours run at 4x oversampling, and the Wavefolder adds first-order ADAA. With a 1.76 kHz tone and Drive at 100 %, the energy off the harmonic series drops from -6 dB (Fold, Wavefolder) and -26 dB (Clip) to between -50 and -54 dB, the level of the clean signal. The oversampler adds a constant 27-sample latency, reported to the host.
- **Engine HQ for every engine that needs it.** Logistic/Henon, Lorenz Additive, Wave Grains, Bowed String, Mackey-Glass, Ecosystems and Membrane run at 2x below 64 kHz. Gray-Scott, the Per Sample map clock, the bow's loop filter and the drum's strike noise are now defined in real time, not per sample. Every engine now gives the same spectrum at 44.1, 48 and 96 kHz (under 1.3 dB, previously up to 5.4 dB).
- **Engine levels calibrated.** At their default settings all 17 engines sit at -15 dB (previously -9 to -19 dB). Sessions and user presets saved with an earlier version keep their old levels; the factory bank has been re-levelled.
- **About 20 % less CPU** (6-37 % depending on the engine) with bit-identical engine output: vectorised Gray-Scott, silent Kuramoto oscillators skipped, Sprott's feedback sine only when FB is on, cached Membrane and Lorenz Additive coefficients, cheaper Wave Grains inner loop, a faster exact floor and rounding. With Drive at 0 the lane takes a plain 27-sample delay instead of the oversampler.
- New `CaosmoTest` checks, run by CI on Linux: `levels`, `srcheck`, `drivealias`, `legacy`.

## New in 0.5: generators from SuperCollider

- Five new engines: **Gendy** (Xenakis' dynamic stochastic synthesis), **Maps** (Latoocarfian, Standard, Gingerbread, Cusp, Quad, LinCong, FBSine, Crackle, Logistic, Henon, iterated in time with the note), **Ecosystems** (FitzHugh-Nagumo, Brusselator, Oregonator, Lotka-Volterra, Arneodo-Coullet-Tresser, Spruce Budworm), **Noise** (white, pink, brown, gray, clip, Crackle, Dust) and **Membrane** (a bouncing ball on a modal drum, bar or bell).
- Logistic/Henon can now play in tune (note clock).
- Random triggers (Dust, Gauss, Coin, Lorenz, Clock) that can retrigger envelopes, restart LFOs or fire the stutter.
- LFO waves with memory: Brownian, Geo Brownian, Noise Ring, Markov.
- Friction and Spring filters; Henon, Latoocarfian, Standard, Gingerbread, FitzHugh, Lotka-Volterra and ACT attractors.
- Effects: Diffuse, Mag Noise, Rand Comb, Noise Synth, Wave Loss, Squiz.
- 32 new presets: Stochastic, Neurons & Maps, Bouncing Bodies.

Manuals: `docs/Caosmo-0.7-Manual-ES.pdf` and `docs/Caosmo-0.7-Manual-EN.pdf`.

<img width="1441" height="889" alt="Captura de pantalla_2026-11-07_12-06-15" src="https://github.com/user-attachments/assets/8b36aa4a-bb97-4d28-bcd5-0d6f56ada6d8" />

## Licencia

Caosmo se distribuye bajo la **GNU GPL v3 o posterior** (`LICENSE`). Es obligatorio porque incluye código GPL-3.0 del firmware del Synthstrom Audible Deluge (`Source/deluge/`, con su `COPYING`, la procedencia y los avisos de terceros: Freeverb de dominio público y la reverb de Mutable Instruments bajo licencia MIT).

Los generadores de la 0.5 son reimplementaciones de UGens de SuperCollider (GPL v2 o posterior, compatible con GPL v3): Gendy1 (Nick Collins, a partir de Xenakis), los ChaosGen y PV_ del núcleo, SLUGens (Nick Collins), MCLDUGens (Dan Stowell), ChaosUGens (Till Bovermann) y BhobUGens. Créditos en `Source/EnginesX.h`.

JUCE 8 se usa bajo su opción AGPLv3, compatible con GPLv3: la sección 13 de ambas licencias permite combinarlas.

Si distribuyes binarios, tienes que ofrecer también el código fuente completo bajo la misma licencia. La licencia comercial de JUCE no te exime de esto mientras el plugin incluya los efectos del Deluge.
