"""Sculpts the footballer in parts that can be swapped, and binds them to the rig. Writes footballers.blend.
wardrobe.py makes everything that is worn on top: hair, hats, glasses and so on."""
import bpy, os, sys, numpy as np
S = os.path.dirname(os.path.abspath(__file__)).replace('\\', '/'); sys.path.insert(0, S)
from rig import Rig
from sdf import *
R = Rig(S + '/mocap.npz'); J = R.pos
L = lambda n: J(n + '_l'); 
def sym(P): Q = P.copy(); Q[..., 0] = np.abs(Q[..., 0]); return Q    # everything is built on the +X side and mirrored

def step(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def unit(v): return v / np.linalg.norm(v)
HC = V(0, -1.5, 123)                       # centre of the head
def skull(P, cheek, cheek_r, chin, chin_r):
    d = ellipsoid(P, HC, (24.0, 22.5, 24.5), n=2.35)
    d = smin(d, ball(sym(P), V(*cheek), cheek_r), 7)
    return smin(d, ball(sym(P), V(*chin), chin_r), 9)
def head(P): return skull(P, (12.5, -11.5, 111.5), 9.5, (0, -11, 105), 8.5)
JAWS = {                                   # the other shapes a head can be. Only the jaw changes, so hair and hats fit them all
    'Round': lambda P: skull(P, (14.0, -10.0, 109.0), 12.0, (0, -10, 104.5), 10.5),
    'Square': lambda P: smin(ellipsoid(P, HC, (24.0, 22.5, 24.5), n=2.35), ellipsoid(P, V(0, -7.0, 107.5), (19.0, 14.5, 10.0), n=3.6), 7),
    'Sharp': lambda P: skull(P, (9.0, -12.0, 110.0), 8.0, (0, -12.5, 100.5), 6.0) + 2.4 * step(118 - P[..., 2], 0, 14) * step(np.abs(P[..., 0]), 6, 16)}
def headskin(P):
    return smin(head(P), cone(P, J('neck_01') + V(0, 0, -4), V(0, 0, 105), 6.6, 7.2), 3)

sh, el, wr = L('upperarm'), L('lowerarm'), L('hand')
hip, kn, an, bl_ = L('thigh'), L('calf'), L('foot'), L('ball')
def arm(P):
    Q = sym(P); return chain(Q, [(sh, 5.4), (el, 4.3), (wr, 3.5)], 2.0)
FING = {'index': 2.05, 'middle': 2.15, 'ring': 2.05, 'pinky': 1.85}
def hand(P):
    Q = sym(P); d = 1e3 * np.ones(P.shape[:-1])
    knuck = [L(f + '_01') for f in FING]
    palm = union(2.0, *[cone(Q, wr + (k - wr) * 0.25, k, 3.0, 2.6) for k in knuck])
    d = palm
    for f, r in FING.items():
        a, b, c = L(f + '_01'), L(f + '_02'), L(f + '_03'); tip = c + (c - b) * 0.85
        d = smin(d, chain(Q, [(a, r), (b, r), (c, r * 0.95), (tip, r * 0.85)], 0.6), 0.9)
    a, b, c = L('thumb_01'), L('thumb_02'), L('thumb_03'); tip = c + (c - b) * 0.9
    return smin(d, chain(Q, [(a, 2.7), (b, 2.4), (c, 2.2), (tip, 1.9)], 0.8), 1.8)
def armskin(cut): return lambda P: smax(smin(arm(P), hand(P), 1.8), -along(P, cut), 0.6)      # nothing hidden under the sleeve
def legskin(cut):
    def f(P):
        Q = sym(P); d = union(3, cone(Q, hip, kn, 8.4, 6.2), cone(Q, kn, an, 6.0, 4.4), ball(Q, kn + V(0, -1.2, 0.5), 5.7)); return smax(d, -plane(Q, hip + (kn - hip) * cut, kn - hip), 0.6)
    return f

def torso(P):
    d = ellipsoid(P, V(0, 0.5, 84), (16.4, 12.0, 15), n=2.4)
    d = smin(d, ellipsoid(P, V(0, -0.6, 70), (15.6, 12.2, 17), n=2.4), 7)
    return d
NECKLINE = (V(0, -3.0, 101.5), 9.6)
def bodice(d, P):
    d = smin(d, cone(sym(P), V(0, 1, 93), sh + V(-2, 0, 2.6), 6.6, 5.6), 4)  # trapezius
    d = smax(d, plane(P, V(0, 0, 57.0), (0, 0.05, -1)), 1.4)                 # hem
    return smax(d, -ball(P, *NECKLINE), 1.0)
def along(P, t):
    """Distance down the sleeve past the point t of the way from the shoulder to the elbow, or from there to the wrist when t is over 1."""
    a, b = (sh, el) if t <= 1 else (el, wr); return plane(sym(P), a + (b - a) * (t if t <= 1 else t - 1), b - a)
def shirt_short(P):
    Q = sym(P); u = (el - sh)
    sleeve = smax(cone(Q, sh + V(-3, 0, 1.2), sh + u * 0.92, 7.2, 7.5), along(P, 0.84), 1.0)
    return bodice(smin(torso(P), sleeve, 5.0), P)
def shirt_long(P):
    Q = sym(P); sleeve = chain(Q, [(sh + V(-3, 0, 1.2), 7.2), (sh + (el - sh) * 0.5, 7.0), (el, 6.3), (wr, 5.0)], 2.0)
    return bodice(smin(torso(P), smax(sleeve, along(P, 1.86), 1.0), 5.0), P)
def shirt_vest(P):
    Q = sym(P); d = bodice(smin(torso(P), ball(Q, sh + V(-4.0, 0, 1.0), 7.2), 4.0), P)
    return smax(d, np.minimum(along(P, 0.06), 11.0 - cone(Q, sh, el, 0, 0)), 1.0)      # the armhole
def collar(shirt): return lambda P: np.maximum(np.abs(np.maximum(shirt(P), -100)) - 0.75, np.abs(ball(P, *NECKLINE) - 0.9) - 1.0)
def cuffs(shirt, end, reach):
    """A band round the end of the sleeve only, never the chest."""
    def f(P):
        a = along(P, end); near = np.minimum(cone(sym(P), sh, el, reach, reach), cone(sym(P), el, wr, reach, reach))
        return np.maximum(np.maximum(np.abs(shirt(P)) - 0.5, near), np.maximum(np.maximum(a + 0.2, -a - 2.2), 15.2 - np.abs(P[..., 0])))
    return f
def armhole(P):
    a = along(P, 0.06); return np.maximum(np.maximum(np.abs(shirt_vest(P)) - 0.55, np.abs(a + 0.9) - 0.9), np.maximum(9.0 - np.abs(P[..., 0]), cone(sym(P), sh, el, 11.0, 11.0)))
CROTCH = 51.5
def shorts(end, flare=0.0):
    """end: how far down the thigh the legs reach."""
    def f(P):
        Q = sym(P); leg_end = hip + (kn - hip) * end
        d = smin(ellipsoid(P, V(0, 0, 58.5), (15.2, 12.0, 9.5), n=2.5), cone(Q, hip + V(0.2, 0, 0), leg_end + V(1.0, -0.4, 0), 10.2, 10.6 + flare), 3.0)
        d = smax(d, -np.maximum(Q[..., 0] - 0.9, (P[..., 2] - CROTCH) * 0.8), 1.2)      # two legs, not a skirt
        return smax(d, plane(Q, leg_end, (kn - hip) + V(5, 0, 0)), 1.0)
    return f
def shin(t): return kn + (an - kn) * t
def sock(top):
    """top: how far down the shin the sock starts."""
    def f(P):
        Q = sym(P); r = 6.9 - 1.2 * top; d = cone(Q, shin(top), an + V(0, 0, 1), r, 5.6)
        if top < 0.4: d = smin(d, ellipsoid(Q, shin(0.42) + V(0, 1.6, 0), (6.4, 6.6, 8.5)), 3)
        return smax(d, plane(Q, shin(top), kn - an), 0.8)
    return f
def sock_cuff(top):
    def f(P):
        Q = sym(P); r = 7.9 - 1.2 * top; return smax(smax(cone(Q, shin(top + 0.02), shin(top + 0.12), r, r - 0.1), plane(Q, shin(top - 0.01), kn - an), 0.8), plane(Q, shin(top + 0.13), an - kn), 0.5)
    return f
def knee(up, down, r0, r1):
    def f(P):
        Q = sym(P); t = unit(kn - hip); c = unit(an - kn); a, b = kn - t * up, kn + c * down
        d = smin(cone(Q, a, kn + V(0, -0.9, 0), r0, r1 + .5), cone(Q, kn + V(0, -0.9, 0), b, r1 + .5, r1), 1.5); return smax(smax(d, plane(Q, a, -t), 0.9), plane(Q, b, c), 0.9)
    return f
def kneecap(P): Q = sym(P); return smax(ellipsoid(Q, kn + V(0, -6.4, 0.4), (4.6, 2.6, 5.0)), -cone(Q, kn, an, 5.4, 5.4), 0.4)
def boot_body(P):
    Q = sym(P)
    d = union(4, ellipsoid(Q, an + V(0, 2.6, -2.2), (6.0, 6.6, 6.2)), ellipsoid(Q, (an + bl_) / 2 + V(0.2, 0, 0.2), (6.1, 9.0, 5.4)), ellipsoid(Q, bl_ + V(0.4, -1.4, 2.0), (6.7, 8.4, 4.9)), cone(Q, an + V(0, 0.5, 0), an + V(0, 0.8, 3.6), 5.8, 6.2))
    return smax(d, plane(Q, an + V(0, 0, 4.6), (0, 0.25, 1)), 0.9)
def hightop_body(P):
    Q = sym(P); return smin(boot_body(P), smax(cone(Q, an, an + V(0, 1.4, 12), 6.0, 6.9), plane(Q, an + V(0, 0, 11.0), (0, 0.3, 1)), 0.9), 2.0)
def above(body, z): return lambda P: smax(body(P), -(P[..., 2] - z), 0.5)
def studs(P):
    d = np.maximum(boot_body(P) - 0.55, np.maximum(P[..., 2] - 2.1, 0.7 - P[..., 2])); Q = sym(P); a = an
    for x, y in ((-3, 4.5), (3, 4.5), (-3.2, -12), (3.6, -12), (-2.8, -17.5), (3.6, -17.5)):
        c = V(a[0] + x + (0.9 if y < 0 else 0), a[1] + y, 0.8); d = np.minimum(d, cone(Q, c, c + V(0, 0, -0.1), 1.25, 1.0))
    return np.maximum(d, 0.05 - P[..., 2])
def flat_sole(P): return smax(smax(boot_body(P) - 0.9, P[..., 2] - 3.4, 0.6), 0.05 - P[..., 2], 0.4)
def laces(body, n=3):
    """Bars across the top of the foot."""
    def f(P):
        Q = sym(P); s = body(P); u = unit(V(0, -1, -0.42)); a = (Q - (an + V(0.2, -4.6, 2.6))) @ u; bars = np.min([np.abs(a - 2.5 * i) - 0.62 for i in range(n)], axis=0)
        return smax(smax(np.abs(s - 0.25) - 0.75, bars, 0.4), np.maximum(np.abs(Q[..., 0] - an[0] - 0.3) - 2.7, 3.5 - P[..., 2]), 0.4)
    return f
def toecap(P): Q = sym(P); return smax(np.abs(boot_body(P) - 0.2) - 0.6, np.maximum(P[..., 1] - (bl_[1] - 4.6), 2.6 - P[..., 2]), 0.4)
def glove(P): return smax(smin(hand(P) - 0.75, cone(sym(P), wr + (el - wr) * 0.1, wr, 4.6, 4.2), 2.0), -plane(sym(P), wr + (el - wr) * 0.12, wr - el), 0.5)
def glove_cuff(P): Q = sym(P); return smax(cone(Q, wr + (el - wr) * 0.3, wr, 5.3, 4.9), np.abs(plane(Q, wr + (el - wr) * 0.17, el - wr)) - 1.7, 0.7)
def armband(P): return smax(np.abs(cone(P, sh, el, 8.0, 8.1)) - 0.7, np.abs(plane(P, sh + (el - sh) * 0.55, el - sh)) - 2.7, 0.6)

# ---- skinning ------------------------------------------------------------------------------------------------------------
def w_leg(P, bend=6.0):
    """pelvis -> thigh -> calf -> foot"""
    out = {}
    for s, sg in (('_l', 1), ('_r', -1)):
        m = (P[:, 0] * sg >= 0).astype(float); Q = P * V(sg, 1, 1)
        t = (kn - hip) / np.linalg.norm(kn - hip); c = (an - kn) / np.linalg.norm(an - kn)
        dk = 0.5 * ((Q - kn) @ t + (Q - kn) @ c); mid = step(Q[:, 0], -1.0, 3.5); th = step((Q - hip) @ t, -6, 9) * (mid + (1 - mid) * step(CROTCH - Q[:, 2], -3, 2))
        ca = step(dk, -bend, bend); fo = step((Q - an) @ c, -5.5, 0.5)
        out['pelvis'] = out.get('pelvis', 0) + m * (1 - th)
        out['thigh' + s] = m * th * (1 - ca); out['calf' + s] = m * th * ca * (1 - fo); out['foot' + s] = m * th * ca * fo
    return out
def w_boot(P):
    out = {}
    for s, sg in (('_l', 1), ('_r', -1)):
        m = (P[:, 0] * sg >= 0).astype(float); b = step(-(P[:, 1] - bl_[1]), -3.5, 3.5)
        cf = step(P[:, 2], an[2] - 0.5, an[2] + 4.5) * 0.6
        out['calf' + s] = m * cf * (1 - b); out['foot' + s] = m * (1 - b) * (1 - cf); out['ball' + s] = m * b
    return out
SPINE = ['pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'neck_01', 'neck_02', 'head']
def w_spine(P, top='spine_05'):
    zs = [J(n)[2] for n in SPINE[:SPINE.index(top) + 1]]; out = {}; rem = np.ones(len(P))
    for i in range(len(zs) - 1, 0, -1):
        w = rem * step(P[:, 2], zs[i] - 5, zs[i] + 5); out[SPINE[i]] = w; rem = rem - w
    out['pelvis'] = rem; return out
def w_shirt(P):
    base = w_spine(P); out = {}; tot = np.zeros(len(P))
    for s, sg in (('_l', 1), ('_r', -1)):
        Q = P * V(sg, 1, 1); u = (el - sh) / np.linalg.norm(el - sh)
        along = (Q - sh) @ u; off = np.linalg.norm(Q - sh - np.maximum(along, 0)[:, None] * u, axis=1)      # the flank is near the arm but does not belong to it
        a = step(along, -7.0, 5.5) * step(Q[:, 0], 8, 16) * (1 - step(off, 8.4, 12.5)); cl = step(Q[:, 0], 3, 13) * step(Q[:, 2], 80, 92) * (1 - a) * 0.65
        out['upperarm' + s] = a; out['clavicle' + s] = cl; tot += a + cl
    for k, w in base.items(): out[k] = w * (1 - tot)
    return out
def w_arm(P):
    out = {}
    for s, sg in (('_l', 1), ('_r', -1)):
        m = (P[:, 0] * sg >= 0).astype(float); Q = P * V(sg, 1, 1)
        u = (el - sh) / np.linalg.norm(el - sh); f = (wr - el) / np.linalg.norm(wr - el); ln = np.linalg.norm(wr - el)
        lo = step(0.5 * ((Q - el) @ u + (Q - el) @ f), -4, 4); ha = step((Q - wr) @ f, -2.5, 2.0); tw = step((Q - el) @ f, ln * 0.35, ln * 0.95)
        out['upperarm' + s] = m * (1 - lo); out['lowerarm' + s] = m * lo * (1 - ha) * (1 - tw); out['lowerarm_twist_01' + s] = m * lo * (1 - ha) * tw
        # hand: nearest finger chain, blended down its joints
        hw = m * lo * ha; segs = {}
        for g in ('thumb', 'index', 'middle', 'ring', 'pinky'):
            a, b, c = L(g + '_01'), L(g + '_02'), L(g + '_03'); tip = c + (c - b) * 0.9
            segs[g] = np.min([cone(Q, a, b, 0, 0), cone(Q, b, c, 0, 0), cone(Q, c, tip, 0, 0)], axis=0)
        D = np.stack(list(segs.values()), 1); I = 1 / np.maximum(D, 0.25) ** 6; I /= I.sum(1, keepdims=True); used = np.zeros(len(P))
        for gi, g in enumerate(segs):
            a, b, c = L(g + '_01'), L(g + '_02'), L(g + '_03'); x = (b - a) / np.linalg.norm(b - a); y = (c - b) / np.linalg.norm(c - b)
            w1 = step((Q - a) @ x, -1.6, 1.2); w2 = step((Q - b) @ (x + y) / 2, -1.0, 1.0); w3 = step((Q - c) @ y, -0.8, 0.8); g0 = hw * I[:, gi] * w1
            out[g + '_01' + s] = g0 * (1 - w2); out[g + '_02' + s] = g0 * w2 * (1 - w3); out[g + '_03' + s] = g0 * w2 * w3; used += g0
        out['hand' + s] = hw - used
    return out
def w_head(P): 
    n = step(P[:, 2], 93, 101); return {'head': n, 'neck_01': 1 - n}
def w_only(b): return lambda P: {b: np.ones(len(P))}
def w_sleeve(P):
    """A long sleeve: the shirt down to the elbow, then the forearm."""
    out = w_shirt(P)
    for s, sg in (('_l', 1), ('_r', -1)):
        Q = P * V(sg, 1, 1); u, f = unit(el - sh), unit(wr - el); lo = step(0.5 * ((Q - el) @ u + (Q - el) @ f), -4, 4) * step(Q[:, 0], 8, 16); tw = step((Q - el) @ f, 6, 20)
        near = 1 - step(cone(Q, el, wr, 0, 0), 10, 13); lo = lo * near
        for k in out: out[k] = out[k] * (1 - lo)
        out['lowerarm' + s] = lo * (1 - tw); out['lowerarm_twist_01' + s] = lo * tw
    return out

# ---- assemble ------------------------------------------------------------------------------------------------------------
def jaw_keys(P):
    """The head's other shapes. Each point slides straight out from the middle of the head on to the new surface."""
    from_middle = P - HC; keep = step(P[:, 2], 118, 129); skin = 1 - step(np.abs(head(P)), 0.3, 1.6); out = {}
    for name, shape in JAWS.items():
        k = np.ones(len(P)); want = head(P)
        for _ in range(20): k -= np.clip((shape(HC + from_middle * k[:, None]) - want) / 24.0, -0.1, 0.1)
        out[name] = HC + from_middle * (1 + (k - 1) * (1 - keep) * skin)[:, None]
    return out

def box(z0, z1, x=32, y=30): return (-x, -y, z0), (x, y, z1)
ARMS, HEAD = box(38, 97, 48, 36), box(90, 152)
FEET, SHINS = box(0, 16, 26, 34), box(4, 36)
def shirt(shape, sleeve_w, skin_from, trims): return [('Shirt', shape, box(53, 101, 40, 30), .95, sleeve_w, None), ('Trim', collar(shape), box(88, 101, 20), .5, w_shirt, None)] + trims + [('Skin', armskin(skin_from), ARMS, .62, w_arm, None)]
def legs(end, flare=0.0): return [('Shorts', shorts(end, flare), box(28, 72), 1.0, w_leg, None), ('Skin', legskin(end - .22), box(6, 66), 1.1, w_leg, None)]
def pair(slot, shape, where, h, weights): return [(slot, shape, where, h, weights, None)]
def socks(top): return pair('Sock', sock(top), SHINS, .9, w_leg) + pair('Cuff', sock_cuff(top), SHINS, .7, w_leg)
# Slots ending in * are split into a left and a right one, so that each foot can have its own colour.
PARTS = {
    'Body': [('Head', headskin, HEAD, 1.0, w_head, jaw_keys)],
    'Shirt_Short': shirt(shirt_short, w_shirt, .45, [('Trim', cuffs(shirt_short, .84, 9.6), box(62, 96, 36), .5, w_shirt, None)]),
    'Shirt_Long': shirt(shirt_long, w_sleeve, 1.7, [('Trim', cuffs(shirt_long, 1.86, 7.2), box(38, 96, 44), .5, w_sleeve, None)]),
    'Shirt_Vest': shirt(shirt_vest, w_shirt, -.05, [('Trim', armhole, box(72, 101, 26), .45, w_shirt, None)]),
    'Shorts_Regular': legs(.70), 'Shorts_Short': legs(.50), 'Shorts_Long': legs(.97, .6), 'Shorts_Mini': legs(.30),
    'Socks_Long': socks(.18), 'Socks_Crew': socks(.48), 'Socks_Ankle': socks(.74),
    'Knees_Pads': pair('Knee', knee(4.6, 4.6, 7.8, 7.5), box(20, 50), .8, w_leg) + pair('Knee', kneecap, box(20, 50), .6, w_leg),
    'Knees_Sleeves': pair('Knee', knee(11.0, 9.0, 9.2, 7.3), box(14, 56), .8, w_leg),
    'Boots_Classic': pair('Boot', above(boot_body, 1.7), FEET, .8, w_boot) + [('Trim', laces(above(boot_body, 1.7)), FEET, .35, w_boot, None), ('Sole', studs, box(-1, 4, 26, 34), .45, w_boot, None)],
    'Boots_HighTop': pair('Boot', above(hightop_body, 1.7), box(0, 24, 26, 34), .8, w_boot) + [('Trim', laces(above(hightop_body, 1.7)), FEET, .35, w_boot, None), ('Sole', studs, box(-1, 4, 26, 34), .45, w_boot, None)],
    'Boots_Trainers': pair('Boot', above(boot_body, 3.0), FEET, .8, w_boot) + [('Trim', laces(above(boot_body, 3.0)), FEET, .35, w_boot, None), ('Trim', toecap, FEET, .4, w_boot, None), ('Sole', flat_sole, box(-1, 6, 28, 36), .5, w_boot, None)],
    'Gloves': [('Glove', glove, ARMS, .6, w_arm, None), ('Trim', glove_cuff, ARMS, .5, w_arm, None)],
    'Armband': [('Band', armband, ((0, -30, 50), (44, 30, 97)), .5, w_only('upperarm_l'), None)]}
SPLIT = ('Sock', 'Cuff', 'Knee', 'Boot')
LOOK = dict(Head=(.80,.48,.30), Skin=(.80,.48,.30), Shirt=(.02,.30,.95), Trim=(.95,.95,.97), Shorts=(.92,.92,.95), Sock=(.02,.30,.95), Cuff=(.95,.95,.97), Knee=(.05,.05,.07), Boot=(1,.75,.05), Sole=(.05,.05,.07), Glove=(.1,.1,.12), Band=(1,.75,.05))

def paint(slot, colour, rough=.7):
    m = bpy.data.materials.new(slot); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (*colour, 1); b.inputs['Roughness'].default_value = rough; m.diffuse_color = (*colour, 1); return m
def thin(p, faces, keep):
    """Drops the triangles a smooth shape can do without."""
    if keep >= 1 or not len(p): return p, faces
    me = bpy.data.meshes.new('thin'); me.from_pydata(p.tolist(), [], faces); ob = bpy.data.objects.new('thin', me); bpy.context.collection.objects.link(ob)
    mod = ob.modifiers.new('thin', 'DECIMATE'); mod.ratio = keep; me2 = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    q = np.zeros(len(me2.vertices) * 3); me2.vertices.foreach_get('co', q); f = [tuple(x.vertices) for x in me2.polygons]
    bpy.data.objects.remove(ob); bpy.data.meshes.remove(me); bpy.data.meshes.remove(me2); return q.reshape(-1, 3), f

def build_armature():
    data = bpy.data.armatures.new('Armature'); ob = bpy.data.objects.new('Armature', data); bpy.context.collection.objects.link(ob); bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode='EDIT'); from mathutils import Matrix
    for i, n in enumerate(R.names):
        b = data.edit_bones.new(n); b.head = (0, 0, 0); b.tail = (0, 4, 0); b.matrix = Matrix(R.rest[i].tolist())
        if R.parent[i] >= 0: b.parent = data.edit_bones[R.names[R.parent[i]]]
    bpy.ops.object.mode_set(mode='OBJECT'); return ob

def build(part, pieces, arm):
    name = 'SKM_' + part; V_, F_, M_, UV_, W_, K_, slots = [], [], [], [], {}, {}, []; n0 = 0
    def slot_of(s):
        if s not in slots: slots.append(s)
        return slots.index(s)
    for slot, f, (lo, hi), h, wf, kf in pieces:
        p, faces = thin(*mesh(f, lo, hi, h), .5); V_.append(p); F_ += [tuple(int(i) + n0 for i in q) for q in faces]
        M_ += [slot_of(slot + ('L' if p[q[0], 0] > 0 else 'R')) for q in faces] if slot in SPLIT else [slot_of(slot)] * len(faces)
        UV_.append((np.stack([p[:, 0] / 100 + .5, p[:, 2] / 150], 1), np.stack([np.zeros(len(p)), p[:, 1] / 100 + .5], 1)))      # where it is, seen from the front, and how far back
        for b, w in wf(p).items(): W_.setdefault(b, []).append((n0, w))
        if kf:
            for k, q in kf(p).items(): K_.setdefault(k, []).append((n0, q))
        print('PART %-15s %-6s verts %6d faces %6d z %.1f..%.1f' % (part, slot, len(p), len(faces), p[:, 2].min(), p[:, 2].max())); n0 += len(p)
    P = np.concatenate(V_); me = bpy.data.meshes.new(name); me.from_pydata(P.tolist(), [], F_); ob = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(ob)
    for s in slots: me.materials.append(bpy.data.materials.get(s) or paint(s, LOOK[s[:-1] if s[:-1] in SPLIT else s]))
    me.polygons.foreach_set('material_index', M_); me.polygons.foreach_set('use_smooth', [True] * len(F_))
    for ch in (0, 1):
        uv = me.uv_layers.new(name='UV%d' % ch); a = np.concatenate([u[ch] for u in UV_]); li = np.zeros(len(me.loops), int); me.loops.foreach_get('vertex_index', li); uv.data.foreach_set('uv', a[li].ravel())
    full = {b: np.zeros(len(P)) for b in W_}
    for b, l in W_.items():
        for o, w in l: full[b][o:o + len(w)] += np.clip(w, 0, None)
    A = np.stack(list(full.values()), 1); keep = np.argsort(-A, 1)[:, 4:]; np.put_along_axis(A, keep, 0, 1); A /= A.sum(1, keepdims=True)
    for j, b in enumerate(full):
        vg = ob.vertex_groups.new(name=b)
        for i in np.nonzero(A[:, j] > .004)[0]: vg.add([int(i)], float(A[i, j]), 'REPLACE')
    if K_:
        ob.shape_key_add(name='Basis')
        for k, l in K_.items():
            Q = P.copy()
            for o, q in l: Q[o:o + len(q)] = q
            sk = ob.shape_key_add(name=k); sk.data.foreach_set('co', Q.ravel()); sk.value = 0
    ob.parent = arm; ob.modifiers.new('Armature', 'ARMATURE').object = arm; me.update(); return ob

def start():
    bpy.ops.wm.read_factory_settings(use_empty=True); u = bpy.context.scene.unit_settings; u.system = 'METRIC'; u.scale_length = 0.01; bpy.context.scene.render.fps = 30
if __name__ == '__main__':
    only = os.environ.get('JF_PARTS', ''); start(); skel = build_armature()      # JF_PARTS=Shirt builds just the shirts, for trying things out
    for part, pieces in PARTS.items():
        if part.startswith(only): build(part, pieces, skel)
    bpy.ops.wm.save_as_mainfile(filepath=S + '/footballers.blend')
