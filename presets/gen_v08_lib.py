"""Building blocks for the Caosmo 0.8 designed presets: engine voicings, envelopes, FX signatures, motion recipes."""
import re
from collections import OrderedDict
from gen_v08 import Preset, NLFO, NVENV, NATTR, NTRIG

# ------------------------------------------------------------------ engine voicings: key -> (engine, params, motor names)
# motors: the first six parameters of the engine, in order (matrix "Motor n")
MOTORS = {
    'Kuramoto': ['k', 'spread', 'nosc'], 'Duffing': ['gamma', 'delta', 'omega', 'stiff', 'fb'], 'Sprott': ['chaos', 'damp', 'omega', 'fb'],
    'Lorenz+Rossler': ['lor', 'ros', 'sigma', 'c'], 'Logistic/Henon': ['morph', 'r', 'a', 'b', 'bright', 'drift'], 'Chua': ['alpha', 'beta', 'omega'],
    'Gray-Scott': ['f', 'k', 'drift', 'bpf', 'q'], 'Lorenz_Additive': ['chaos', 'dens', 'smooth', 'drive'],
    'Wave_Grains': ['x', 'y', 'pwm', 'fold', 'size', 'ratio'], 'Bowed_String': ['press', 'speed', 'pos', 'loss', 'rasp', 'bright'],
    'Mackey-Glass': ['drive', 'speed', 'tap', 'loss', 'sharp', 'bright'], 'Circle_Map': ['lock', 'ratio', 'bias', 'slew', 'tongue', 'shape'],
    'Gendy': ['ascale', 'dscale', 'apar', 'dpar', 'spread', 'points'], 'Maps': ['oct', 'a', 'b', 'c', 'd', 'smooth'],
    'Ecosystems': ['p1', 'p2', 'force', 'speed', 'kick', 'drive'], 'Noise': ['tone', 'dens', 'chaos', 'stereo', 'bpf', 'q'],
    'Membrane': ['gravity', 'bloss', 'height', 'scatter', 'decay', 'strike'],
}
INERT = {'Lorenz+Rossler', 'Gray-Scott', 'Noise'}   # no pitch of their own: they get Sub 2 or a key-tracked band-pass

