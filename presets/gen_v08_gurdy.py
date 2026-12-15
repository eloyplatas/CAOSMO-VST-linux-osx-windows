"""Caosmo 0.8: the Hurdy-Gurdy family, rewritten.

A hurdy-gurdy is three things at once, and every patch here models all three on the three lanes:
  L1  the chanterelle, the melody string stopped by the keys (Bowed String, mono and legato: tangent slides);
  L2  the bourdon, a drone that stays on its own note whatever key you play (with Sub 1 as the lower bourdon);
  L3  the trompette, a drone on the buzzing bridge (the "chien"): a bright, rasping string through a clipped
      band-pass whose level is pulsed by the wheel hand ("coup de poignet").
Fixed drones: the keytrack curve KEY_FIXED and a Keytrack > Pitch route of -1 cancel the played note on a lane,
so that lane's Pitch sets the drone as (MIDI note - 64).

What makes them evolve (each patch uses a different combination):
  - the wheel: a phrase-length VENV, synced to the host, turns the crank harder and softer (bow speed and pressure),
    so the instrument swells over 4 to 16 bars like a player shaping a tune;
  - the buzz: the trompette pulse is tempo-locked (eighths, triplets, swung), its depth follows the same phrase,
    and a coin-flip trigger adds the player's extra coups as ornaments;
  - the hands: slow Perlin / Brownian movement of bow position and pressure, never quite the same twice;
  - the drones: an attractor colours the bourdon over tens of seconds (EQ, brightness, the room).
"""
from gen_v08_lib import B, fx

KEY_FIXED = 'KEY 0,-0.8889;1,0.875'
def drone(midi): return midi - 64
C = 'Hurdy-Gurdy'
P = []

def gurdy(name, tags, desc):
    b = B(name, C, tags, desc)
    b.g(voices=1, legato=1, glide=14)
    b.p.extra.append(KEY_FIXED)
    return b

def chanterelle(b, press=0.7, speed=0.6, pos=0.12, rasp=0.45, bright=0.65, body=0.55, nasal=1300, **kv):
    a = dict(cut=10000, res=0.05, driftp='Subtle',
           e_press=press, e_speed=speed, e_pos=pos, e_loss=0.3, e_rasp=rasp, e_bright=bright, e_stiff=0.15, e_body=body,
           eatt=35, edec=400, esus=0.95, erel=260, hpf=150, lsf=200, lsg=-2, mf=nasal, mg=5, mq=1.4, hsf=6500, hsg=3)
    a.update(kv); b.lane(1, 'bow_cello', 'lead', **a)

def bourdon(b, midi, level=-5, sub=0.0, bright=0.45, cut=5500, **kv):
    b.lane(2, 'bow_cello', 'drone', pitch=drone(midi), level=level, cut=cut,
           e_press=0.6, e_speed=0.55, e_pos=0.15, e_loss=0.35, e_rasp=0.35, e_bright=bright, e_stiff=0.1, e_body=0.6,
           eatt=70, edec=400, esus=1.0, erel=420, lsf=120, lsg=2, mf=700, mg=2, driftp='Subtle', **kv)
    if sub: b.p.set('L2', 'sub1lev', sub)
    b.route('Keytrack', 'L2 Pitch', -1.0)

