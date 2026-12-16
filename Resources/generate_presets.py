"""Writes the factory presets. Format: key=value, A./B. = layer, others = global."""
import os
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Factory_Presets")
S = dict(piano=0, ep=1, bell=2, kal=3, bala=4, choir=5, strings=6, talk=7, kpan=8, kit=9)
W = dict(sine=0, saw=1, square=2, tri=3, noise=4, wt=5)
def smp(n, **k): return dict(source=1, sound=S[n], att=.002, dec=.5, sus=1, rel=.35, **k) if True else None
def syn(w, **k): return dict(source=0, wave=W[w], **k)
def m(d, **k): d = dict(d); d.update(k); return d
def padenv(d, a=.9, r=2.2, **k): return m(d, att=a, rel=r, dec=1, sus=.85, **k)
def pluck(d, dec=.35, **k): return m(d, att=.002, dec=dec, sus=0, rel=dec, **k)

piano, ep = smp("piano"), smp("ep")
choir, strg = padenv(smp("choir", loop=1), .5, 1.4), padenv(smp("strings", loop=1), .45, 1.2)
warm = padenv(syn("saw", unison=5, detune=16, cutoff=2200), osc2=.4, wave2=W['tri'], osc2semi=-12)
glass = padenv(syn("wt", wtpos=.1, unison=3, detune=9, lfocut=.4, lforate=.25), 1.3, 3)
organ = syn("wt", wtpos=.667, att=.01, rel=.12, sus=1, lfopitch=.08, lforate=6.2, velsens=0)
lead = syn("saw", unison=2, detune=9, cutoff=4500, reso=.25, glide=.06, lfopitch=.1, sus=.8, rel=.2)
bass = syn("saw", octave=0, sub=.6, cutoff=350, reso=.3, fenv=2.5, fdec=.25, sus=.8, rel=.12, velsens=.4)
plk = pluck(syn("saw", unison=3, detune=11, cutoff=700, fenv=3.5, fdec=.2), .5)

P = []
def add(cat, name, a, b=None, **g):
    P.append((cat, name, a, b, g))
rv = lambda mix, size=.7: dict(rmix=mix, rsize=size)

C = "Pianos"
add(C,"Grand Piano", piano, **rv(.15,.55))
add(C,"Soft Grand", m(piano, cutoff=2600, velsens=.5, att=.008, rel=.6), **rv(.22))
add(C,"Bright Grand", piano, eqhigh=6, compthr=-14, compratio=2.5, **rv(.14,.5))
add(C,"Gospel Piano", m(piano, lchorus=.15), m(ep, vol=.35), eqlow=2, eqhigh=3, compthr=-16, compratio=3, **rv(.18,.6))
add(C,"Warm Piano", m(piano, cutoff=3800), m(warm, vol=.18, cutoff=900), eqlow=2, **rv(.2))
add(C,"Electric Piano", m(ep, lchorus=.4), **rv(.14,.5))

C = "Gospel"
add(C,"Worship Pad", warm, m(choir, vol=.35, octave=1), **rv(.45,.88))
add(C,"Church Pad", m(organ, att=.4, rel=1.5, vol=.5), m(warm, vol=.4), **rv(.45,.85))
add(C,"Gospel Keys", m(ep, drive=.12, lchorus=.3), m(piano, vol=.45), compthr=-15, compratio=3, **rv(.18,.6))
add(C,"Atmospheric Worship", glass, m(strg, vol=.45), dmix=.22, dtime=.5, dfb=.45, **rv(.5,.92))
add(C,"Choir Texture", choir, m(choir, octave=-1, vol=.45, pan=-.2), chorus=.3, **rv(.4,.85))
add(C,"Church Organ", organ, m(organ, octave=-1, vol=.5), **rv(.35,.85))
add(C,"Praise Organ", m(organ, drive=.3, lforate=6.8, lfopitch=.14, lchorus=.5), m(syn("sine", att=.002, dec=.12, sus=0, octave=2), vol=.3), **rv(.18,.5))
add(C,"Piano and Choir", piano, m(choir, vol=.4), **rv(.3,.8))
add(C,"EP Heaven", ep, m(glass, vol=.35), dmix=.15, **rv(.4,.85))

C = "Synths"
add(C,"Analog Lead", m(lead, wave2=W['square'], osc2=.6, osc2semi=-12), sat=.3, dmix=.18, dtime=.33)
add(C,"Modern Lead", m(lead, unison=7, detune=22, cutoff=9000), dmix=.2, **rv(.2))
add(C,"Deep Synth Bass", m(bass, octave=-1, drive=.25), compthr=-12, compratio=3, rmix=0)
add(C,"Sub Bass", syn("sine", octave=-1, osc2=.15, wave2=W['tri'], sus=1, rel=.1, velsens=.3, glide=.04), sat=.2, rmix=0)
add(C,"Log Drum Bass", pluck(syn("sine", penv=14, ptime=.035, octave=-1, drive=.45, osc2=.25, wave2=W['tri']), 1.1), rmix=.03)
add(C,"Future Pluck", m(plk, wave=W['square'], reso=.4), dmix=.25, dtime=.28, dfb=.4, **rv(.22))
add(C,"Bright Pluck", m(plk, cutoff=2500), dmix=.15, **rv(.18))
add(C,"Super Saw", m(lead, unison=7, detune=30, cutoff=12000, glide=0, att=.02, rel=.6), m(syn("saw", octave=-1, unison=3), vol=.4), **rv(.25))
add(C,"Analog Lead and Deep Bass", m(lead, keylo=60), m(bass, keyhi=59, octave=0), dmix=.12, rmix=.08)
add(C,"Square Retro", syn("square", sus=.7, rel=.15, cutoff=6000, lfopitch=.18, lforate=5.5), dmix=.2, dtime=.25)