V = {
    # Kuramoto
    'kur_glass':  ('Kuramoto', dict(k=12, spread=0.3, nosc=10, ratio='Harmonic', out='Coherent')),
    'kur_swarm':  ('Kuramoto', dict(k=2.2, spread=0.85, nosc=12, ratio='Random', out='Mean')),
    'kur_golden': ('Kuramoto', dict(k=6, spread=0.5, nosc=8, ratio='Golden', out='Mean')),
    'kur_bell':   ('Kuramoto', dict(k=8.5, spread=0.65, nosc=9, ratio='Asymmetric', out='Coherent')),
    'kur_linear': ('Kuramoto', dict(k=4, spread=0.4, nosc=6, ratio='Linear', out='Mean')),
    # Duffing
    'duf_reed':   ('Duffing', dict(gamma=0.25, delta=0.15, omega=1, stiff=1.2, fb=0, out='Position', drive='Sine')),
    'duf_leap':   ('Duffing', dict(gamma=0.75, delta=0.08, omega=1.5, stiff=2, fb=0.3, out='Blend', drive='Square')),
    'duf_noise':  ('Duffing', dict(gamma=0.5, delta=0.3, omega=1, stiff=1.6, fb=0.1, out='Velocity', drive='Noise')),
    'duf_saw':    ('Duffing', dict(gamma=0.55, delta=0.12, omega=0.5, stiff=1.4, fb=0.15, out='Velocity', drive='Saw')),
    'duf_tri':    ('Duffing', dict(gamma=0.4, delta=0.2, omega=2, stiff=0.9, fb=0.05, out='Position', drive='Triangle')),
    # Sprott
    'spr_smooth': ('Sprott', dict(chaos=0.5, damp=1.3, omega=1, fb=0, out='X')),
    'spr_turb':   ('Sprott', dict(chaos=2.4, damp=0.7, omega=1, fb=0.3, out='Blend')),
    'spr_mid':    ('Sprott', dict(chaos=1.2, damp=1.0, omega=2, fb=0.1, out='Y')),
    # Lorenz+Rossler (pitch-inert)
    'lr_lorenz':  ('Lorenz+Rossler', dict(lor=1, ros=0.2, sigma=14, c=5.7, lorout='Z', rosout='X')),
    'lr_rossler': ('Lorenz+Rossler', dict(lor=0.2, ros=1, sigma=10, c=6.5, lorout='X', rosout='Blend')),
    'lr_mix':     ('Lorenz+Rossler', dict(lor=0.7, ros=0.7, sigma=8, c=4.8, lorout='Blend', rosout='Y')),
    # Logistic / Henon
    'map_grain':  ('Logistic/Henon', dict(morph=0.3, r=3.9, a=1.4, b=0.3, bright=0.2, drift=0.6, clock='Per_Sample')),
    'map_tone':   ('Logistic/Henon', dict(morph=0.25, r=3.82, a=1.2, b=0.2, bright=0.6, drift=0.3, iter=3, clock='Note_Cubic')),
    'map_henon':  ('Logistic/Henon', dict(morph=1, r=3.7, a=1.35, b=0.3, bright=0.4, drift=0.5, iter=2, clock='Note_Linear')),
    'map_step':   ('Logistic/Henon', dict(morph=0.6, r=3.93, a=1.1, b=0.25, bright=0, drift=0.2, iter=4, clock='Note_Step')),
    # Chua
    'chua_scroll': ('Chua', dict(alpha=10.4, beta=15, omega=3.5)),
    'chua_crunch': ('Chua', dict(alpha=10.9, beta=14, omega=7)),
    'chua_soft':   ('Chua', dict(alpha=9, beta=16.5, omega=1.75)),
    # Gray-Scott (pitch-inert)
    'gs_cells':   ('Gray-Scott', dict(f=0.034, k=0.062, drift=0.6, bpf=0.75, q=8)),
    'gs_crackle': ('Gray-Scott', dict(f=0.028, k=0.058, drift=0.9, bpf=0, q=4)),
    # Lorenz Additive
    'spec_choir': ('Lorenz_Additive', dict(chaos=0.7, dens=32, smooth=0.8, drive=0.6)),
    'spec_storm': ('Lorenz_Additive', dict(chaos=1.8, dens=24, smooth=0.1, drive=1.4)),
    'spec_thin':  ('Lorenz_Additive', dict(chaos=1.0, dens=8, smooth=0.5, drive=0.8)),
    # Wave Grains
    'wg_cloud':   ('Wave_Grains', dict(x=0.3, y=0.4, size=400, count=10, spray=0.9, scatter=0.6, shape=0.2, crate=0.2, camx=0.5, camy=0.4)),
    'wg_buzz':    ('Wave_Grains', dict(x=0.8, y=0.7, size=40, count=4, fold=0.5, spray=0.3, scatter=0.2, crate=2, camf=0.4)),
    'wg_formant': ('Wave_Grains', dict(x=0.2, y=0.6, ratio=3, size=120, count=6, spray=0.5, crate=0.6, camx=0.3)),
    'wg_reverse': ('Wave_Grains', dict(x=0.5, y=0.2, size=700, count=8, rev='On', spray=0.8, scatter=0.7, crate=0.1)),
    'wg_frozen':  ('Wave_Grains', dict(x=0.6, y=0.3, size=250, count=12, gmode='Frozen', spray=1, scatter=0.9, jitter=0.3, crate=0.05)),
    # Bowed String
    'bow_cello':  ('Bowed_String', dict(press=0.55, speed=0.45, pos=0.2, loss=0.35, rasp=0.2, bright=0.45, stiff=0, body=0.7, note='Free')),
    'bow_scratch': ('Bowed_String', dict(press=0.85, speed=0.6, pos=0.08, loss=0.5, rasp=0.8, bright=0.75, stiff=0.3, body=0.3, note='Free')),
    'bow_flaut':  ('Bowed_String', dict(press=0.3, speed=0.35, pos=0.45, loss=0.25, rasp=0.05, bright=0.2, stiff=0, body=0.6, note='Free')),
    'bow_metal':  ('Bowed_String', dict(press=0.6, speed=0.5, pos=0.3, loss=0.2, rasp=0.3, bright=0.8, stiff=0.7, body=0.2, note='Retrig')),
    # Mackey-Glass
    'mg_tuned':   ('Mackey-Glass', dict(drive=0.45, speed=0.35, tap=0.3, loss=0.8, sharp=0.15, bright=0.5, curve='Tuned', octave='Fixed', note='Free')),
    'mg_sharp':   ('Mackey-Glass', dict(drive=0.6, speed=0.4, tap=0.6, loss=0.7, sharp=0.7, bright=0.6, crackle=0.1, curve='Classic', octave='Free', note='Free')),
    'mg_crackle': ('Mackey-Glass', dict(drive=0.5, speed=0.25, tap=0.2, loss=0.9, sharp=0.35, bright=0.4, crackle=0.55, curve='Tuned', octave='Free', note='Free')),
    # Circle Map
    'cm_lock':    ('Circle_Map', dict(lock=0.3, ratio=0.5, bias=0.5, slew=0.4, tongue=0.1, shape=0.3, couple=0.3, note='Free')),
    'cm_gear':    ('Circle_Map', dict(lock=0.55, ratio=0.7, bias=0.45, slew=0.5, tongue=0.4, shape=0.6, slave=1.5, couple=0.6, note='Free')),
    'cm_slip':    ('Circle_Map', dict(lock=0.85, ratio=0.62, bias=0.6, slew=0.7, tongue=0.6, shape=0.15, slave=0.75, couple=0.8, note='Free')),
    # Gendy
    'gen_cauchy': ('Gendy', dict(ascale=0.3, dscale=0.12, points=12, spread=3, adist='Cauchy', ddist='Cauchy', interp='Linear')),
    'gen_wild':   ('Gendy', dict(ascale=0.8, dscale=0.5, points=8, spread=12, adist='Logist', ddist='Expon', interp='Linear', stereo=0.6)),
    'gen_sine':   ('Gendy', dict(ascale=0.2, dscale=0.05, points=24, spread=1, adist='Sinus', ddist='Arcsine', interp='Cubic', stereo=0.4)),
    # Maps
    'mz_lato':    ('Maps', dict(map='Latoocarfian', a=0.6, b=0.4, c=0.5, d=0.5, oct=3, smooth=0.2)),
    'mz_standard': ('Maps', dict(map='Standard', a=0.35, oct=2, smooth=0.4)),
    'mz_ginger':  ('Maps', dict(map='Gingerbread', a=0.55, b=0.45, oct=3, smooth=0.1)),
    'mz_fbsine':  ('Maps', dict(map='FBSine', a=0.4, b=0.6, c=0.5, d=0.3, oct=3, smooth=0.3)),
    'mz_crackle': ('Maps', dict(map='Crackle', a=0.7, oct=4, smooth=0)),
    'mz_lincong': ('Maps', dict(map='LinCong', a=0.45, b=0.3, c=0.6, oct=2, interp='Step', smooth=0)),
    'mz_cusp':    ('Maps', dict(map='Cusp', a=0.5, b=0.5, oct=3, smooth=0.5)),
    # Ecosystems
    'eco_fitz':   ('Ecosystems', dict(model='FitzHugh-Nagumo', p1=0.55, p2=0.4, drive=0.3, out='X')),
    'eco_bruss':  ('Ecosystems', dict(model='Brusselator', p1=0.5, p2=0.6, force=0.2, drive=0.4, out='Blend')),
    'eco_oreg':   ('Ecosystems', dict(model='Oregonator', p1=0.45, p2=0.5, kick=0.2, drive=0.35, out='Y')),
    'eco_lotka':  ('Ecosystems', dict(model='Lotka-Volterra', p1=0.5, p2=0.5, force=0.3, drive=0.3, out='X')),
    'eco_act':    ('Ecosystems', dict(model='Arneodo-Coullet-Tresser', p1=0.6, p2=0.3, drive=0.4, out='Blend')),
    'eco_bud':    ('Ecosystems', dict(model='Spruce_Budworm', p1=0.4, p2=0.6, force=0.4, kick=0.3, drive=0.3, out='X')),
    # Noise (pitch-inert)
    'nz_pink':    ('Noise', dict(type='Pink', tone=0.1, stereo=0.6, bpf=0.85, q=8)),
    'nz_dust':    ('Noise', dict(type='Dust2', dens=60, stereo=0.9, bpf=0.4, q=12)),
    'nz_crackle': ('Noise', dict(type='Crackle', chaos=1.95, stereo=0.7, bpf=0.6, q=6)),
    'nz_brown':   ('Noise', dict(type='Brown', tone=-0.3, stereo=0.5, bpf=0.7, q=4)),
    'nz_gray':    ('Noise', dict(type='Gray', tone=0.4, stereo=0.8, bpf=0.9, q=20, clock='Note_Smooth')),
    # Membrane
    'mb_drum':    ('Membrane', dict(body='Circle_Membrane', gravity=8, bloss=0.35, height=0.5, decay=0.6, strike=0.5, modes=10)),
    'mb_bar':     ('Membrane', dict(body='Free_Bar', gravity=4, bloss=0.25, height=0.7, decay=1.5, strike=0.3, modes=8)),
    'mb_bell':    ('Membrane', dict(body='Bell', gravity=2, bloss=0.15, height=0.9, decay=3.5, strike=0.6, modes=12)),
    'mb_square':  ('Membrane', dict(body='Square_Membrane', gravity=20, bloss=0.6, height=0.3, scatter=0.4, decay=0.3, strike=0.8, modes=14)),
}

