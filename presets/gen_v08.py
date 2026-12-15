#!/usr/bin/env python3
"""Caosmo 0.8 factory bank.

Reads the 0.7 sources in presets/v07/ and writes presets/factory.txt, factory2.txt, factory3.txt and factory4.txt,
which `CaosmoTest genpresets` compiles (and levels) into factory_presets.xml.

  - The 0.7 "Organic ..." families and Acoustic Hybrids are gone.
  - Hand-made presets (factory.txt, factory3.txt, Strings and Living Textures) are converted to the 0.8 layout:
    4 LFOs, 2 VENVs, 4 attractors, 2 triggers, at most 16 routes (macros included), and the 0.8 FX slots, where
    the Deluge reverb, delay and grain replace Caosmo's own.
  - The 128 presets of the experimental bank were 8 templates copied 16 times; they are rebuilt here from 128
    distinct designs (gen_v08_designs.py).
  - The Hurdy-Gurdy family is rewritten (gen_v08_gurdy.py).
  - Every preset gets musical long-term motion where it had none (evolve()).
Run from the repository root:  python3 presets/gen_v08.py
"""
import math, os, re, sys, random
from collections import OrderedDict

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'v07')
sys.path.insert(0, HERE)

DROP_CATS = {'Acoustic Hybrids'}
NLFO, NVENV, NATTR, NTRIG, NSLOTS, NMACRO = 4, 2, 4, 2, 16, 5

# ----------------------------------------------------------------------------------------------- model
class Preset:
    def __init__(self, name, cat, tags, desc):
        self.name, self.cat, self.desc = name, cat, desc
        self.tags = [t for t in tags.split(';') if t]
        self.heads = OrderedDict()        # head -> OrderedDict(key -> value), in first-seen order
        self.mods = []                    # [src, dst, amt, extra-dict]
        self.extra = []                   # KEY / DIST lines
        self.source = ''

    def set(self, head, key, val):
        self.heads.setdefault(head, OrderedDict())
        d = self.heads[head]
        if key == 'engine' and key in d and d[key] != val:   # a new engine: its old e.* keys are meaningless
            for k in [k for k in d if k.startswith('e.')]: del d[k]
        d[key] = val

    def get(self, head, key, default=None):
        return self.heads.get(head, {}).get(key, default)

    def mod(self, src, dst, amt, **extra):
        self.mods.append([src, dst, float(amt), dict(extra)])

    def lines(self):
        out = []
        for h, kv in self.heads.items():
            if not kv: continue
            items = list(kv.items())
            if h[0] == 'L' and h[1:].isdigit():            # engine first, then its e.* keys
                items.sort(key=lambda it: 0 if it[0] == 'engine' else (1 if it[0].startswith('e.') else 2))
            out.append(h + ' ' + ' '.join('%s=%s' % (k, fmt(v)) for k, v in items))
        out += self.extra
        for s, d, a, ex in self.mods:
            out.append('MOD %s > %s : %.3f%s' % (s, d, a, ''.join(' %s=%s' % (k, fmt(v)) for k, v in ex.items())))
        return out

    def uses_macro(self): return any(m[0].startswith('Macro') for m in self.mods)
    def route_budget(self): return NSLOTS - (0 if self.uses_macro() else NMACRO)

def fmt(v):
    if isinstance(v, float):
        s = ('%.4f' % v).rstrip('0').rstrip('.')
        return s if s not in ('', '-0') else '0'
    return str(v)

def num(v):
    try: return float(v)
    except Exception: return None

def parse(path):
    out, cur = [], None
    for raw in open(path, encoding='utf-8'):
        line = raw.strip()
        if not line or line.startswith('#'): continue
        if line.startswith('@'):
            parts = [p.strip() for p in line[1:].split('|')]
            cur = Preset(parts[0], parts[1], parts[2], parts[3]); cur.source = os.path.basename(path); out.append(cur); continue
        if cur is None: continue
        head = line.split()[0]
        if head == 'MOD':
            body = line[3:].strip()
            src = body.split('>')[0].strip(); rest = body.split('>', 1)[1]
            dst = rest.split(':')[0].strip(); toks = rest.split(':', 1)[1].split()
            cur.mod(src, dst, float(toks[0]), **{t.split('=')[0]: t.split('=')[1] for t in toks[1:]})
        elif head in ('KEY', 'DIST'):
            cur.extra.append(line)
        else:
            for t in line.split()[1:]:
                k, v = t.split('=', 1)
                cur.set(head, k, v)
    return out