C = "Cinematic"
add(C,"Cinematic Atmosphere", m(glass, noise=.04, lfocut=1.2, lforate=.1, cutoff=1800, ftype=0), m(choir, octave=-1, vol=.4), dmix=.25, dtime=.7, dfb=.5, **rv(.55,.95))
add(C,"Emotional Strings", strg, m(strg, octave=-1, vol=.45), eqlow=2, **rv(.35,.85))
add(C,"Dark Atmosphere", padenv(syn("saw", octave=-1, unison=7, detune=25, cutoff=500, reso=.45, lfocut=1.5, lforate=.08), 2, 4), m(padenv(syn("noise", ftype=2, cutoff=400, reso=.8)), vol=.3), phaser=.3, **rv(.5,.95))
add(C,"Dream Pad", glass, m(warm, vol=.4, octave=1), chorus=.45, dmix=.2, dtime=.45, **rv(.5,.92))
add(C,"Epic Texture", m(strg, drive=.2), padenv(syn("saw", octave=-1, unison=7, detune=28, cutoff=3500), .3, 2), compthr=-14, compratio=4, **rv(.45,.9))
add(C,"Ambient Bells", m(smp("bell"), rel=3), m(glass, vol=.3), dmix=.3, dtime=.6, dfb=.5, **rv(.5,.92))
add(C,"Reverse Piano Swell", m(piano, reverse=1, end=.55, rel=.3), **rv(.45,.88))
add(C,"Riser Drone", padenv(syn("wt", wtpos=.9, unison=7, detune=40, cutoff=300, fenv=4, fatt=6, fsus=1, noise=.08), 2, 3), flanger=.4, **rv(.4,.9))

C = "African-Inspired"
add(C,"African Percussion", m(smp("kit"), velsens=.9, rel=.8), **rv(.1,.4))
add(C,"Talking Drum Voice", m(smp("talk"), rel=.6), **rv(.1,.4))
add(C,"Talking Drum Deep", m(smp("talk"), octave=-1, rel=.6, drive=.15), **rv(.15,.5))
add(C,"Kpanlogo Drums", m(smp("kpan"), rel=.6, velsens=.9), **rv(.1,.4))
add(C,"African Pluck", smp("kal"), dmix=.18, dtime=.3, **rv(.2))
add(C,"Balafon", smp("bala"), **rv(.15,.45))
add(C,"Highlife Guitar Texture", pluck(syn("square", cutoff=1600, fenv=2, fdec=.12, reso=.2, lchorus=.55), .7), dtime=.23, dfb=.3, dmix=.2, **rv(.16,.5))
add(C,"Highlife Keys", m(ep, lchorus=.5), m(smp("kal"), vol=.35, octave=1), dmix=.12, **rv(.18))
add(C,"Kalimba Dream", smp("kal"), m(warm, vol=.25), dmix=.25, dtime=.45, **rv(.4,.85))

C = "Bells and Mallets"
add(C,"Crystal Bell", m(smp("bell"), rel=2.5), **rv(.3,.75))
add(C,"Music Box", m(smp("bell"), octave=1, rel=1, end=.5), dmix=.15, **rv(.25))
add(C,"Soft Marimba", m(smp("bala"), cutoff=1500), **rv(.2))
add(C,"Vibes", pluck(syn("sine", lfoamp=.45, lforate=5, osc2=.12, wave2=W['sine'], osc2semi=24), 2.5), **rv(.28))
add(C,"Bells and Atmosphere", smp("bell"), m(glass, vol=.4), **rv(.45,.9))

C = "Strings and Choir"
add(C,"Soft Strings", m(strg, cutoff=2500, att=.8), **rv(.3,.8))
add(C,"Pizzicato", pluck(smp("strings", loop=1), .25), **rv(.25,.7))
add(C,"Angel Voices", m(choir, octave=1, att=1), m(glass, vol=.3), **rv(.5,.92))
add(C,"Synth Strings", padenv(syn("saw", unison=6, detune=18, cutoff=5000), .25, 1), chorus=.5, **rv(.3))

C = "Experimental"
add(C,"Alien Radio", syn("wt", wtpos=.9, lfopitch=1.5, lforate=11, lfoshape=2, ftype=2, cutoff=1200, reso=.7, sus=1), flanger=.6, dmix=.3, **rv(.3))
add(C,"Wind Spirit", padenv(syn("noise", ftype=2, cutoff=900, reso=.9, lfocut=2, lforate=.18), 1.5, 3), dmix=.3, **rv(.5,.95))
add(C,"Broken Robot", syn("square", osc2=.8, wave2=W['square'], osc2semi=7, lfoamp=1, lfoshape=2, lforate=9, sus=1), dist=.35, phaser=.5, master=.55)
add(C,"Backwards Bells", m(smp("bell"), reverse=1, end=.6), dmix=.3, **rv(.4,.85))

for cat, name, a, b, g in P:
    lines = ["DUKU1", f"name={name}", f"category={cat}"]
    for pre, d in (("A.", a), ("B.", b)):
        if d is None: continue
        d = m(d, on=1)
        lines += [f"{pre}{k}={v}" for k, v in d.items()]
    lines += [f"{k}={v}" for k, v in g.items()]
    open(os.path.join(OUT, name.replace(" ", "_") + ".dukupreset"), "w").write("\n".join(lines) + "\n")
print(len(P), "presets")