def motor(voicing_or_engine, key):
    eng = V[voicing_or_engine][0] if voicing_or_engine in V else voicing_or_engine
    return 'Motor %d' % (MOTORS[eng].index(key) + 1)

# ------------------------------------------------------------------ envelopes
ENV = {
    'pad':     dict(eatt=1800, edec=2000, esus=0.85, erel=3500),
    'swell':   dict(eatt=4500, edec=3000, esus=0.9, erel=6000, ecatt='Exp'),
    'bloom':   dict(eatt=900, edec=2500, esus=0.7, erel=4500, ecatt='Log'),
    'drone':   dict(eatt=2500, edec=1000, esus=1.0, erel=7000),
    'lead':    dict(eatt=15, edec=600, esus=0.8, erel=350),
    'pluck':   dict(eatt=2, edec=700, esus=0.0, erel=600, esub='One-Shot', ecdec='Exp'),
    'keys':    dict(eatt=3, edec=1800, esus=0.25, erel=900, ecdec='Exp'),
    'bass':    dict(eatt=4, edec=450, esus=0.6, erel=250),
    'perc':    dict(eatt=0.5, edec=220, esus=0, erel=180, esub='One-Shot', ecdec='Exp'),
    'vactrol': dict(emode='Vactrol', vrf=40, vff=350, vrs=500, vfs=2500, vmix=0.6, vmem=0.5, vshape=0.4, vdrift=0.2),
    'vac_slow': dict(emode='Vactrol', vrf=200, vff=900, vrs=1500, vfs=5000, vmix=0.75, vmem=0.6, vshape=0.3, vdrift=0.3),
    'reverse': dict(eatt=3000, edec=50, esus=1.0, erel=80, ecatt='Exp'),
}

