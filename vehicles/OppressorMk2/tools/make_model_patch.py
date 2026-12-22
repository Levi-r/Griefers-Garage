# Writes model/*.patch: only what differs between the game's own files and the finished model, so no game data is shared.
# usage: python make_model_patch.py <folder with the originals> <folder with the finished files>
# A patch is gzip of: "GGP1", output size, step count, then steps (source offset or -1 for new bytes, length), then the new bytes.
import gzip, hashlib, os, struct, sys
SRC, NEW = sys.argv[1:3]
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "model")
FILES = [  # finished file, original
    ("oppr_mk2_a.zdr", "2a81ed5d86bcb999.zdr"), ("oppr_mk2_b.zdr", "2a81ed5d86bcb999.zdr"),
    ("oppr_mk2_c.zdr", "d421b43d1fa863a2.zdr"), ("oppr_mk2_d.zdr", "61b74ee00f0f597b.zdr"),
    ("oppr_mk2_e.zdr", "a39e9307d12530fa.zdr"), ("am_ld_icons.ztyp", "85e7038fcad99e5d.ztyp")]
def same_place(o, n):  # equal-sized files: keep every byte that didn't change
    steps = []; i = 0
    while i < len(n):
        j = i; eq = o[i] == n[i]
        while j < len(n) and (o[j] == n[j]) == eq: j += 1
        steps.append((i if eq else -1, i, j - i)); i = j
    return steps
def moved(o, n, least=6):  # take the longest matching stretch from anywhere in the original
    steps = []; i = 0
    while i < len(n):
        at, size = -1, 0
        while i + size < len(n):
            k = o.find(n[i:i + max(size + 1, least)])
            if k < 0: break
            at, size = k, max(size + 1, least)
        size = min(size, len(n) - i)
        if at >= 0 and size >= least: steps.append((at, i, size)); i += size
        elif steps and steps[-1][0] < 0: steps[-1] = (-1, steps[-1][1], steps[-1][2] + 1); i += 1
        else: steps.append((-1, i, 1)); i += 1
    return steps
sha = lambda b: hashlib.sha256(b).hexdigest().upper()
for new, src in FILES:
    o = open(os.path.join(SRC, src), "rb").read(); n = open(os.path.join(NEW, new), "rb").read()
    steps = same_place(o, n) if len(o) == len(n) else moved(o, n)
    data = b"".join(n[i:i + c] for a, i, c in steps if a < 0)
    raw = b"GGP1" + struct.pack("<ii", len(n), len(steps)) + b"".join(struct.pack("<ii", a, c) for a, i, c in steps) + data
    with open(os.path.join(OUT, new + ".patch"), "wb") as f: f.write(gzip.compress(raw, 9, mtime=0))
    print(f"    @{{ New = '{new}'; From = '{src}'; Before = '{sha(o)}'; After = '{sha(n)}' }}   # {len(data)} new bytes")