# ----------------------------------------------------------------------------------------------- 0.7 -> 0.8
OLD_FX = {'Reverb', 'Delay', 'Granular', 'Freq_Shift', 'Howl', 'Ring_Mod', 'Diffuse', 'Mag_Noise', 'Rand_Comb', 'Noise_Synth', 'Wave_Loss', 'Squiz'}

def delay_rate_for(ms):
    """Deluge delay RATE menu value (0..50) for an echo of `ms` (measured: 371.6 ms at 25, x0.801 per step)."""
    return max(0.0, min(50.0, 25.0 - math.log(max(ms, 1.0) / 371.6) / 0.2218))

def convert_fx(p):
    """0.7 FX slots -> 0.8 types; returns {(bus, slot): {old knob: new knob}} for the FX routes."""
    kmaps = {}
    for h in list(p.heads):
        m = re.fullmatch(r'FX([ABC])([123])', h)
        if not m: continue
        kv = p.heads[h]; t = kv.get('type')
        if t is None: continue
        op = {i: num(kv.get('p%d' % i)) for i in range(1, 6)}
        new = OrderedDict(); km = {}
        if t == 'Reverb':
            size = op[1] if op[1] is not None else 0.6; damp = op[2] if op[2] is not None else 0.5
            modv = op[4] if op[4] is not None else 0.4; lvl = op[5] if op[5] is not None else 0.8
            model = 'Mutable' if (modv > 0.55 or size > 0.86) else ('Digital' if size < 0.6 else 'Freeverb')
            new.update(type='Reverb', mode=model, p1=round(size, 3), p2=round(damp, 3), p3=1.0, p4=0.0, p5=round(1 - 0.5 * damp, 3), p6=round(lvl, 3))
            km = {1: 1, 2: 2, 5: 6}
        elif t == 'Delay':
            tm = op[1] if op[1] is not None else 0.75; fb = op[2] if op[2] is not None else 0.5
            wob = op[4] if op[4] is not None else 0.5; lvl = op[5] if op[5] is not None else 0.8
            new.update(type='Delay', mode='Free', p1=round(delay_rate_for(2000 ** tm) / 50, 3), p2=round(min(1, fb * 0.98), 3), p6=round(min(1, lvl * 1.35), 3))
            if kv.get('opt') in ('1', 'on', 'On'): new['opt'] = 1
            if wob > 0.35: new['opt2'] = 1
            km = {2: 2, 5: 6}
        elif t == 'Granular':
            size = op[1] if op[1] is not None else 0.5; dens = op[2] if op[2] is not None else 0.5
            sc = op[3] if op[3] is not None else 0.4; pit = op[4] if op[4] is not None else 0.5; lvl = op[5] if op[5] is not None else 0.8
            new.update(type='Grain', p1=round(max(0, min(1, 0.85 - 0.6 * size)), 3), p2=1.0, p3=round(dens, 3),
                       p4=round(min(1, abs(pit - 0.5) * 2 + 0.3 * sc), 3), p6=round(lvl, 3))
            km = {2: 3, 5: 6}
        else:
            new['type'] = t
            for i in range(1, 6):
                if op[i] is not None: new['p%d' % i] = op[i]
            if 'opt' in kv: new['opt'] = kv['opt']
            km = {i: i for i in range(1, 6)}
        if 'on' in kv: new['on'] = kv['on']
        p.heads[h] = new
        kmaps[(m.group(1), int(m.group(2)))] = km
    # FX routes follow their knob
    keep = []
    for mo in p.mods:
        m = re.fullmatch(r'FX ([ABC])([123]) P([1-5])', mo[1])
        if m:
            km = kmaps.get((m.group(1), int(m.group(2))), {i: i for i in range(1, 6)})
            k = km.get(int(m.group(3)))
            if k is None: continue
            mo[1] = 'FX %s%s P%d' % (m.group(1), m.group(2), k)
        keep.append(mo)
    p.mods = keep