# ------------------------------------------------------------------ builder
class B:
    """A preset under construction, with allocators for modulators and routes."""
    def __init__(self, name, cat, tags, desc):
        self.p = Preset(name, cat, tags, desc)
        self.n = {'LFO': 0, 'VENV': 0, 'ATTR': 0, 'TRIG': 0}
        self.voicing = {}

    def g(self, **kv):
        for k, v in kv.items(): self.p.set('G', k, v)
        return self

    def lane(self, l, voicing, env='pad', pitch=0, level=0, ftype=None, cut=None, res=None, **kv):
        eng, params = V[voicing]
        h = 'L%d' % l
        self.p.set(h, 'engine', eng)
        for k, v in params.items(): self.p.set(h, 'e.' + k, v)
        for k, v in ENV[env].items(): self.p.set(h, k, v)
        if pitch: self.p.set(h, 'pitch', pitch)
        if level: self.p.set(h, 'level', level)
        if ftype: self.p.set(h, 'ftype', ftype)
        if cut: self.p.set(h, 'cut', cut)
        if res is not None: self.p.set(h, 'res', res)
        if eng in INERT and 'sub2lev' not in kv and eng != 'Noise' and not (eng == 'Gray-Scott' and params.get('bpf', 0) > 0.3):
            kv.setdefault('sub2lev', 0.5)
        for k, v in kv.items():
            if k.startswith('e_'): self.p.set(h, 'e.' + k[2:], v)
            else: self.p.set(h, k, v)
        self.voicing[l] = voicing
        return self

    def m(self, l, key):          # "L1 Motor n" for an engine parameter of lane l
        return 'L%d %s' % (l, motor(self.voicing[l], key))

    def alloc(self, kind, **kv):
        lim = {'LFO': NLFO, 'VENV': NVENV, 'ATTR': NATTR, 'TRIG': NTRIG}[kind]
        self.n[kind] += 1
        assert self.n[kind] <= lim, (self.p.name, kind)
        i = self.n[kind]
        shape = kv.pop('shape', None)
        # a factory shape brings its own sustain points (most have none to loop): set the shape first, then the
        # points, and make a Sustain-Loop VENV loop the whole shape unless the design gives its own points
        if shape is not None: self.p.set('VENV%d' % i, 'shape', shape)
        if kind == 'VENV' and kv.get('mode') == 'Sustain-Loop' and 'pd' not in kv: kv.update(pa=0, pd=0, ps=1)
        for k, v in kv.items(): self.p.set('%s%d' % (kind, i), k, v)
        return {'LFO': 'LFO %d', 'VENV': 'VENV %d', 'ATTR': 'Attractor %d', 'TRIG': 'Trig %d'}[kind] % i

    def lfo(self, **kv): return self.alloc('LFO', **kv)
    def venv(self, **kv): return self.alloc('VENV', **kv)
    def attr(self, **kv): return self.alloc('ATTR', **kv)
    def trig(self, **kv): return self.alloc('TRIG', **kv)

    def route(self, src, dst, amt, **ex):
        # a lane Level spans -60..+12 dB, so a route amount is 72 dB per unit: the designs write level moves as
        # rough gains (0.35 = "a lot"), scaled here to about 25 dB per unit (0.35 = about 6 dB)
        if re.fullmatch(r'L\d Level', dst): amt *= 0.35
        self.p.mod(src, dst, round(amt, 3), **ex)
        return self

    def fx(self, head, **kv):
        for k, v in kv.items(): self.p.set(head, k, v)
        return self

    def macros(self, *targets):
        """Five macros: (destination, amount) each; named by what they do in the description of the design."""
        assert len(targets) == 5
        for i, (d, a) in enumerate(targets): self.route('Macro %d' % (i + 1), d, a)
        return self

    def done(self):
        assert len(self.p.mods) <= 16, (self.p.name, len(self.p.mods))
        return self.p

