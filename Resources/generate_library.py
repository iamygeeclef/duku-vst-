"""Regenerates DUKU's original sample library (all sounds are synthesised from maths)."""
import numpy as np, wave, os
SR = 32000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Sound_Library")
rng = np.random.default_rng(7)
hz = lambda n: 440.0 * 2 ** ((n - 69) / 12)
T = lambda d: np.arange(int(d * SR)) / SR

def save(name, root, lo, hi, x, vl=1, vh=127, fixed=False, fade=True):
    x = x / np.max(np.abs(x)) * 0.9
    if fade:
        n = int(0.002 * SR); x[:n] *= np.linspace(0, 1, n)
        n = int(0.05 * SR); x[-n:] *= np.linspace(1, 0, n)
    fn = f"{name}_r{root:03d}_k{lo:03d}-{hi:03d}_v{vl:03d}-{vh:03d}{'_f' if fixed else ''}.wav"
    with wave.open(os.path.join(OUT, fn), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())

def partials(f, t, items):   # items: (ratio, amp, decay_seconds)
    y = np.zeros_like(t)
    for r, a, d in items:
        if f * r < SR * 0.45:
            y += a * np.exp(-t / d) * np.sin(2 * np.pi * f * r * t + rng.uniform(0, 6.28))
    return y

def zones(roots):
    for i, r in enumerate(roots):
        lo = 0 if i == 0 else (roots[i - 1] + r) // 2 + 1
        hi = 127 if i == len(roots) - 1 else (r + roots[i + 1]) // 2
        yield r, lo, hi

for r, lo, hi in zones([36, 48, 60, 72, 84]):
    f, t = hz(r), T(3.5)
    k = 2.0 ** ((60 - r) / 24)
    for vl, vh, bright in [(1, 84, 1.9), (85, 127, 1.15)]:
        y = np.zeros_like(t)
        for h in range(1, 24):
            ratio = h * np.sqrt(1 + 0.00035 * h * h)          # string stiffness
            for det, amp in [(0.9994, .6), (1.0007, .4)]:     # two strings per note
                y += partials(f * det, t, [(ratio, amp / h ** bright, 2.2 * k / (1 + 0.28 * h))])
        y += rng.standard_normal(len(t)) * np.exp(-t / 0.006) * 0.04
        save("Piano", r, lo, hi, y, vl, vh)
    # electric piano: FM tine
    mod = np.exp(-t / 0.5) * 1.6 * np.sin(2 * np.pi * f * t)
    y = np.exp(-t / (1.8 * k)) * np.sin(2 * np.pi * f * t + mod) + partials(f, t, [(7.1, .12, .05)])
    save("Electric Piano", r, lo, hi, y)

for r, lo, hi in zones([60, 72, 84]):
    f, t = hz(r), T(3.5)
    save("Bell", r, lo, hi, partials(f, t, [(1, 1, 2.0), (2.76, .5, 1.1), (5.4, .25, .5), (8.9, .12, .25), (1.003, .5, 2.2)]))
for r, lo, hi in zones([48, 60, 72, 84]):
    f, t = hz(r), T(2.0)
    y = partials(f, t, [(1, 1, .7), (5.9, .25, .09), (16.5, .08, .02)])
    y += rng.standard_normal(len(t)) * np.exp(-t / .004) * .08
    save("Kalimba", r, lo, hi, y)
    y = partials(f, t, [(1, 1, .45), (3.93, .35, .1), (9.2, .15, .04)])
    y += .12 * np.sign(np.sin(2 * np.pi * f * t)) * np.exp(-t / .12)   # gourd buzz
    save("Balafon", r, lo, hi, y)

# Seamless loops: every partial completes a whole number of cycles in 2 seconds
def loop(f, amp_fn, voices):
    t = T(2.0); y = np.zeros_like(t)
    for det in voices:
        base = round(f * det * 2) / 2
        for h in range(1, 40):
            if base * h < SR * 0.45:
                y += amp_fn(base * h, h) * np.sin(2 * np.pi * base * h * t + rng.uniform(0, 6.28))
    return y
formant = lambda fq, h: sum(g * np.exp(-((fq - c) / w) ** 2) for c, w, g in [(700, 150, 1), (1100, 180, .6), (2600, 300, .25)]) / h ** .3 + .25 / h ** 2
for r, lo, hi in zones([48, 60, 72]):
    save("Choir", r, lo, hi, loop(hz(r), formant, [.993, .997, 1, 1.004, 1.008]), fade=False)
    save("Strings", r, lo, hi, loop(hz(r), lambda fq, h: 1 / h / (1 + (fq / 4000) ** 2), [.994, .998, 1.002, 1.007]), fade=False)

def drum(f0, f1, glide, dec, slap=0.0, dur=1.2):
    t = T(dur)
    f = f1 + (f0 - f1) * np.exp(-t / glide)
    ph = 2 * np.pi * np.cumsum(f) / SR
    y = np.sin(ph) * np.exp(-t / dec) + .35 * np.sin(1.59 * ph) * np.exp(-t / (dec * .4)) + .2 * np.sin(2.14 * ph) * np.exp(-t / (dec * .25))
    return y + slap * rng.standard_normal(len(t)) * np.exp(-t / .012)

# Talking drum: pitch squeezes upward after the strike
t = T(1.4); f = 130 + 80 / (1 + np.exp(-(t - .18) / .05))
ph = 2 * np.pi * np.cumsum(f) / SR
y = (np.sin(ph) + .4 * np.sin(1.6 * ph) * np.exp(-t / .12)) * np.exp(-t / .45) + .3 * rng.standard_normal(len(t)) * np.exp(-t / .008)
save("Talking Drum", 48, 0, 127, y)
save("Kpanlogo", 48, 0, 53, drum(190, 130, .03, .35, .25))
save("Kpanlogo", 60, 54, 127, drum(330, 260, .015, .2, .5))

noise = lambda d, dec: rng.standard_normal(int(d * SR)) * np.exp(-T(d) / dec)
def bell(f): return partials(f, T(1.0), [(1, 1, .35), (2.41, .6, .2), (3.9, .3, .1)])
shaker = np.diff(noise(.25, .06), prepend=0) * np.minimum(T(.25) / .02, 1)
clap = noise(.35, .07)
for d in (.0, .012, .026):
    i = int(d * SR); clap[i:i + 200] *= 2.5
for name_hi, lo, x in [(36, 0, drum(120, 70, .04, .5, .1)), (47, 37, drum(280, 210, .01, .12, .7)),
                       (55, 48, bell(560)), (59, 56, bell(840)), (71, 60, shaker), (127, 72, clap)]:
    save("Afro Kit", lo if lo else 36, lo, name_hi, x.copy(), fixed=True)
