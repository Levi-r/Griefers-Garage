# Makes the mod's own sounds (nothing recorded or copied). Run: python make_sounds.py
import math, os, random, struct, wave
R = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sounds")
rng = random.Random(6)
def noise(n, cutoff):  # white noise through two one-pole low passes; cutoff(t) in Hz
    a = b = 0.0; out = []
    for i in range(n):
        k = 1 - math.exp(-2 * math.pi * cutoff(i / R) / R)
        a += k * (rng.uniform(-1, 1) - a); b += k * (a - b); out.append(b)
    return out
def save(name, s):
    m = max(abs(x) for x in s) or 1
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(R)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, math.tanh(1.6 * x / m))) * 30000)) for x in s))
def mix(n, f): return [f(i, i / R) for i in range(n)]
def launch():  # a thump, then a tearing whoosh that fades away
    n = int(1.5 * R); hi = noise(n, lambda t: 5200 * math.exp(-1.5 * t) + 500); lo = noise(n, lambda t: 240)
    return mix(n, lambda i, t: 2.2 * hi[i] * min(1, t / .012) * math.exp(-2.6 * t) + 5 * lo[i] * math.exp(-3 * t)
               + .55 * math.sin(2 * math.pi * (95 * t - 38 * t * t)) * math.exp(-9 * t))
def rocket():  # the motor in flight, moved along with the missile
    n = int(6.2 * R); hi = noise(n, lambda t: 2100 + 250 * math.sin(41 * t)); lo = noise(n, lambda t: 170)
    return mix(n, lambda i, t: (1.6 * hi[i] * (1 + .25 * math.sin(2 * math.pi * 47 * t)) + 4 * lo[i]) * min(1, t / .05) * min(1, (6.2 - t) / .4))
def boost():
    n = int(1.9 * R); hi = noise(n, lambda t: 900 + 3200 * min(1, t / .25)); lo = noise(n, lambda t: 130)
    return mix(n, lambda i, t: (1.5 * hi[i] + 6 * lo[i] * (1 + .3 * math.sin(2 * math.pi * 31 * t))) * min(1, t / .06) * min(1, (1.9 - t) / .3))
def tone(secs, hz):  # a low electronic beep: soft edges, a little buzz on top
    n = int(secs * R)
    return mix(n, lambda i, t: (math.sin(2 * math.pi * hz * t) + .22 * math.sin(6 * math.pi * hz * t) + .08 * math.sin(10 * math.pi * hz * t)) * min(1, t / .004, (secs - t) / .012))
def lock(): return tone(.085, 520)
def locked(): return tone(.42, 640)
os.makedirs(OUT, exist_ok=True)
import sys  # names as arguments: only those
for f in (launch, rocket, boost, lock, locked):
    if len(sys.argv) < 2 or f.__name__ in sys.argv[1:]: save(f.__name__ + ".wav", f())