# ------------------------------------------------------------------ FX signatures (Deluge effects marked D)
def fx(b, sig, send=(-9, -60, -60)):
    """Applies an FX signature. send: lane sends (dB) to buses A, B, C for every active lane."""
    S = {
        'hall':        [('FXA1', dict(type='Reverb', mode='Mutable', p1=0.88, p2=0.45, p5=0.75, p6=0.8))],
        'cathedral':   [('FXA1', dict(type='Reverb', mode='Mutable', p1=0.97, p2=0.3, p4=0.15, p6=0.85))],
        'plate':       [('FXA1', dict(type='Reverb', mode='Freeverb', p1=0.62, p2=0.25, p6=0.75))],
        'room':        [('FXA1', dict(type='Reverb', mode='Digital', p1=0.42, p2=0.55, p6=0.7))],
        'chorus_hall': [('FXA1', dict(type='Chorus', p1=0.35, p2=0.6, p4=0.5, p6=1)), ('FXA2', dict(type='Reverb', mode='Mutable', p1=0.85, p6=0.8))],
        'dimension':   [('FXI1', dict(type='Dimension', p1=0.4, p2=0.5, p4=0.4, p6=0.75)), ('FXA1', dict(type='Reverb', mode='Digital', p1=0.6, p6=0.7))],
        'analog_echo': [('FXB1', dict(type='Delay', mode='1/8D', p2=0.5, p6=0.7, opt2=1)), ('FXA1', dict(type='Reverb', mode='Freeverb', p1=0.7, p6=0.7))],
        'pingpong':    [('FXB1', dict(type='Delay', mode='1/4T', p2=0.45, p6=0.65, opt=1)), ('FXA1', dict(type='Reverb', mode='Mutable', p1=0.75, p6=0.7))],
        'free_echo':   [('FXB1', dict(type='Delay', mode='Free', p1=0.62, p2=0.55, p6=0.7, opt2=1)), ('FXA1', dict(type='Reverb', mode='Digital', p1=0.55, p6=0.6))],
        'grain':       [('FXB1', dict(type='Grain', p1=0.45, p2=1, p3=0.6, p4=0.35, p6=0.75)), ('FXB2', dict(type='Reverb', mode='Mutable', p1=0.9, p6=0.8))],
        'grain_dry':   [('FXB1', dict(type='Grain', p1=0.7, p2=1, p3=0.3, p4=0.6, p6=0.8))],
        'shift':       [('FXA1', dict(type='Freq_Shift', p1=0.56, p2=0.45, p3=0.7)), ('FXA2', dict(type='Reverb', mode='Digital', p1=0.75, p6=0.75))],
        'shift_down':  [('FXA1', dict(type='Freq_Shift', p1=0.38, p2=0.6, p3=0.7)), ('FXA2', dict(type='Reverb', mode='Mutable', p1=0.8, p6=0.75))],
        'phaser':      [('FXI1', dict(type='Phaser', p1=0.25, p2=0.6, p3=0.5, p6=1)), ('FXB1', dict(type='Delay', mode='1/4', p2=0.35, p6=0.55)), ('FXA1', dict(type='Reverb', mode='Freeverb', p1=0.6, p6=0.6))],
        'warble':      [('FXI1', dict(type='Warble', p1=0.3, p2=0.45, p3=0.15, p4=0.5, p6=0.6)), ('FXA1', dict(type='Reverb', mode='Freeverb', p1=0.7, p6=0.7))],
        'lofi':        [('FXI1', dict(type='Lo-Fi', p1=0.35, p2=0.25, p6=0.9)), ('FXA1', dict(type='Reverb', mode='Digital', p1=0.5, p6=0.65))],
        'howl':        [('FXA1', dict(type='Howl', p1=0.45, p2=0.4, p3=0.5, p4=0.2, p5=0.4)), ('FXA2', dict(type='Reverb', mode='Mutable', p1=0.85, p6=0.75))],
        'diffuse':     [('FXA1', dict(type='Diffuse', p1=0.7, p2=0.15, p3=0.8)), ('FXA2', dict(type='Reverb', mode='Mutable', p1=0.92, p6=0.85))],
        'randcomb':    [('FXA1', dict(type='Rand_Comb', p1=0.35, p2=0.2, p3=0.4, p4=0.8)), ('FXB1', dict(type='Delay', mode='1/8', p2=0.5, p6=0.6, opt=1))],
        'stutter':     [('FXI1', dict(type='Stutter', p1=0.5, p6=1, mode='Quantised')), ('FXA1', dict(type='Reverb', mode='Digital', p1=0.5, p6=0.6))],
        'flanger':     [('FXI1', dict(type='Flanger', p1=0.2, p3=0.65, p6=0.7)), ('FXA1', dict(type='Reverb', mode='Freeverb', p1=0.65, p6=0.65))],
        'squiz':       [('FXB1', dict(type='Squiz', p1=0.25, p2=0.3, p3=0.7)), ('FXB2', dict(type='Delay', mode='1/16', p2=0.4, p6=0.6))],
        'magnoise':    [('FXA1', dict(type='Mag_Noise', p1=0.6, p2=0.5, p3=0.8)), ('FXA2', dict(type='Reverb', mode='Freeverb', p1=0.8, p6=0.75))],
        'ring':        [('FXA1', dict(type='Ring_Mod', p1=0.55, p2=0.7)), ('FXB1', dict(type='Delay', mode='1/8T', p2=0.4, p6=0.55, opt=1))],
        'noisesynth':  [('FXA1', dict(type='Noise_Synth', p1=0.35, p2=0.4, p3=0.9)), ('FXA2', dict(type='Reverb', mode='Mutable', p1=0.9, p6=0.8))],
        'waveloss':    [('FXB1', dict(type='Wave_Loss', p1=0.35, p2=0.25, p3=0.8)), ('FXB2', dict(type='Delay', mode='1/8', p2=0.45, p6=0.6))],
        'saturate':    [('FXI1', dict(type='Saturation', p1=0.3, p6=0.45)), ('FXA1', dict(type='Reverb', mode='Digital', p1=0.45, p6=0.6))],
        'glue':        [('FXI1', dict(type='Compressor', p1=0.6, p2=0.45, p3=0.3, p4=0.5, p6=0.8)), ('FXA1', dict(type='Reverb', mode='Freeverb', p1=0.55, p6=0.6))],
        'bt_dark':     [('FXI1', dict(type='Bass/Treble', p1=0.62, p2=0.36)), ('FXA1', dict(type='Reverb', mode='Mutable', p1=0.8, p6=0.75))],
        'stereo_chorus': [('FXA1', dict(type='Stereo_Chorus', p1=0.3, p2=0.55, p4=0.6, p6=1)), ('FXA2', dict(type='Reverb', mode='Freeverb', p1=0.7, p6=0.7))],
        'dry':         [],
    }[sig]
    for head, kv in S:
        b.fx(head, **kv)
    for l in b.voicing:
        if send[0] > -60: b.p.set('L%d' % l, 'fx1', send[0])
        if send[1] > -60: b.p.set('L%d' % l, 'fx2', send[1])
        if send[2] > -60: b.p.set('L%d' % l, 'fx3', send[2])
    if not any(h.startswith('FXA') for h, _ in S):    # bus A slot 1 defaults to a reverb: empty it if the signature does not use A
        b.fx('FXA1', type='Empty')
    if not any(h.startswith('FXB') for h, _ in S):
        b.fx('FXB1', type='Empty')
    return b