def trompette(b, midi, level=-9, cut=1900, drive=0.4, **kv):
    b.lane(3, 'bow_scratch', 'drone', pitch=drone(midi), level=level, ftype='BPF', cut=cut, res=0.3, drive=drive, dflav='Clip',
           e_press=0.75, e_speed=0.6, e_pos=0.08, e_loss=0.3, e_rasp=0.85, e_bright=0.75, e_stiff=0.2, e_body=0.3,
           eatt=60, edec=400, esus=1.0, erel=320, **kv)
    b.route('Keytrack', 'L3 Pitch', -1.0)

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Zanfona de Santiago', 'Solo;Drone;Bowed;Folk;Rhythmic', 'A Galician zanfona in D for a muiñeira: chanterelle on the keys, bourdons on D2 and A2, the trompette coups in triplets; over sixteen bars the wheel is cranked into a crest and eased back, and the player throws in extra coups.')
chanterelle(b)
bourdon(b, 38, sub=0.0)
trompette(b, 45)
buzz = b.lfo(sync='Host', div='1/8T', wave='Pulse', skew=0.3)                                   # one coup per triplet eighth
b.route(buzz, 'L3 Level', 0.35).route(buzz, b.m(3, 'rasp'), 0.2)
wheel = b.venv(sync='Host', div='4_bars', mode='Sustain-Loop', voicing='Global', shape=87, time=16)  # 16-bar arc (4 bars x Time scale via div)
b.route(wheel, b.m(1, 'speed'), 0.3).route(wheel, 'LFO1 Level', 0.35).route(wheel, b.m(1, 'bright'), 0.2)
coup = b.trig(mode='Coin', sync='Host', div='1/8T', prob=0.3, shape='Decay', len=110)
b.route(coup, 'L3 Level', 0.25)
hand = b.lfo(wave='Perlin', rate=0.35); b.route(hand, b.m(1, 'pos'), 0.06)
ldv = b.attr(type='Lotka-Volterra', rate=0.07, smooth=0.6); b.route(ldv, 'L2 Cutoff', -0.2)
b.route('Aftertouch', b.m(1, 'press'), 0.25)
fx(b, 'cathedral', (-12, -60, -60)); b.p.set('L3', 'fx1', -14)
b.macros(('L3 Level', 0.4), ('Trig1 Prob', 0.5), (b.m(1, 'rasp'), 0.35), ('L1 FX1 Send', 0.4), ('L2 Level', 0.4)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Vielle à Roue en Sol', 'Solo;Drone;Bowed;Folk', 'A French vielle in G for a bourrée: drones on G2 and D3, a light trompette that strikes on the beat, a chamber; the player leans on the wheel every second bar and the chanterelle brightens on the long notes.')
chanterelle(b, bright=0.75, rasp=0.35, nasal=1180)
bourdon(b, 43, level=-6, sub=0.25)
trompette(b, 50, level=-12, cut=2100, drive=0.3)
buzz = b.lfo(sync='Host', div='1/4', wave='Pulse', skew=0.22)
b.route(buzz, 'L3 Level', 0.3)
lean = b.venv(sync='Host', div='2_bars', mode='Sustain-Loop', voicing='Global', shape=86)
b.route(lean, b.m(1, 'press'), 0.2).route(lean, b.m(2, 'speed'), 0.25).route(lean, b.m(1, 'speed'), 0.2)
bloom = b.venv(time=3, mode='Sustain', voicing='Poly', shape=7)                                   # long notes open up
b.route(bloom, b.m(1, 'bright'), 0.25)
hand = b.lfo(wave='Brownian', rate=0.5, skew=0.25); b.route(hand, 'L1 Fine', 0.03)
air = b.attr(type='Rossler', rate=0.04, smooth=0.7); b.route(air, 'L1 FX1 Send', 0.25)
b.route('Mod Wheel', 'L3 Level', 0.35).route('Velocity', b.m(1, 'rasp'), 0.2)
fx(b, 'plate', (-11, -60, -60))
b.macros((b.m(1, 'bright'), 0.35), ('LFO1 Level', 0.5), (b.m(1, 'pos'), 0.3), ('L1 FX1 Send', 0.4), ('L2 Sub1 Lev', 0.4)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Gurdy Dance', 'Solo;Drone;Bowed;Rhythmic;Folk', 'An an dro in D: the trompette locked to the host in swung eighths, a dotted-eighth echo in the room; the dance builds over eight bars, the coups getting heavier until the wheel hand lets go.')
chanterelle(b, speed=0.65, rasp=0.5)
bourdon(b, 38, level=-6)
trompette(b, 50, level=-8, cut=1800, drive=0.5)
swing = b.venv(sync='Host', div='1_bar', mode='Sustain-Loop', voicing='Global', shape=27)       # swung eighth coups
b.route(swing, 'L3 Level', 0.4).route(swing, b.m(3, 'rasp'), 0.2)
build = b.lfo(sync='Host', div='8_bars', wave='Saw_Up')
b.route(build, 'VENV1 Level', 0.3).route(build, b.m(1, 'speed'), 0.4).route(build, 'L1 FX2 Send', 0.3).route(build, b.m(1, 'bright'), 0.4).route(build, b.m(2, 'press'), 0.3)
coup = b.trig(mode='Coin', sync='Host', div='1/16', prob=0.18, shape='Decay', len=70); b.route(coup, 'L3 Level', 0.2)
b.route('Aftertouch', b.m(1, 'press'), 0.25)
fx(b, 'room', (-14, -18, -60)); b.fx('FXB1', type='Delay', mode='1/8D', p2=0.3, p6=0.45)
b.macros(('VENV1 Level', 0.4), ('Trig1 Prob', 0.5), (b.m(1, 'rasp'), 0.35), ('L1 FX2 Send', 0.4), ('L2 Level', 0.4)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Drehleier Nacht', 'Solo;Drone;Bowed;Dark;Folk', 'A German Drehleier at night in C minor: a slow, heavy wheel, bourdons on C2 and G2, a trompette that only speaks now and then; a Lorenz attractor turns the crank faster and slower over minutes, an analog echo in the dark.')
chanterelle(b, press=0.6, speed=0.42, bright=0.45, rasp=0.3, nasal=900)
bourdon(b, 36, level=-4, sub=0.3, bright=0.35, cut=3500)
trompette(b, 43, level=-11, cut=1500, drive=0.35)
sparse = b.trig(mode='Dust', rate=0.6, shape='Decay', len=900, prob=0.7)
b.route(sparse, 'L3 Level', 0.4).route(sparse, b.m(3, 'rasp'), 0.2)
crank = b.attr(type='Lorenz', rate=0.025, smooth=0.7)
b.route(crank, b.m(1, 'speed'), 0.15).route(crank, b.m(2, 'speed'), 0.12).route(crank, 'Trig1 Rate', 0.3)
hand = b.lfo(wave='Perlin', rate=0.25); b.route(hand, b.m(1, 'pos'), 0.05)
b.route('Mod Wheel', 'Trig1 Rate', 0.5).route('Aftertouch', b.m(1, 'press'), 0.25)
fx(b, 'analog_echo', (-12, -16, -60)); b.fx('FXI1', type='Bass/Treble', p1=0.6, p2=0.38)
b.macros(('Trig1 Rate', 0.5), (b.m(1, 'speed'), 0.3), ('L1 Cutoff', -0.3), ('L1 FX2 Send', 0.4), ('L2 Sub1 Lev', 0.4)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Gurdy in the Grain', 'Drone;Bowed;Processed;Evolving', 'The chanterelle dry and close, the bourdons sent into a Deluge grain cloud that thickens and thins over a 32-second Lorenz shape, the trompette pulse scattering into it.')
chanterelle(b)
bourdon(b, 38, level=-4, sub=0.2)
trompette(b, 45, level=-10)
buzz = b.lfo(wave='Pulse', rate=6.8, skew=0.3); b.route(buzz, 'L3 Level', 0.3)
cloud = b.venv(time=32, mode='Sustain-Loop', voicing='Global', shape=90)
b.route(cloud, 'FX B1 P3', 0.4).route(cloud, 'L2 FX2 Send', 0.35).route(cloud, 'FX B1 P1', -0.2)
hand = b.lfo(wave='Brownian', rate=0.3, skew=0.3); b.route(hand, b.m(1, 'press'), 0.06)
b.route('Mod Wheel', 'FX B1 P4', 0.4).route('Aftertouch', b.m(1, 'rasp'), 0.3)
fx(b, 'grain', (-60, -6, -60)); b.p.set('L1', 'fx2', -24); b.p.set('L3', 'fx2', -10)
b.fx('FXA1', type='Reverb', mode='Digital', p1=0.45, p6=0.5); b.p.set('L1', 'fx1', -14)
b.macros(('FX B1 P3', 0.4), ('L2 FX2 Send', 0.4), ('FX B1 P4', 0.4), ('L3 Level', 0.4), ('L1 FX1 Send', 0.4)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Shifted Bourdon', 'Drone;Bowed;Processed;Metallic', 'A zanfona whose bourdons pass through a frequency shifter: an attractor slides the shift so the drones bend into bells and back, while the chanterelle stays in tune above them.')
chanterelle(b, bright=0.7)
bourdon(b, 38, level=-5)
trompette(b, 45, level=-11)
buzz = b.lfo(sync='Host', div='1/8', wave='Pulse', skew=0.3); b.route(buzz, 'L3 Level', 0.3)
bend = b.attr(type='Rossler', rate=0.05, smooth=0.6); b.route(bend, 'FX B1 P1', 0.06).route(bend, 'FX B1 P2', 0.25)
breathe = b.venv(sync='Host', div='4_bars', mode='Sustain-Loop', voicing='Global', shape=82); b.route(breathe, 'L2 FX2 Send', 0.35)
b.route('Mod Wheel', 'FX B1 P1', 0.08).route('Aftertouch', b.m(1, 'press'), 0.25)
fx(b, 'hall', (-12, -60, -60))
b.fx('FXB1', type='Freq_Shift', p1=0.53, p2=0.35, p3=0.7); b.p.set('L2', 'fx2', -8); b.p.set('L3', 'fx2', -14)
b.macros(('FX B1 P1', 0.06), ('L2 FX2 Send', 0.4), ('FX B1 P2', 0.4), ('L1 FX1 Send', 0.4), ('LFO1 Level', 0.5)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Rusted Wheel', 'Solo;Drone;Bowed;Gritty;Folk', 'An old instrument with a worn wheel: the chanterelle drifts out of tune and back, crackle squeaks under the trompette, a tape warble and a little bitcrush; the rust gets worse over each phrase.')
chanterelle(b, rasp=0.6, bright=0.55)
bourdon(b, 40, level=-6, bright=0.35)                                       # E2: a gurdy tuned to E
b.lane(3, 'nz_crackle', 'drone', pitch=drone(52), level=-14, hpf=1200, e_chaos=1.92)
b.route('Keytrack', 'L3 Pitch', -1.0)
wobble = b.lfo(wave='Brownian', rate=0.25, skew=0.3); b.route(wobble, 'L1 Fine', 0.08)
squeak = b.lfo(wave='Pulse', rate=1.4, skew=0.15); b.route(squeak, 'L3 Level', 0.4)
rust = b.venv(sync='Host', div='4_bars', mode='Sustain-Loop', voicing='Global', shape=12)
b.route(rust, 'FX I1 P2', 0.3).route(rust, 'L1 Cutoff', -0.3).route(rust, b.m(1, 'speed'), -0.25)
b.route('Mod Wheel', 'FX I1 P1', 0.4).route('Aftertouch', b.m(1, 'press'), 0.25)
fx(b, 'warble', (-12, -60, -60)); b.fx('FXI2', type='Lo-Fi', p1=0.1, p2=0.2, p6=1)
b.macros(('LFO1 Level', 0.5), ('L3 Level', 0.4), ('FX I1 P2', 0.4), ('L1 FX1 Send', 0.4), ('FX I2 P2', 0.4)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Cathedral Drones', 'Drone;Bowed;Evolving', 'Only the drones, for a bed under anything: bourdons on D2 and A2, a trompette on D3; a two-minute tide turns the wheel, and the buzz comes and goes with it in the cathedral.')
b.lane(1, 'bow_cello', 'drone', pitch=drone(57), level=-8, cut=6000, e_press=0.6, e_speed=0.5, e_pos=0.14, e_rasp=0.3, e_bright=0.55, driftp='Subtle')
b.route('Keytrack', 'L1 Pitch', -1.0)
bourdon(b, 38, level=-4, sub=0.25)
trompette(b, 50, level=-12)
tide = b.lfo(wave='Sine', rate=0.0085)                                      # about two minutes
b.route(tide, b.m(1, 'speed'), 0.15).route(tide, b.m(2, 'speed'), 0.12).route(tide, 'L3 Level', 0.3)
buzz = b.lfo(wave='Pulse', rate=5.5, skew=0.3); b.route(buzz, 'L3 Level', 0.2)
glow = b.attr(type='Lotka-Volterra', rate=0.03, smooth=0.7); b.route(glow, 'L1 Level', 0.25).route(glow, 'L2 Cutoff', 0.2)
b.route('Mod Wheel', 'LFO2 Level', 0.5)
fx(b, 'cathedral', (-9, -60, -60))
b.macros(('LFO1 Rate', 0.5), ('LFO2 Level', 0.5), ('L1 Level', 0.4), ('L1 FX1 Send', 0.4), ('L2 Sub1 Lev', 0.4)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy('Polyphonic Gurdy', 'Keys;Drone;Bowed;Processed', 'A gurdy no one could play: chords on the chanterelle, drones fixed underneath, a phaser turning slowly; the wheel speeds up over eight bars and slows down over the next eight.')
b.g(voices=8, legato=0, glide=0)
chanterelle(b, press=0.6, rasp=0.3, bright=0.6)
bourdon(b, 38, level=-12)
trompette(b, 45, level=-18, drive=0.3)
buzz = b.lfo(sync='Host', div='1/8', wave='Pulse', skew=0.3); b.route(buzz, 'L3 Level', 0.25)
wheel = b.lfo(sync='Host', div='8_bars', wave='Triangle'); b.route(wheel, b.m(1, 'speed'), 0.3).route(wheel, 'FX I1 P1', 0.2).route(wheel, b.m(2, 'speed'), 0.2)
b.route('Note Random', b.m(1, 'pos'), 0.08).route('Velocity', b.m(1, 'press'), 0.2).route('Mod Wheel', 'L3 Level', 0.3)
fx(b, 'phaser', (-12, -16, -60))
b.macros((b.m(1, 'bright'), 0.35), ('LFO1 Level', 0.5), ('FX I1 P2', 0.4), ('L1 FX1 Send', 0.4), ('L2 Level', 0.4)); P.append(b.done())

# ---------------------------------------------------------------------------------------------------------------------
b = gurdy("Gurdy d'Amore", 'Solo;Drone;Bowed;Glassy', 'A gurdy with sympathetic strings: a comb filter tuned to the drones rings under the chanterelle, the howling resonator answers the bourdon, and the two bourdons beat slowly against each other.')
chanterelle(b, bright=0.6, rasp=0.35, ftype='Comb', cut=147, res=0.45)        # comb at D3: the sympathetic set
bourdon(b, 38, level=-6)
b.lane(3, 'bow_flaut', 'drone', pitch=drone(50), level=-10, cut=4000, fine=6)
b.route('Keytrack', 'L3 Pitch', -1.0)
beat = b.lfo(wave='Sine', rate=0.05); b.route(beat, 'L3 Fine', 0.06)
ring = b.venv(sync='Host', div='4_bars', mode='Sustain-Loop', voicing='Global', shape=81); b.route(ring, 'L1 Res', 0.25).route(ring, 'FX A1 P2', 0.25)
hand = b.lfo(wave='Perlin', rate=0.3); b.route(hand, b.m(1, 'pos'), 0.05)
b.route('Mod Wheel', 'L1 Res', 0.3).route('Aftertouch', b.m(1, 'press'), 0.25)
fx(b, 'howl', (-14, -60, -60)); b.fx('FXA1', p1=0.4, p2=0.36, p3=0.6, p4=0.15, p5=0.4)
b.macros(('L1 Res', 0.35), ('FX A1 P2', 0.4), (b.m(1, 'rasp'), 0.35), ('L1 FX1 Send', 0.4), ('L3 Level', 0.4)); P.append(b.done())

def build():
    assert len(P) == 10
    return P