def convert_deluge(p):
    g = p.heads.get('G', {})
    dl = {k[3:]: v for k, v in g.items() if k.startswith('dl_')}
    for k in [k for k in g if k.startswith('dl_')]: del g[k]
    if dl.get('on') not in ('1', 'on'): return
    slot = 1
    mt = dl.get('modtype')
    if mt and mt != 'Off':
        typ = {'Stereo_Chorus': 'Stereo_Chorus'}.get(mt, mt)
        d = OrderedDict(type=typ, p1=round(float(dl.get('modrate', 25)) / 50, 3), p2=round(float(dl.get('moddepth', 25)) / 50, 3), p6=1.0)
        if typ != 'Grain': d['p3'] = round(float(dl.get('modfb', 0)) / 50, 3); d['p4'] = round(float(dl.get('modoff', 25)) / 50, 3)
        p.heads['FXI%d' % slot] = d; slot += 1
    if float(dl.get('rvbamt', 0)) > 0 and slot <= 3:
        p.heads['FXI%d' % slot] = OrderedDict(type='Reverb', mode=['Freeverb', 'Mutable', 'Digital'][int(float(dl.get('rvbmodel', 0)))],
                                              p1=float(dl.get('rvbroom', 25)) / 50, p6=round(float(dl['rvbamt']) / 50, 3)); slot += 1

KINDS = (('LFO', 'LFO', 'LFO', NLFO), ('VENV', 'VENV', 'VENV', NVENV), ('ATTR', 'Attractor', 'Attr', NATTR), ('TRIG', 'Trig', 'Trig', NTRIG))

def used_modules(p, head, srcname, dstname):
    used = set()
    for s, d, a, ex in p.mods:
        m = re.fullmatch(srcname + r' (\d)', s)
        if m: used.add(int(m.group(1)))
    if head == 'VENV':
        for l in (1, 2, 3):
            if p.get('L%d' % l, 'emode') == 'VENV':
                ev = p.get('L%d' % l, 'evsrc', 'VENV_1'); used.add(int(ev.split('_')[-1]))
    if head == 'TRIG':
        for h, kv in p.heads.items():
            m = re.fullmatch(r'TRIG(\d)', h)
            if m and kv.get('action', 'None') != 'None': used.add(int(m.group(1)))
    if head == 'LFO':                                           # LINK followers of a used leader
        for h, kv in p.heads.items():
            m = re.fullmatch(r'LFO(\d)', h)
            if m and 'link' in kv:
                i = int(m.group(1)); span = {'Off': 1, 'Dual': 2, 'Quad': 4, 'Oct': 8}[kv['link']]
                if any(j in used for j in range(i, i + span)): used.update(range(i, i + span))
    return used

def pack(used, n):
    m = {}; taken = set()
    for i in sorted(used):
        if i <= n: m[i] = i; taken.add(i)
    for i in sorted(used):
        if i > n:
            free = [j for j in range(1, n + 1) if j not in taken]
            if free: m[i] = free[0]; taken.add(free[0])
    return m

def rename_module(name, pre, m):
    """'LFO 6' / 'LFO6 Rate' -> renumbered; None if dropped; unchanged if no module number."""
    mm = re.fullmatch(pre + r'( ?)(\d)(.*)', name)
    if not mm: return name
    i = int(mm.group(2))
    if i not in m: return None
    return pre + mm.group(1) + str(m[i]) + mm.group(3)

def convert_modules(p):
    for head, srcname, dstname, n in KINDS:
        used = used_modules(p, head, srcname, dstname)
        m = pack(used, n)
        # module parameter blocks
        blocks = {int(h[len(head):]): kv for h, kv in p.heads.items() if re.fullmatch(head + r'\d', h)}
        for h in [h for h in p.heads if re.fullmatch(head + r'\d', h)]: del p.heads[h]
        for old, kv in sorted(blocks.items()):
            if old in m: p.heads[head + str(m[old])] = kv
        mods = []
        for mo in p.mods:
            s = rename_module(mo[0], srcname, m); d = rename_module(mo[1], dstname, m)
            if s is None or d is None: continue
            mo[0], mo[1] = s, d; mods.append(mo)
        p.mods = mods
        if head == 'VENV':
            for l in (1, 2, 3):
                ev = p.get('L%d' % l, 'evsrc')
                if ev:
                    i = int(ev.split('_')[-1]); p.heads['L%d' % l]['evsrc'] = 'VENV_%d' % m.get(i, 1)
        if head == 'LFO':
            for h in list(p.heads):
                mm = re.fullmatch(r'LFO(\d)', h)
                if not mm: continue
                kv = p.heads[h]; i = int(mm.group(1))
                if 'link' in kv:
                    if i % 2 == 0: del kv['link']; kv.pop('linkrel', None)
                    else:
                        allowed = ['Off', 'Dual', 'Quad'] if i == 1 else ['Off', 'Dual']
                        if kv['link'] not in allowed: kv['link'] = allowed[-1]

