"""Sculpts everything that is worn on top of the footballer: hair, beards, ears, noses, hats, glasses and things for the back.
Each one is modelled where it is worn and written to out/SM_<name>.fbx. The game's list of them is Source/FootballGame/Locker/Wardrobe.cpp.

To add one, write its shape here, run go.sh wardrobe and Art/Locker/locker.ps1, then give it a line in Wardrobe.cpp.
Slots: Hair and Skin take the footballer's own colours, A and B are the item's two colours, and the rest are always the colour they say."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from model import *

FRONT = V(0, -1, 0)
def cut(d, *planes, k=1.0):
    """Keeps only what is on the inner side of each (point, outward normal)."""
    for P, c, n in planes: d = smax(d, plane(P, V(*c), n), k)
    return d
def shell(d, t): return np.abs(d) - t
def torus(P, c, R_, r, n=(0, 0, 1), squash=1.0):
    q = P - V(*c); n = unit(V(*n)); h = q @ n; flat = q - h[..., None] * n; return np.sqrt((np.linalg.norm(flat, axis=-1) - R_) ** 2 + (h * squash) ** 2) - r
def disc(P, c, R_, half, n=(0, 0, 1), k=.6): q = P - V(*c); n = unit(V(*n)); h = q @ n; return smax(np.linalg.norm(q - h[..., None] * n, axis=-1) - R_, np.abs(h) - half, k)
def blob(P, c, r, R_=None, n=2.0): return ellipsoid(P, V(*c), r, R_, n)
def tube(P, *pts, k=1.5): return chain(P, [(V(*p[:3]), p[3]) for p in pts], k)
def head_patch(shape, out, depth=1.0, soft=.9):
    """A thick patch that follows the face, cut to a 2D shape seen from the front. The shape is given |x| and z. Out is how thick, or a function of height that says so."""
    def f(P): q = np.stack([np.abs(P[..., 0]), P[..., 2]], -1); s = head(P); return smax(smax(s - (out(P[..., 2]) if callable(out) else out), -s - depth, .2), np.maximum(shape(q), P[..., 1] + 2), soft)
    return f

# ---- hair ----------------------------------------------------------------------------------------------------------------
def hairline(P, z=122, slope=.62): return -plane(P, V(0, -6, z), (0, .95, slope))
def scalp(P, grow, z=122, slope=.62): return smax(head(P) - grow, hairline(P, z, slope), min(2.0, grow))
def nape(P): return blob(P, (0, 19.5, 112), (15, 5.5, 9))
def mop(P):
    """A thick swept-over mop."""
    d = smax(head(P) - 2.4, -plane(P, V(0, -6, 122), (0, 0.95, 0.62)), 2.0)
    d = smin(d, ellipsoid(P, V(0, 5, 137), (23, 20, 14)), 4)
    for x, z, ang, ln in ((-15, 139, 40, 11), (-8, 141.5, 28, 12), (0, 142.5, 12, 13), (8, 142, -8, 13), (15, 139, -30, 11)):
        d = smin(d, ellipsoid(P, V(x, -17 + abs(x) * 0.42, z), (6.6, 7.6, ln * 0.62), rot(x=-28, y=ang)), 2.0)
    for x, y, z, r in ((-10, -4, 149, 7.5), (2, -8, 150.5, 8), (12, -2, 148.5, 7), (4, 8, 149, 8), (-8, 10, 146, 8), (16, 10, 141, 7), (-18, 8, 138, 7)):
        d = smin(d, ellipsoid(P, V(x, y, z), (r, r * 1.05, r * 0.62), rot(x=14 * np.sign(y), y=x * 1.4)), 2.2)
    Q = sym(P)
    d = smin(d, ellipsoid(Q, V(22.0, -4.5, 126), (3.2, 4.6, 7.0)), 2.0)        # sideburns
    return smin(d, ellipsoid(P, V(0, 19.5, 112), (15, 5.5, 9)), 4)
def curls(P):
    """Tight curls, short at the sides."""
    d = smax(head(P) - 1.3, -plane(P, V(0, -8, 124), (0, 0.95, 0.60)), 1.5)
    rng = np.random.RandomState(11); n = 120; i = np.arange(n) + 0.5
    ph = np.arccos(1 - i / n * 1.0); th = np.pi * (1 + 5 ** 0.5) * i
    for a, b in zip(ph, th):
        v = V(np.sin(a) * np.cos(b), np.sin(a) * np.sin(b), np.cos(a)); c = HC + V(0, 2.5, 9) + v * V(22.5, 20.5, 21.0) * rng.uniform(0.97, 1.04)
        if c[1] < -13 and c[2] < 137: continue
        if c[2] < 131: continue
        d = smin(d, ball(P, c, rng.uniform(4.0, 5.2)), 0.9)
    return d
def buzz(P): return scalp(P, .8, 123)
def spiky(P):
    d = smin(scalp(P, 2.0, 123), nape(P), 4); rng = np.random.RandomState(3)
    for a, tilt, ln in [(i * 360 / 7 + 12, 62, 15) for i in range(7)] + [(i * 360 / 6, 34, 17) for i in range(6)] + [(0, 5, 17)]:
        a, t = np.radians(a), np.radians(tilt); v = V(np.sin(t) * np.sin(a), np.sin(t) * np.cos(a), np.cos(t))
        if v[1] < -.55: v = unit(v + V(0, -.1, .5))
        base = HC + V(0, 1, 2) + v * 19; d = smin(d, cone(P, base, base + unit(v + V(.12, 0, .22)) * (ln + rng.uniform(-1, 2)), 8.0, .5), 2.0)
    return d
def mohawk(P):
    d = scalp(P, .7, 123)
    for i, t in enumerate(np.linspace(-40, 112, 12)):
        a = np.radians(t); v = V(0, np.sin(a), np.cos(a)); d = smin(d, cone(P, HC + v * 20, HC + unit(v + V(0, .2, .05)) * (40 - abs(t - 20) * .07 - 2.5 * (i % 2)), 5.6, 2.6), 3.0)
    return d
def afro(P):
    d = blob(P, (0, 5, 133), (34, 31, 31)); rng = np.random.RandomState(4); n = 150
    for i in range(n):
        z = 1 - 2 * (i + .5) / n; r = np.sqrt(1 - z * z); t = np.pi * (1 + 5 ** .5) * i; d = smin(d, ball(P, V(0, 5, 133) + V(r * np.cos(t), r * np.sin(t), z) * V(33, 30, 30), rng.uniform(4.2, 5.6)), 1.4)
    return smax(d, -blob(P, (0, -26, 114), (21.5, 25, 19.5)), 3)
def swept(P, grow=2.0): return smin(scalp(P, grow, 124, .7), nape(P), 4)
def ponytail(P): return smin(swept(P), tube(P, (0, 19, 137, 4.0), (0, 27, 138, 6.5), (0, 36, 128, 7.0), (0, 38, 113, 5.0), (0, 35, 101, 1.2), k=3), 2.0)
def bun(P): return smin(swept(P), blob(P, (0, 9, 154), (11.5, 11, 9.5)), 1.2)
def fringe(P, z, sweep=0.0):
    """A thick fringe down to height z. Sweep makes it longer on one side."""
    return smax(smax(head(P) - 3.2, z + sweep * P[..., 0] - P[..., 2], 1.2), P[..., 1] + 4, 2)
def curtain(P, z, r=(27, 21, 36)):
    """Hangs round the back and sides of the head down to height z."""
    d = blob(P, (0, 4, 117), r, n=2.5); d = smax(d, z - P[..., 2], 2.5); return smax(d, -plane(P, V(0, -3, 122), (0, .97, .25)), 3)
def long_(P): return smin(smin(scalp(P, 3.0, 124), curtain(P, 88), 3), fringe(P, 132, .30), 2)
def bob(P): return smin(smin(scalp(P, 3.0, 124), curtain(P, 104, (28.5, 22.5, 34)), 3), fringe(P, 130), 2)
def bowl(P): return smax(head(P) - 3.6, 130 - np.maximum(P[..., 1] + 9, 0) * .55 - P[..., 2], 1.6)
def side_part(P):
    d = smin(scalp(P, 1.6, 123), nape(P), 4)
    for x, y, z, r, tilt in ((-8, -9, 145, (13, 12, 7), -16), (5, -10, 146.5, (15, 12, 6.5), 12), (15, -8, 141, (9, 11, 7), 42), (0, 6, 147, (18, 14, 6.5), 4)): d = smin(d, blob(P, (x, y, z), r, rot(y=tilt)), 2.5)
    return smax(d, -cone(P, V(-11.5, -24, 144), V(-9.5, 6, 153.5), 1.1, 1.0), .8)
def quiff(P):
    d = smin(scalp(P, .9, 123), blob(P, (0, 4, 144), (18, 16, 7)), 4)
    for x in (-12, -4.5, 4.5, 12): d = smin(d, blob(P, (x, -14 + abs(x) * .25, 150 - abs(x) * .28), (6.4, 13, 9.5), rot(x=-26, y=x * .9)), 2.2)
    return d
def bunches(P):
    d = smin(swept(P, 2.2), fringe(P, 131), 2); Q = sym(P); return smin(d, tube(Q, (20, 5, 139, 4.0), (30, 6, 140, 6.5), (37, 6, 128, 7.5), (38, 5, 112, 5.5), (35, 4, 99, 1.0), k=3), 1.6)
def dreads(P):
    d = scalp(P, 1.6, 124); rng = np.random.RandomState(8)
    for a in np.linspace(-108, 108, 17):
        for up, ln in ((0, 1), (1, .8)):
            t = np.radians(a + up * 6); v = V(np.sin(t), np.cos(t), 0); top = HC + v * V(8, 7, 0) + V(0, 1, 25 + 2 * up); brow = HC + v * V(21 + 2 * up, 19 + 2 * up, 0) + V(0, 1, 18 + 2 * up); mid = HC + v * V(27 + 2 * up, 25 + 2 * up, 0) + V(0, 1, 4 + 3 * up)
            end = HC + v * V(28 + 2 * up, 26 + 2 * up, 0) + V(rng.uniform(-1, 1), 1, (-17 if abs(a) < 85 else -9) * ln + rng.uniform(-3, 3)); d = smin(d, chain(P, [(top, 2.4), (brow, 2.7), (mid, 2.7), (end, 1.9)], 2), .7)
    return d
def flat_top(P): return smin(scalp(P, .8, 123), smax(blob(P, (0, 1, 146), (21, 18.5, 15), n=5), 137 - P[..., 2], 2), 2.5)
def swoop(P):
    """One long fringe over an eye."""
    d = smin(smin(scalp(P, 2.6, 123), curtain(P, 108, (26.5, 21, 34)), 3), blob(P, (0, 4, 145), (20, 18, 7)), 3)
    for x0, x1, z1, r in ((8, -17, 117, 6.5), (12, -8, 120, 6.0), (14, 2, 125, 5.5), (15, 12, 126, 5.0)):
        a, b = V(x0, -13, 145), V(x1, -23.5 + abs(x1) * .45, z1); m = (a + b) / 2 + V(0, -7.5, 4); d = smin(d, chain(P, [(a, r), (m, r), (b, .8)], 2.5), 1.6)
    return d
def crop(P):
    """Clipped sides, and a gelled top that is pushed up at the front."""
    d = smin(buzz(P), blob(P, (0, 0, 143.5), (18.5, 18, 7.5)), 3)
    for x, y, lean in ((-12, -9, 3), (-5, -12.5, 4), (2, -13, 5), (9, -11, 5)): d = smin(d, cone(P, V(x, y, 145.5 - abs(x) * .2), V(x + lean, y - 5, 153.5 - abs(x + 3) * .35), 7.6, 2.6), 3.2)
    for x, y in ((-8, -1), (1, -3), (10, -1), (-4, 8), (6, 8)): d = smin(d, cone(P, V(x, y, 145.5 - abs(x) * .2), V(x + 3, y - 5, 151.5 - abs(x) * .3), 7.0, 2.6), 2.6)
    return d
def sweep(P):
    """Short at the sides, with a thick top combed over to one side."""
    d = smin(scalp(P, 1.3, 123), nape(P), 4)
    for y, z, ln, r in ((-15.5, 143.5, 15, 5.4), (-10, 147.5, 17.5, 6.2), (-3, 149.5, 18, 6.6), (5, 149, 17.5, 6.8), (13, 145, 15, 6.6)): d = smin(d, chain(P, [(V(-ln + 1, y + 2, z - 5), r * .72), (V(-ln * .35, y - 1, z + 1.8), r), (V(ln * .45, y - 1.5, z), r * .95), (V(ln + 3, y + 1, z - 8.5), r * .45)], 2.5), 1.5)
    return d
def faux_hawk(P):
    """A strip of tufts over clipped sides."""
    d = smin(scalp(P, .7, 123), blob(P, (0, 1, 144.5), (13, 20, 7)), 2.5); rng = np.random.RandomState(5)
    for i, (y, z, tall) in enumerate(((-16, 143.5, 9.5), (-10, 147.5, 11.5), (-3, 149, 11), (5, 149, 10), (12, 146, 9), (18, 141, 7))):
        for x in (-8, 0, 8): d = smin(d, cone(P, V(x, y, z - abs(x) * .25), V(x * 1.3 + rng.uniform(-2.5, 2.5), y - 5 + i * 2.2 + rng.uniform(-1.5, 1.5), z + tall - abs(x) * .45), 5.8, 2.3), 1.3)
    return d
def combed(P, grow=2.2): return swept(P, grow) + .45 * np.cos(np.arctan2(P[..., 0], P[..., 2] - 121) * 20) * step(P[..., 2], 122, 130)
def tied_back(P):
    """Long hair pulled back flat into a knot behind."""
    return smin(smin(combed(P), blob(P, (0, 21.5, 150), (10.0, 9.0, 9.0), rot(x=-40)), 1.2), torus(P, (0, 16.5, 144.5), 5.6, 2.0, (0, .7, .7)), .6)
def curly_tail(P):
    """Long curls tied behind the head, which fan out over the shoulders."""
    d = combed(P, 2.4); d = smin(d, blob(P, (0, 25, 134), (11, 8, 9)), 2); rng = np.random.RandomState(6)
    for a in np.linspace(-1, 1, 9):
        for back in (0, 1):
            pts = [(V(a * 7, 24 + back * 4, 134), 3.6)]
            for t in (.25, .5, .75, 1): pts.append((V(a * (7 + 27 * t ** .6) + 2.4 * np.cos(t * 13 + a * 5 + back), 24 + back * 6 - 9 * t * abs(a) + 2.4 * np.sin(t * 13 + a * 5), 134 - (42 - abs(a) * 4 - back * 4) * t), 4.0 - 1.6 * t * t + rng.uniform(-.2, .3)))
            d = smin(d, chain(P, pts, 1.6), .8)
    return d
def big_curls(P):
    """A loose mass of curls, down to the ears."""
    c, r = V(0, 4.5, 134.5), V(27.0, 24.5, 21.5); d = ellipsoid(P, c, tuple(r)); rng = np.random.RandomState(9); n = 95
    for i in range(n):
        z = 1 - 1.75 * (i + .5) / n; w = np.sqrt(1 - z * z); t = np.pi * (1 + 5 ** .5) * i; d = smin(d, ball(P, c + V(w * np.cos(t), w * np.sin(t), z) * r * rng.uniform(.95, 1.06), rng.uniform(4.8, 6.4)), .9)
    return smax(smin(smax(d, 117 - P[..., 2], 3), nape(P), 3), -blob(P, (0, -27, 114), (21.0, 24, 19.5)), 2.5)
def balding(P): return smax(scalp(P, 1.5, 119.5), plane(P, V(0, 10, 138.5), (0, -.38, 1)), 1.0)
HAIR = dict(Mop=mop, Curls=curls, Buzz=buzz, Spiky=spiky, Mohawk=mohawk, Afro=afro, Ponytail=ponytail, Bun=bun, Long=long_, Bob=bob, Bowl=bowl, SidePart=side_part, Quiff=quiff, Bunches=bunches, Dreads=dreads, FlatTop=flat_top, Swoop=swoop,
    Crop=crop, Sweep=sweep, FauxHawk=faux_hawk, TiedBack=tied_back, CurlyTail=curly_tail, BigCurls=big_curls, Balding=balding)

# ---- beards --------------------------------------------------------------------------------------------------------------
def tache(q): return np.minimum(seg2(q, (0.6, 112.6), (5.6, 112.0), 2.7), seg2(q, (5.6, 112.0), (9.6, 110.4), 1.9))
def thinning(most): return lambda z: .5 + most * (1 - step(z, 106, 119))
def jawline(q): return np.maximum(-ell2(q, (0, 119.0), (18.0, 15.5)), q[..., 1] - 120)
def lip_gap(q): return -ell2(q, (0, 108.8), (7.4, 2.6))
BEARD = dict(
    Moustache=head_patch(tache, 2.4),
    Handlebar=head_patch(lambda q: np.minimum(tache(q), np.minimum(seg2(q, (9.4, 110.6), (13.0, 112.4), 1.5), seg2(q, (13.0, 112.4), (13.2, 116.0), 1.3))), 2.4),
    Goatee=lambda P: smin(head_patch(lambda q: ell2(q, (0, 101.5), (5.6, 4.4)), 2.2)(P), blob(P, (0, -18, 98.5), (4.2, 3.6, 5.0)), 2),
    Full=head_patch(lambda q: np.maximum(np.minimum(jawline(q), np.minimum(tache(q), ell2(q, (0, 101), (11, 6.5)))), lip_gap(q)), thinning(2.2)),
    Big=lambda P: smin(head_patch(lambda q: np.maximum(np.minimum(jawline(q), np.minimum(tache(q), ell2(q, (0, 101), (11, 6.5)))), lip_gap(q)), thinning(2.8))(P), blob(P, (0, -15, 96), (13.5, 9.0, 12)), 4))

# ---- ears and noses ------------------------------------------------------------------------------------------------------
def ear(c, r, inner, tilt): return lambda P: smax(ellipsoid(sym(P), V(*c), r, rot(z=tilt)), -ellipsoid(sym(P), V(c[0] + 2.9, c[1] - 2.2, c[2]), inner, rot(z=tilt)), 1.0)
EARS = dict(Ears_Round=ear((24.5, 1.0, 119.5), (3.6, 5.4, 6.6), (1.9, 3.2, 4.2), -14), Ears_Big=ear((27.0, 1.5, 120.5), (4.6, 8.4, 9.6), (2.4, 5.6, 6.8), -20),
    Ears_Pointy=lambda P: smax(smin(ellipsoid(sym(P), V(24.5, 1, 119), (3.6, 5.2, 5.8), rot(z=-14)), cone(sym(P), V(25, 1.6, 121.5), V(33.5, 7, 133.5), 3.9, .5), 2.0), -ellipsoid(sym(P), V(27.2, -1.4, 120.2), (1.9, 2.8, 4.4), rot(z=-14, y=-18)), 1.0))
NOSES = dict(Nose_Button=lambda P: blob(P, (0, -25.2, 116.4), (2.7, 2.6, 2.3)), Nose_Tiny=lambda P: blob(P, (0, -24.8, 116.0), (1.7, 1.7, 1.5)),
    Nose_Wide=lambda P: union(1.4, blob(P, (0, -25.4, 116.2), (3.2, 3.0, 2.6)), blob(sym(P), (3.1, -24.4, 115.4), (2.1, 2.0, 1.8))), Nose_Long=lambda P: cone(P, V(0, -23.5, 117.2), V(0, -34, 116.2), 2.5, 2.1),
    Nose_Pointy=lambda P: smin(cone(P, V(0, -23.5, 119.5), V(0, -29.5, 115.8), 1.5, 1.1), blob(P, (0, -25, 115.6), (2.4, 2.2, 1.6)), 1.4))

# ---- on the head ---------------------------------------------------------------------------------------------------------
# Hats that cover the hair all sit on this slope, and the game cuts the hair off along it. Keep it the same as HairCut in the hair material.
def rim(P): return plane(P, V(0, -20, 134.0), (0, .231, .973))
def crown_of(P, grow, up=0.0): return smax(smin(head(P) - grow, blob(P, (0, 0, 139 + up), (22, 21, 14)), 4), -rim(P), .8)
def peak(P):
    q = P[..., :2] - V(0, -21); lens = (np.sqrt((q[..., 0] / 17.5) ** 2 + (q[..., 1] / 19.0) ** 2) - 1) * 17.5; z = 136.2 + .20 * (P[..., 1] + 21) - .014 * P[..., 0] ** 2
    return smax(smax(np.abs(P[..., 2] - z) - 1.3, lens, .8), -(head(P) - 1.2), .5)
def brim(P, inner, outer, lift=0.0, thick=1.0, curl=0.0):
    r = np.sqrt((P[..., 0]) ** 2 + (P[..., 1] * 1.06) ** 2); z = rim(P) - lift - curl * P[..., 0] ** 2; return smax(smax(np.abs(z) - thick, r - outer, .8), inner - r, .5)
def pom(P, c, r):
    d = ball(P, V(*c), r * .86); n = 40
    for i in range(n): z = 1 - 2 * (i + .5) / n; s = np.sqrt(1 - z * z); t = np.pi * (1 + 5 ** .5) * i; d = smin(d, ball(P, V(*c) + r * .8 * V(s * np.cos(t), s * np.sin(t), z), r * .26), .5)
    return d
def top_drum(P, r0, r1, z0, z1, tilt=4): Q = (P - V(0, 1, z0)) @ rot(x=-tilt) + V(0, 1, z0); q = Q - V(0, 1, 0); t = np.clip((Q[..., 2] - z0) / (z1 - z0), 0, 1); return smax(np.linalg.norm(q[..., :2], axis=-1) - (r0 + (r1 - r0) * t), np.maximum(z0 - Q[..., 2], Q[..., 2] - z1), 1.2)
def stovepipe(P): return smax(smin(top_drum(P, 20.5, 22, 134, 172), head(P) - 2.8, 3), -rim(P), .8)
def points(P, n, z0, z1, r, half):
    """A ring whose top edge goes up and down in n points."""
    a = np.arctan2(P[..., 0], -(P[..., 1] - 1)) * n / (2 * np.pi); tri = 1 - 2 * np.abs(a - np.round(a)); top = z0 + 6.5 + (z1 - z0 - 6.5) * tri ** 1.2
    return smax(shell(np.linalg.norm(P[..., :2] - V(0, 1), axis=-1) - r - (P[..., 2] - z0) * .14, half), np.maximum(z0 - P[..., 2], (P[..., 2] - top) * .7), .5)
def on_points(P, n, z, r, size): return np.min([ball(P, V(np.sin(a) * r, 1 - np.cos(a) * r, z), size) for a in np.arange(n) * 2 * np.pi / n], axis=0)
def santa_cap(P): return smin(crown_of(P, 4.0), tube(P, (0, 3, 146, 15), (7, 6, 158, 10.5), (19, 7, 164, 6.5), (31, 6, 157, 3.8), k=5), 4)
def wool_band(P, grow=6.0): return smax(shell(head(P) - grow + 1.4, 2.0), np.abs(rim(P) - 3.4) - 4.0, 1.4)
def horn(P, *pts): return tube(sym(P), *pts, k=2)
HEAD_ITEMS = dict(
    Cap=dict(A=lambda P: crown_of(P, 3.2), B=lambda P: np.minimum(peak(P), blob(P, (0, 0, 154), (2.6, 2.6, 1.8)))),
    Beanie=dict(A=lambda P: crown_of(P, 4.0, 2), B=lambda P: np.minimum(wool_band(P), pom(P, (0, 2, 161), 7.0))),
    BucketHat=dict(A=lambda P: smin(smax(smin(head(P) - 4.0, blob(P, (0, 0, 141), (22, 21, 13), n=4), 3), -rim(P) - 1, .8), smax(shell(head(P) - 4.6 + np.minimum(rim(P), 0) * .95, 1.1), np.maximum(rim(P) - 1, -rim(P) - 9.5), .8), 1), B=lambda P: smax(shell(head(P) - 4.6, 1.2), np.abs(rim(P) - 3.2) - 2.0, .6)),
    Crown=dict(A=lambda P: points(P, 5, 143, 160, 19.0, 1.1), B=lambda P: np.minimum(on_points(P, 5, 161, 21.5, 2.3), on_points(P, 5, 148, 20.8, 1.7))),
    TopHat=dict(A=lambda P: np.minimum(brim(P, 0, 32, 1.0, 1.1, .006), stovepipe(P)), B=lambda P: smax(shell(stovepipe(P) - .3, .9), np.abs(rim(P) - 7.4) - 3.4, .6)),
    CowboyHat=dict(A=lambda P: np.minimum(brim(P, 0, 39, 1.5, 1.1, .010), smax(smin(blob(P, (0, 1, 146), (20.5, 22, 17), n=3), head(P) - 3.2, 3), np.maximum(-rim(P), -blob(P, (0, 0, 169), (7, 26, 9))), 2.5)), B=lambda P: smax(shell(smin(blob(P, (0, 1, 146), (20.5, 22, 17), n=3), head(P) - 3.2, 3) - .4, .9), np.abs(rim(P) - 5.0) - 2.0, .5)),
    SantaHat=dict(A=santa_cap, White=lambda P: np.minimum(wool_band(P, 6.4), pom(P, (33, 6, 153), 5.6))),
    PartyHat=dict(A=lambda P: cone(P, V(0, -1, 146), V(3, -3, 174), 12.0, 1.0), B=lambda P: np.minimum(pom(P, (3.2, -3.2, 176), 4.4), np.min([smax(shell(cone(P, V(0, -1, 146), V(3, -3, 174), 12.0, 1.0), .7), np.abs(plane(P, V(0, -1, z), (.1, -.07, 1)) + 1.6 * np.sin(np.arctan2(P[..., 0], P[..., 1]) * 3)) - 1.2, .4) for z in (151, 160)], axis=0))),
    Headphones=dict(A=lambda P: smin(smax(shell(blob(P, (0, 1, 119.5), (29.5, 40, 35.5)), 1.5), np.maximum(np.abs(P[..., 1] - 1) - 3.2, 121 - P[..., 2]), 1.2), blob(sym(P), (29.0, 1, 119.5), (3.8, 8.8, 9.8), n=2.6), 1), B=lambda P: blob(sym(P), (25.6, 1, 119.5), (3.6, 7.8, 8.8), n=2.6)),
    Headband=dict(A=lambda P: smax(shell(head(P) - 2.8, 1.5), np.abs(plane(P, V(0, -20, 134.2), (0, .10, 1))) - 2.7, 1.0)),
    CatEars=dict(A=lambda P: smax(cone(sym(P), V(13, 1, 144), V(19.5, 1, 163), 8.6, 1.2), np.abs(plane(P, V(0, 1, 150), (0, 1, .1))) - 4.0, 2), B=lambda P: smax(cone(sym(P), V(13.4, -3.4, 147), V(18.8, -3.2, 158.5), 5.0, .7), np.abs(P[..., 1] + 3.2) - 1.1, .6)),
    BunnyEars=dict(A=lambda P: np.minimum(blob(P, (9.5, 2, 167), (5.6, 3.4, 20), rot(y=9)), np.minimum(tube(P, (-8, 2, 148, 3.8), (-11, 2, 164, 5.4), (-15, 0, 172, 5.0), k=2), tube(P, (-15, 0, 172, 5.0), (-23, -4, 170, 4.6), (-27, -6, 163, 3.0), k=2))), B=lambda P: np.minimum(blob(P, (9.5, -.9, 167), (3.4, 1.6, 15.5), rot(y=9)), blob(P, (-10.6, -3.0, 160), (2.8, 1.5, 8.0), rot(y=-10)))),
    Halo=dict(A=lambda P: torus(P, (0, 2, 166), 15.5, 2.0, (0, .16, 1))),
    Horns=dict(A=lambda P: horn(P, (13, -7, 144, 5.0), (20, -9, 150, 4.2), (24, -11, 158, 2.8), (22.5, -13, 166, .6))),
    VikingHelmet=dict(A=lambda P: crown_of(P, 4.0, 1), B=lambda P: horn(P, (22, 0, 146, 5.6), (32, 0, 149, 5.0), (38, -1, 158, 3.6), (38, -2, 169, .8)), Gold=lambda P: np.minimum(smax(shell(head(P) - 4.6, 1.4), np.abs(rim(P) - 2.0) - 2.4, .8), smax(shell(crown_of(P, 4.4, 1), 1.2), np.maximum(np.abs(P[..., 0]) - 2.4, -rim(P)), .8))),
    Bow=dict(A=lambda P: smin(np.minimum(blob(P, (8.5, -9, 153), (8.5, 3.6, 6.4), rot(y=-14)), blob(P, (-8.5, -9, 153), (8.5, 3.6, 6.4), rot(y=14))), blob(P, (0, -9, 152), (3, 3, 3)), 1), B=lambda P: blob(P, (0, -10, 152), (3.6, 4.0, 4.0))))

# ---- on the face ---------------------------------------------------------------------------------------------------------
EX, EZ = 9.2, 119.6
def lens2(P, shape, y, half, k=.4):
    """A flat 2D shape in front of each eye, turned back a little at the sides."""
    Q = sym(P); q = np.stack([Q[..., 0] - EX, P[..., 2] - EZ], -1); return smax(shape(q), np.abs(P[..., 1] - y - .022 * Q[..., 0] ** 2) - half, k)
def temples(P): Q = sym(P); return np.minimum(tube(Q, (16.8, -20.5, 120.6, .8), (25.2, -8, 121, .8), (26.0, 3, 121, .8)), tube(Q, (0, -27.2, 120.8, .8), (3.0, -27.0, 120.4, .8)))
def star2(q, r, n=5): a = np.arctan2(q[..., 0], q[..., 1]) * n / (2 * np.pi); t = np.abs(a - np.round(a)) * 2; return np.linalg.norm(q, axis=-1) - r * (1 - .42 * t ** .85)
def boxy(q): return (((np.abs(q[..., 0]) / 7.6) ** 4 + (np.abs(q[..., 1] + .3 - .06 * q[..., 0]) / 5.4) ** 4) ** .25 - 1) * 5.4
def round2(q): return np.linalg.norm(q, axis=-1) - 7.0
def framed(shape, w=.95): return lambda P: np.minimum(lens2(P, lambda q: np.abs(shape(q)) - w, -27.4, 1.0, .6), temples(P))
def glazed(shape, inset=.4): return lambda P: lens2(P, lambda q: shape(q) + inset, -27.2, .55)
def below(P, z): return smax(head(P) - 1.5, np.maximum(P[..., 2] - z - .02 * P[..., 0] ** 2 * (P[..., 1] < 0), 96 - P[..., 2]), .8)
FACE_ITEMS = dict(
    RoundGlasses=dict(A=framed(round2)),
    Sunglasses=dict(A=framed(boxy), Black=glazed(boxy)),
    StarGlasses=dict(A=framed(lambda q: star2(q, 9.6)), B=glazed(lambda q: star2(q, 9.6))),
    Eyepatch=dict(A=lambda P: np.minimum(smax(shell(head(P) - 1.4, .9), ell2(np.stack([P[..., 0], P[..., 2]], -1), (EX, EZ), (6.4, 7.0)) + (P[..., 1] > 0) * 99, .6), smax(shell(head(P) - .6, .5), np.abs(plane(P, V(EX, -20, EZ + 3), (-.36, -.12, 1))) - .8, .3))),
    ClownNose=dict(A=lambda P: ball(P, V(0, -28.0, 116.4), 4.9)),
    Plaster=dict(A=lambda P: smax(shell(head(P) - .3, .7), np.maximum(boxy2(P, 6.6, 2.5), P[..., 1]), .4), B=lambda P: smax(shell(head(P) - .6, .75), np.maximum(boxy2(P, 2.3, 2.0), P[..., 1]), .3)),
    NinjaMask=dict(A=lambda P: below(P, 114.5)),
    Whistle=dict(A=lambda P: np.minimum(smax(disc(P, (2.0, -36.5, 107.6), 4.0, 2.6, (1, 0, 0)), -disc(P, (2.0, -36.5, 107.6), 2.0, 9, (1, 0, 0)), .3), blob(P, (2.0, -30.0, 109.4), (2.3, 6.4, 1.8), n=4))))
def boxy2(P, w, h):
    c = V(12.0, 112.6); a = np.radians(24); q = np.stack([P[..., 0], P[..., 2]], -1) - c; q = np.stack([q[..., 0] * np.cos(a) + q[..., 1] * np.sin(a), -q[..., 0] * np.sin(a) + q[..., 1] * np.cos(a)], -1); d = np.abs(q) - V(w - 1.2, h - 1.2); return np.linalg.norm(np.maximum(d, 0), axis=-1) + np.minimum(d.max(-1), 0) - 1.2

# ---- on the body ---------------------------------------------------------------------------------------------------------
def feathers(P):
    Q = sym(P); d = 1e3 * np.ones(P.shape[:-1])
    for i, (ln, a) in enumerate(((31, 62), (32, 42), (29, 22), (24, 2), (18, -18), (12, -38))):
        t = np.radians(a); v = V(np.cos(t), .34, np.sin(t)); c = V(7, 14.5 + i * .45, 84) + v * ln * .55; u = unit(v); s = unit(np.cross(u, V(0, 1, 0))); w = np.cross(s, u); d = smin(d, ellipsoid(Q, c, (ln * .5, 4.4, 1.7), np.stack([u, s, w], 1)), .8)
    return smin(d, blob(Q, (6, 13.5, 84), (5.5, 3.6, 6)), 1.5)
def cape(P):
    t = np.clip((95 - P[..., 2]) / 60, 0, 1); y = 12.5 + 17 * t ** 1.2 + .9 * np.cos(P[..., 0] * .55) * t - .006 * P[..., 0] ** 2 * (1 - t) * 4; w = 13.5 + 10 * t
    return smax(smax(np.abs(P[..., 1] - y) - 1.0, np.abs(P[..., 0]) - w, .8), np.maximum(P[..., 2] - 96, 34 - P[..., 2]), .8)
def neck_ring(P, r, tube_r, z=98.5): return torus(P, (0, .5, z), r, tube_r, (0, -.18, 1), .72)
def wrapped(P):
    """A scarf round the neck, with a turn of it lying on the shoulders."""
    r = np.linalg.norm(P[..., :2] - V(0, 1.5), axis=-1); return smin(neck_ring(P, 13.0, 4.4, 99.0), smax(smax(shirt_long(P) - 2.6, r - 17.5, 2), 91.5 - P[..., 2], 2), 3)
def scarf_end(P, half, z, tall): return np.maximum(np.maximum(np.abs(P[..., 0] - 6.0 - (P[..., 2] - 96) * .06) - half, np.abs(P[..., 2] - z) - tall), P[..., 1])
def fox(P): return tube(P, (0, 11, 60, 2.4), (0, 20, 56, 4.0), (2, 31, 60, 6.6), (4, 37, 72, 7.6), (4, 37, 84, 5.2), (3, 33, 94, .8), k=4)
def carapace(P): return smax(blob(P, (0, 10, 76), (17.5, 13.5, 20.5)), 10.5 - P[..., 1], 1.0)
def plates(P): return np.min([ell2(np.stack([P[..., 0], P[..., 2]], -1), c, (4.6, 4.6)) for c in ((0, 76), (0, 87), (0, 65), (9.5, 81.5), (-9.5, 81.5), (9.5, 70.5), (-9.5, 70.5))], axis=0)
def straps(P, w=1.8): Q = sym(P); return smax(shell(shirt_short(P) - .5, .8), np.maximum(np.maximum(np.abs(Q[..., 0] - 9.6) - w, 66 - P[..., 2]), P[..., 1] - 12), .4)
BODY_ITEMS = dict(
    Wings=dict(A=feathers),
    Cape=dict(A=cape, Gold=lambda P: smin(neck_ring(P, 11.0, 1.5, 96.5), blob(P, (0, -11.5, 94.5), (3, 1.8, 3)), .6)),
    Backpack=dict(A=lambda P: np.minimum(blob(P, (0, 17.5, 77), (12.5, 7.5, 15.5), n=3.6), straps(P)), B=lambda P: np.minimum(blob(P, (0, 24, 70), (8.8, 3.6, 6.4), n=3.6), smax(shell(blob(P, (0, 17.5, 77), (12.5, 7.5, 15.5), n=3.6), .9), np.abs(P[..., 2] - 84) - .9, .4))),
    Scarf=dict(A=lambda P: np.minimum(wrapped(P), smax(shell(torso(P) - 1.6, 1.4), scarf_end(P, 4.0, 82.5, 14.5), .8)),
               B=lambda P: np.minimum(smax(wrapped(P) - .35, np.abs(np.mod(np.arctan2(P[..., 0], P[..., 1]) / (2 * np.pi) * 7, 1) - .5) * 11 - 2.0, .5), smax(shell(torso(P) - 1.6, 1.75), scarf_end(P, 4.3, 74, 2.2), .5))),
    Medal=dict(A=lambda P: smax(shell(shirt_short(P) - .5, .6), np.maximum(np.abs(sym(P)[..., 0] - (P[..., 2] - 79) * .50) - 1.6, np.maximum(np.maximum(78.5 - P[..., 2], P[..., 2] - 98), P[..., 1] - 2)), .3), Gold=lambda P: np.minimum(disc(P, (0, -15.2, 74.5), 5.4, 1.2, (0, 1, .08)), torus(P, (0, -16.0, 74.5), 4.9, .8, (0, 1, .08)))),
    BowTie=dict(A=lambda P: smax(np.minimum(cone(P, V(1, -12.6, 93.5), V(8.6, -12.2, 93.5), 1.2, 4.8), cone(P, V(-1, -12.6, 93.5), V(-8.6, -12.2, 93.5), 1.2, 4.8)), np.abs(P[..., 1] + 12.6) - 2.0, 1.2), B=lambda P: blob(P, (0, -13.4, 93.5), (2.2, 2.4, 2.5), n=3)),
    FoxTail=dict(A=lambda P: smax(fox(P), plane(P, V(3.5, 35, 84), (0, -.3, 1)), .4), White=lambda P: smax(fox(P) - .1, -plane(P, V(3.5, 35, 84), (0, -.3, 1)), .4)),
    TurtleShell=dict(A=lambda P: carapace(P), B=lambda P: np.minimum(smax(carapace(P) - .9, plates(P), .5), smax(shell(blob(P, (0, 10, 76), (18.6, 14.5, 21.6)), 1.4), np.abs(P[..., 1] - 11.2) - 1.6, .8))))

GROUPS = {
    'hair': {'Hair_' + n: dict(Hair=f) for n, f in HAIR.items()},
    'face': {**{'Beard_' + n: dict(Hair=f) for n, f in BEARD.items()}, **{n: dict(Skin=f) for n, f in {**EARS, **NOSES}.items()}, **{'Face_' + n: s for n, s in FACE_ITEMS.items()}},
    'head': {'Head_' + n: s for n, s in HEAD_ITEMS.items()},
    'body': {'Body_' + n: s for n, s in BODY_ITEMS.items()}}
# These reach down over the jaw, so there is one for each shape of head, with the shape on the end of its name. The same ones have bOnJaw set in Wardrobe.cpp.
ON_JAW = ('Beard_Goatee', 'Beard_Full', 'Beard_Big', 'Face_NinjaMask')
def with_jaw(shape):
    """The head with another jaw, the way jaw_keys in model.py bends it."""
    def f(P): up = step(P[..., 2], 118, 129); return shape(P) * (1 - up) + usual_head(P) * up
    return f
usual_head = head

SHOWN = dict(Hair=(.10, .045, .02), Skin=(.80, .48, .30), A=(.85, .12, .08), B=(.95, .75, .10), White=(.95, .95, .97), Black=(.012, .010, .015), Gold=(1, .62, .05))
ROOM = {'hair': ((-50, -40, 82), (50, 48, 178)), 'face': ((-38, -44, 78), (38, 26, 139)), 'head': ((-46, -48, 106), (46, 44, 192)), 'body': ((-46, -26, 28), (46, 50, 118))}
FINE = {'hair': .9, 'face': .42, 'head': .7, 'body': .7}
KEEP, MOST = .4, 7000       # how much of the detail to keep, and the most faces any one colour of an item may have

def make(name, pieces, room, h):
    V_, F_, M_, slots = [], [], [], list(pieces); n0 = 0
    for i, f in enumerate(pieces.values()):
        p, faces = mesh(f, *room, h); assert len(p), name
        edge = np.minimum(p - V(*room[0]), V(*room[1]) - p).min()
        if edge < h: print('PART %s touches the edge of its box and is cut off' % name)
        p, faces = thin(p, faces, min(KEEP, MOST / (2 * len(faces)))); V_.append(p); F_ += [tuple(int(i_) + n0 for i_ in q) for q in faces]; M_ += [i] * len(faces); n0 += len(p)
    P = np.concatenate(V_); me = bpy.data.meshes.new('SM_' + name); me.from_pydata(P.tolist(), [], F_); ob = bpy.data.objects.new('SM_' + name, me); bpy.context.collection.objects.link(ob)
    for s in slots: me.materials.append(bpy.data.materials.get(s) or paint(s, SHOWN[s]))
    me.polygons.foreach_set('material_index', M_); me.polygons.foreach_set('use_smooth', [True] * len(F_))
    lo, hi = P[:, 2].min(), P[:, 2].max(); li = np.zeros(len(me.loops), int); me.loops.foreach_get('vertex_index', li)
    # UV0: across, and how far up the piece, for fading one colour into another. UV1: how far back, and the true height.
    for n, a in (('UV0', np.stack([P[:, 0] / 100 + .5, (P[:, 2] - lo) / (hi - lo)], 1)), ('UV1', np.stack([P[:, 1] / 100 + .5, P[:, 2] / 150], 1))): me.uv_layers.new(name=n).data.foreach_set('uv', a[li].ravel())
    me.update(); print('PART %-20s verts %6d faces %6d' % (name, len(P), len(F_))); return ob

if __name__ == '__main__':
    group = sys.argv[-1]; only = os.environ.get('JF_PARTS', ''); start(); os.makedirs(S + '/out', exist_ok=True)
    for name, pieces in GROUPS[group].items():
        if only and not any(o in name for o in only.split(',')): continue
        for jaw in [''] + (list(JAWS) if name in ON_JAW else []):
            head = with_jaw(JAWS[jaw]) if jaw else usual_head; full = name + ('_' + jaw if jaw else '')      # everything above is sculpted on whatever head is at the time
            ob = make(full, pieces, ROOM[group], FINE[group]); bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); bpy.context.view_layer.objects.active = ob
            bpy.ops.export_scene.fbx(filepath='%s/out/SM_%s.fbx' % (S, full), use_selection=True, object_types={'MESH'}, global_scale=1.0, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y', use_mesh_modifiers=False, mesh_smooth_type='FACE', path_mode='STRIP', bake_anim=False)
    if not only: bpy.ops.wm.save_as_mainfile(filepath='%s/out/wardrobe_%s.blend' % (S, group))