ESSENTIAL = ('Keytrack', 'Pitch')
def route_weight(mo):
    s, d, a, ex = mo
    if s == 'Keytrack' and d.endswith('Pitch'): return 1e9          # fixed-pitch drones
    w = abs(a)
    if d.endswith('Pitch') or d.endswith('Fine'): w *= 25
    if s.startswith('Macro'): w += 10
    return w

def fit_routes(p):
    budget = p.route_budget()
    if len(p.mods) <= budget: return 0
    order = sorted(range(len(p.mods)), key=lambda i: -route_weight(p.mods[i]))
    keep = set(order[:budget]); dropped = len(p.mods) - budget
    p.mods = [m for i, m in enumerate(p.mods) if i in keep]
    return dropped

def convert(p):
    convert_deluge(p)
    convert_fx(p)
    convert_modules(p)
    return fit_routes(p)

# ----------------------------------------------------------------------------------------------- long-term motion
def has_slow_motion(p):
    """True if something moves the sound over several seconds (period >= ~6 s) on a timbral destination."""
    slow = set()
    for h, kv in p.heads.items():
        if re.fullmatch(r'LFO\d', h):
            r = num(kv.get('rate', 1)) or 1
            div = kv.get('div', '1/4')
            if (kv.get('sync') == 'Host' and div in ('1_bar', '2_bars', '4_bars', '8_bars')) or (kv.get('sync') != 'Host' and r <= 0.17):
                slow.add('LFO ' + h[3:])
        if re.fullmatch(r'ATTR\d', h):
            if (num(kv.get('rate', 0.5)) or 0.5) <= 0.25: slow.add('Attractor ' + h[4:])
        if re.fullmatch(r'VENV\d', h):
            if (num(kv.get('time', 2)) or 2) >= 5 or kv.get('sync') == 'Host': slow.add('VENV ' + h[4:])
    for s, d, a, ex in p.mods:
        if s in slow and abs(a) > 0.04 and not d.startswith(('LFO', 'VENV', 'Attr', 'Trig')): return True
    return False

def free_index(p, head, n):
    for i in range(1, n + 1):
        if head + str(i) not in p.heads and not any(m[0] == {'LFO': 'LFO ', 'ATTR': 'Attractor ', 'VENV': 'VENV '}[head] + str(i) for m in p.mods):
            return i
    return None

def lane_targets(p):
    """(lane, motor-number) pairs that exist, most important first."""
    out = []
    for l in (1, 2, 3):
        e = p.get('L%d' % l, 'engine')
        if e and e != 'None': out.append(l)
    return out or [1]

def evolve(p, rng):
    """Adds one layer of slow, musical motion if the preset has none: a phrase-length movement of the timbre."""
    if has_slow_motion(p): return False
    budget = p.route_budget() - len(p.mods)
    if budget < 2: return False
    lanes = lane_targets(p)
    rhythmic = any(t in p.tags for t in ('Sequence', 'Rhythmic', 'Pulsing'))
    short = any(t in p.tags for t in ('Pluck', 'Percussive', 'Keys'))
    i = free_index(p, 'LFO', NLFO)
    if i is not None:
        if rhythmic:   # moves with the phrase: whole bars, so the change lands on downbeats
            p.heads['LFO%d' % i] = OrderedDict(sync='Host', div=rng.choice(['4_bars', '8_bars']), wave=rng.choice(['Sine', 'Triangle']), mode='Global')
        else:
            p.heads['LFO%d' % i] = OrderedDict(wave=rng.choice(['Perlin', 'Brownian', 'Random_Smooth']), rate=round(rng.uniform(0.025, 0.09), 3), mode='Global')
            if p.heads['LFO%d' % i]['wave'] == 'Brownian': p.heads['LFO%d' % i]['skew'] = 0.25
        src = 'LFO %d' % i
    else:
        j = free_index(p, 'ATTR', NATTR)
        if j is None: return False
        p.heads['ATTR%d' % j] = OrderedDict(type=rng.choice(['Lorenz', 'Rossler', 'Lotka-Volterra', 'FitzHugh']), rate=round(rng.uniform(0.03, 0.12), 3), smooth=0.6, out='X')
        src = 'Attractor %d' % j
    l = lanes[0]
    if short:
        p.mod(src, 'L%d Env Dec' % l, round(rng.uniform(0.12, 0.2), 3))
    else:
        p.mod(src, 'L%d Motor 1' % l, round(rng.choice([-1, 1]) * rng.uniform(0.12, 0.22), 3))
    p.mod(src, 'L%d Cutoff' % (lanes[-1]), round(rng.choice([-1, 1]) * rng.uniform(0.08, 0.15), 3))
    return True

# ----------------------------------------------------------------------------------------------- bank
def write(path, title, presets):
    with open(path, 'w', encoding='utf-8') as f:
        f.write('# %s\n' % title)
        f.write('# Lines: @ Name | Category | Tags | Description; L<n>/G/LFO<n>/VENV<n>/ATTR<n>/TRIG<n>/FX<bus><slot>/FX<bus> key=value; MOD src > dst : amount\n')
        for p in presets:
            f.write('\n@ %s | %s | %s | %s\n' % (p.name, p.cat, ';'.join(p.tags), p.desc))
            for l in p.lines(): f.write(l + '\n')

def main():
    report = []
    def keep(p): return not (p.cat.startswith('Organic') or p.cat in DROP_CATS)
    bank1 = [p for p in parse(os.path.join(SRC, 'factory.txt')) if keep(p)]
    bank3 = [p for p in parse(os.path.join(SRC, 'factory3.txt')) if keep(p)]
    bank4 = [p for p in parse(os.path.join(SRC, 'factory4.txt')) if keep(p) and p.cat != 'Hurdy-Gurdy']
    for p in bank1:   # self-oscillating by design: the howl level sets the patch level, which the leveller cannot reach
        if p.name == 'Magnetosphere': p.set('FXA1', 'p5', 0.22)
    for p in bank4:   # names shared with bank 1 in 0.7
        p.name = {'Murmuration': 'Starling Murmuration', 'Rain on Tin': 'Tin Roof Rain'}.get(p.name, p.name)
    rng = random.Random(808)
    for p in bank1 + bank3 + bank4:
        dropped = convert(p)
        added = evolve(p, rng)
        if dropped or added: report.append('%-28s %-16s routes dropped %d, motion added %s' % (p.name, p.cat, dropped, added))
    import gen_v08_designs, gen_v08_gurdy
    bank2 = gen_v08_designs.build()
    gurdy = gen_v08_gurdy.build()
    for p in bank2 + gurdy:
        assert len(p.mods) <= p.route_budget(), (p.name, len(p.mods), p.route_budget())
        for h in p.heads:
            m = re.fullmatch(r'(LFO|VENV|ATTR|TRIG)(\d)', h)
            if m: assert int(m.group(2)) <= {'LFO': NLFO, 'VENV': NVENV, 'ATTR': NATTR, 'TRIG': NTRIG}[m.group(1)], (p.name, h)
    names = [p.name for p in bank1 + bank2 + bank3 + bank4 + gurdy]
    dup = sorted(set(n for n in names if names.count(n) > 1))
    assert not dup, dup
    write(os.path.join(HERE, 'factory.txt'), 'Caosmo factory bank (0.8, converted from the 0.7 bank by presets/gen_v08.py)', bank1)
    write(os.path.join(HERE, 'factory2.txt'), 'Caosmo experimental bank (0.8: 128 distinct designs, presets/gen_v08_designs.py)', bank2)
    write(os.path.join(HERE, 'factory3.txt'), 'Caosmo SuperCollider-generator bank (0.8, converted by presets/gen_v08.py)', bank3)
    write(os.path.join(HERE, 'factory4.txt'), 'Caosmo strings, hurdy-gurdy and living textures (0.8; hurdy-gurdy from presets/gen_v08_gurdy.py)', bank4 + gurdy)
    for r in report: print(r)
    print('%d presets: %d + %d + %d + %d' % (len(names), len(bank1), len(bank2), len(bank3), len(bank4) + len(gurdy)))

if __name__ == '__main__':
    main()
