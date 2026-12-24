"""Sculpts the two footballers and binds them to the rig. Writes footballers.blend."""
import bpy, sys, numpy as np
S = sys.argv[-1]; sys.path.insert(0, S)
from rig import Rig
from sdf import *
R = Rig(S + '/mocap.npz'); J = R.pos
L = lambda n: J(n + '_l'); 
def sym(P): Q = P.copy(); Q[..., 0] = np.abs(Q[..., 0]); return Q    # everything is built on the +X side and mirrored

HC = V(0, -1.5, 123)                       # centre of the head
def head(P):
    Q = sym(P)
    d = ellipsoid(P, HC, (24.0, 22.5, 24.5), n=2.35)
    d = smin(d, ball(Q, V(12.5, -11.5, 111.5), 9.5), 7)       # cheeks
    return smin(d, ball(P, V(0, -11, 105), 8.5), 9)           # chin
def headskin(P):
    Q = sym(P)
    ear = smax(ellipsoid(Q, V(24.5, 1.0, 119.5), (3.6, 5.4, 6.6), rot(z=-14)), -ellipsoid(Q, V(27.4, -1.2, 119.5), (1.9, 3.2, 4.2)), 1.0)
    d = smin(head(P), ear, 1.6)
    d = smin(d, ellipsoid(P, V(0, -25.2, 116.4), (2.7, 2.6, 2.3)), 1.6)     # nose
    return smin(d, cone(P, J('neck_01') + V(0, 0, -4), V(0, 0, 105), 6.6, 7.2), 3)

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
def armskin(P): return smax(smin(arm(P), hand(P), 1.8), -plane(sym(P), sh + (el - sh) * 0.45, el - sh), 0.6)      # nothing hidden under the sleeve
def legskin(P):
    Q = sym(P); d = union(3, cone(Q, hip, kn, 8.4, 6.2), cone(Q, kn, an, 6.0, 4.4), ball(Q, kn + V(0, -1.2, 0.5), 5.7)); return smax(d, -plane(Q, hip + (kn - hip) * 0.48, kn - hip), 0.6)

def torso(P):
    d = ellipsoid(P, V(0, 0.5, 84), (16.4, 12.0, 15), n=2.4)
    d = smin(d, ellipsoid(P, V(0, -0.6, 70), (15.6, 12.2, 17), n=2.4), 7)
    return d
def shirt(P):
    Q = sym(P); u = (el - sh)
    sleeve = cone(Q, sh + V(-3, 0, 1.2), sh + u * 0.92, 7.2, 7.5)
    sleeve = smax(sleeve, plane(Q, sh + u * 0.84, u), 1.0)
    d = smin(torso(P), sleeve, 5.0)
    d = smin(d, cone(Q, V(0, 1, 93), sh + V(-2, 0, 2.6), 6.6, 5.6), 4)       # trapezius
    d = smax(d, plane(P, V(0, 0, 57.0), (0, 0.05, -1)), 1.4)                 # hem
    return smax(d, -ball(P, V(0, -3.0, 101.5), 9.6), 1.0)                    # neckline
CROTCH = 51.5
def shorts(P):
    Q = sym(P); leg_end = hip + (kn - hip) * 0.70
    d = smin(ellipsoid(P, V(0, 0, 58.5), (15.2, 12.0, 9.5), n=2.5), cone(Q, hip + V(0.2, 0, 0), leg_end + V(1.0, -0.4, 0), 10.2, 10.6), 3.0)
    d = smax(d, -np.maximum(Q[..., 0] - 0.9, (P[..., 2] - CROTCH) * 0.8), 1.2)      # two legs, not a skirt
    return smax(d, plane(Q, leg_end, (kn - hip) + V(5, 0, 0)), 1.0)
def sock(P):
    Q = sym(P); top = kn + (an - kn) * 0.18
    d = cone(Q, top, an + V(0, 0, 1), 6.9, 5.6)
    d = smin(d, ellipsoid(Q, kn + (an - kn) * 0.42 + V(0, 1.6, 0), (6.4, 6.6, 8.5)), 3)
    d = smax(d, plane(Q, top, kn - an), 0.8)
    cuff = np.maximum(cone(Q, top + (an - kn) * 0.02, top + (an - kn) * 0.12, 7.7, 7.6), np.maximum(plane(Q, top + (kn-an)*0.0, kn - an), plane(Q, top + (an - kn) * 0.13, an - kn)))
    return smin(d, cuff, 0.7)
toe = bl_ + V(0.8, -5.2, 0.6)
def boot_body(P):
    Q = sym(P)
    d = union(4, ellipsoid(Q, an + V(0, 2.6, -2.2), (6.0, 6.6, 6.2)), ellipsoid(Q, (an + bl_) / 2 + V(0.2, 0, 0.2), (6.1, 9.0, 5.4)), ellipsoid(Q, bl_ + V(0.4, -1.4, 2.0), (6.7, 8.4, 4.9)), cone(Q, an + V(0, 0.5, 0), an + V(0, 0.8, 3.6), 5.8, 6.2))
    return smax(d, plane(Q, an + V(0, 0, 4.6), (0, 0.25, 1)), 0.9)
def boot(P): return smax(boot_body(P), -(P[..., 2] - 1.7), 0.5)
def sole(P):
    d = np.maximum(boot_body(P) - 0.55, np.maximum(P[..., 2] - 2.1, 0.7 - P[..., 2])); Q = sym(P); a = an
    for x, y in ((-3, 4.5), (3, 4.5), (-3.2, -12), (3.6, -12), (-2.8, -17.5), (3.6, -17.5)):
        c = V(a[0] + x + (0.9 if y < 0 else 0), a[1] + y, 0.8); d = np.minimum(d, cone(Q, c, c + V(0, 0, -0.1), 1.25, 1.0))
    return np.maximum(d, 0.05 - P[..., 2])

def decal(base, shape, out=0.45, depth=0.8, front=True):
    """A thin raised patch that follows the surface underneath, cut to a 2D shape seen from the front or back."""
    def f(P):
        s = base(P); q = np.stack([P[..., 0] if front else -P[..., 0], P[..., 2]], -1)
        side = P[..., 1] if front else -P[..., 1]
        return np.maximum(np.maximum(s - out, -s - depth), np.maximum(shape(q), side + 2))
    return f
def both(shape): return lambda Q: shape(np.stack([np.abs(Q[..., 0]), Q[..., 1]], -1))
EYE = (9.2, 119.6)
eye = both(lambda Q: ell2(Q, EYE, (3.7, 5.7)))
shine = lambda Q: np.minimum(np.minimum(ell2(Q, (EYE[0] - 1.2, EYE[1] + 2.4), (1.35, 1.7)), ell2(Q, (-EYE[0] - 1.2, EYE[1] + 2.4), (1.35, 1.7))), np.minimum(ell2(Q, (EYE[0] + 1.3, EYE[1] - 2.6), (0.7, 0.8)), ell2(Q, (-EYE[0] + 1.3, EYE[1] - 2.6), (0.7, 0.8))))
def brow(slope): return both(lambda Q: np.minimum(seg2(Q, (5.6, 129.0 - slope), (9.4, 130.6), 1.05), seg2(Q, (9.4, 130.6), (13.0, 129.2 + slope), 0.95)))
MOUTH = (0, 108.6)
mouth_curve = lambda x: 0.045 * x * x
mouth = lambda Q: np.maximum(np.abs(Q[..., 1] - MOUTH[1] - mouth_curve(Q[..., 0])) - 0.75 * np.sqrt(np.clip(1 - (Q[..., 0] / 5.6) ** 2, 0, 1)), np.abs(Q[..., 0]) - 5.6)
def ring2(c, r, w): return lambda Q: np.abs(ell2(Q, c, r)) - w
ten = lambda Q: np.minimum(np.minimum(seg2(Q, (-5.6, 72.5), (-5.6, 86.5), 1.45), seg2(Q, (-5.6, 86.5), (-8.2, 84.2), 1.35)), np.abs(np.linalg.norm((Q - np.array([3.4, 79.5])) / np.array([4.6, 7.2]), axis=-1) - 1) * 4.6 - 1.45)
nine = lambda Q: np.minimum(np.abs(np.linalg.norm((Q - np.array([0, 82.5])) / np.array([4.7, 4.6]), axis=-1) - 1) * 4.6 - 1.5, np.minimum(seg2(Q, (4.6, 82.5), (3.9, 76.5), 1.5), seg2(Q, (3.9, 76.5), (-0.6, 72.6), 1.5)))
def collar(P):
    s = shirt(P); n = ball(P, V(0, -3.0, 101.5), 9.6); return np.maximum(np.abs(np.maximum(s, -100)) - 0.75, np.abs(n - 0.9) - 1.0)
def cuffs(P):
    Q = sym(P); u = (el - sh); un = u / np.linalg.norm(u); end = sh + u * 0.84; a = (Q - end) @ un; near = cone(Q, sh, el, 9.6, 9.6)      # the sleeve only, never the chest
    return np.maximum(np.maximum(np.abs(shirt(P)) - 0.5, near), np.maximum(np.maximum(a + 0.2, -a - 2.2), 15.2 - Q[..., 0]))
def cap(P, grow=1.6): return head(P) - grow
def face_cut(P, z, tilt, depth): return -np.maximum(plane(P, V(0, -depth, z), (0, tilt, 1)), P[..., 1] * 0 - 1e3)
def hair_home(P):
    """A thick swept-over mop."""
    d = smax(cap(P, 2.4), -plane(P, V(0, -6, 122), (0, 0.95, 0.62)), 2.0)
    d = smin(d, ellipsoid(P, V(0, 5, 137), (23, 20, 14)), 4)
    rng = np.random.RandomState(5)
    for x, z, ang, ln in ((-15, 139, 40, 11), (-8, 141.5, 28, 12), (0, 142.5, 12, 13), (8, 142, -8, 13), (15, 139, -30, 11)):
        d = smin(d, ellipsoid(P, V(x, -17 + abs(x) * 0.42, z), (6.6, 7.6, ln * 0.62), rot(x=-28, y=ang)), 2.0)
    for x, y, z, r in ((-10, -4, 149, 7.5), (2, -8, 150.5, 8), (12, -2, 148.5, 7), (4, 8, 149, 8), (-8, 10, 146, 8), (16, 10, 141, 7), (-18, 8, 138, 7)):
        d = smin(d, ellipsoid(P, V(x, y, z), (r, r * 1.05, r * 0.62), rot(x=14 * np.sign(y), y=x * 1.4)), 2.2)
    Q = sym(P)
    d = smin(d, ellipsoid(Q, V(22.0, -4.5, 126), (3.2, 4.6, 7.0)), 2.0)        # sideburns
    return smin(d, ellipsoid(P, V(0, 19.5, 112), (15, 5.5, 9)), 4)
def hair_away(P):
    """Tight curls, short at the sides."""
    d = smax(cap(P, 1.3), -plane(P, V(0, -8, 124), (0, 0.95, 0.60)), 1.5)
    rng = np.random.RandomState(11); n = 120; i = np.arange(n) + 0.5
    ph = np.arccos(1 - i / n * 1.0); th = np.pi * (1 + 5 ** 0.5) * i
    for a, b in zip(ph, th):
        v = V(np.sin(a) * np.cos(b), np.sin(a) * np.sin(b), np.cos(a)); c = HC + V(0, 2.5, 9) + v * V(22.5, 20.5, 21.0) * rng.uniform(0.97, 1.04)
        if c[1] < -13 and c[2] < 137: continue
        if c[2] < 131: continue
        d = smin(d, ball(P, c, rng.uniform(4.0, 5.2)), 0.9)
    return d
def band(P): return np.maximum(np.abs(head(P) - 1.8) - 1.5, np.abs(plane(P, V(0, -20, 134.2), (0, 0.10, 1))) - 2.3)

# ---- skinning ------------------------------------------------------------------------------------------------------------
def step(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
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

# ---- assemble ------------------------------------------------------------------------------------------------------------
def conform(P0, xz, front=True):
    """Moves decal vertices to new x,z while keeping their height above the head."""
    P1 = P0.copy(); P1[:, 0] = xz[:, 0]; P1[:, 2] = xz[:, 1]; want = head(P0)
    for _ in range(14):
        e = 0.05; g = (head(P1 + V(0, e, 0)) - head(P1 - V(0, e, 0))) / (2 * e); P1[:, 1] -= np.clip((head(P1) - want) / np.where(np.abs(g) < .25, -.25, g), -2, 2)
    return P1
def keys_eye(P):
    c = np.sign(P[:, 0])[:, None] * V(EYE[0], 0)[None] + V(0, EYE[1])[None]; q = P[:, [0, 2]]; blink = q.copy(); blink[:, 1] = EYE[1] - 1.5 + (q[:, 1] - EYE[1]) * 0.12
    happy = q.copy(); x = (q[:, 0] - c[:, 0]) / 3.7; happy[:, 0] = c[:, 0] + x * 4.6; happy[:, 1] = EYE[1] + 1.8 - 3.4 * x * x + (q[:, 1] - EYE[1]) * 0.17
    return {'Blink': conform(P, blink), 'Happy': conform(P, happy)}
def keys_shine(P):
    k = keys_eye(P); return {n: Q + V(0, 4.0, 0) for n, Q in k.items()}          # tucked behind the lid
def keys_mouth(P):
    q = P[:, [0, 2]]; x = q[:, 0]; mid = MOUTH[1] + mouth_curve(x); low = np.clip((mid - q[:, 1]) / 0.75 + 0.35, 0, 1) * (q[:, 1] < mid + 0.2)
    sh_ = q.copy(); sh_[:, 1] -= low * 7.4 * np.sqrt(np.clip(1 - (x / 5.6) ** 2, 0, 1)); sh_[:, 1] += 1.2 - mouth_curve(x) * 0.55; sh_[:, 0] *= 1.08
    fr = q.copy(); fr[:, 1] -= 2 * mouth_curve(x) - 1.4; fr[:, 0] *= 0.86
    return {'Shout': conform(P, sh_), 'Frown': conform(P, fr)}
def keys_brow(P):
    q = P[:, [0, 2]]; up = q + V(0, 2.4); a = q.copy(); t = (np.abs(q[:, 0]) - 9.3) / 4; a[:, 1] += -1.2 + 2.0 * t; sad = q.copy(); sad[:, 1] += 1.4 - 2.2 * t
    return {'Shout': conform(P, up), 'Happy': conform(P, up), 'Focus': conform(P, a), 'Frown': conform(P, sad)}

B = ((-60, -40, -1), (60, 40, 165))
def box(z0, z1, x=32, y=30): return (-x, -y, z0), (x, y, z1)
def parts(home):
    return [
     ('Skin', headskin, box(90, 152), 1.0, w_head, None), ('Skin', armskin, box(38, 97, 48, 36), .62, w_arm, None), ('Skin', legskin, box(6, 66), 1.1, w_leg, None),
     ('Shirt', shirt, box(53, 101), .95, w_shirt, None), ('Trim', collar, box(88, 101, 20), .5, w_shirt, None), ('Trim', cuffs, box(62, 96, 36), .5, w_shirt, None),
     ('Shorts', shorts, box(34, 72), 1.0, w_leg, None), ('Socks', sock, box(4, 36), .9, w_leg, None), ('Boots', boot, box(0, 16, 26, 34), .8, w_boot, None), ('Soles', sole, box(-1, 4, 26, 34), .45, w_boot, None),
     ('Eyes', decal(headskin, eye, .5), box(112, 128, 15), .3, w_only('head'), keys_eye), ('Shine', decal(headskin, shine, .75, 0), box(114, 126, 13), .22, w_only('head'), keys_shine),
     ('Hair', decal(headskin, brow(0.1 if home else -0.5), .8), box(125, 135, 17), .3, w_only('head'), keys_brow), ('Mouth', decal(headskin, mouth, .4), box(105, 114, 8), .22, w_only('head'), keys_mouth),
     ('Number', decal(shirt, ten if home else nine, .4, .8, False), box(68, 92, 14), .32, w_shirt, None),
     ('Hair', hair_home if home else hair_away, box(98, 162, 34, 34), 1.0, w_only('head'), None)] + ([] if home else [('Trim', band, box(126, 142, 30), .75, w_only('head'), None)])
SLOTS = ['Skin', 'Shirt', 'Trim', 'Number', 'Shorts', 'Socks', 'Boots', 'Soles', 'Hair', 'Eyes', 'Shine', 'Mouth']
LOOK = {True: dict(Skin=(.80,.48,.30), Shirt=(.02,.30,.95), Trim=(.95,.95,.97), Number=(.95,.95,.97), Shorts=(.92,.92,.95), Socks=(.02,.30,.95), Boots=(1,.75,.05), Soles=(.05,.05,.07), Hair=(.10,.045,.02), Eyes=(.012,.01,.015), Shine=(1,1,1), Mouth=(.22,.03,.03)),
        False: dict(Skin=(.36,.17,.09), Shirt=(.95,.10,.06), Trim=(.97,.95,.92), Number=(.97,.95,.92), Shorts=(.05,.05,.07), Socks=(.95,.10,.06), Boots=(.05,.9,.75), Soles=(.95,.95,.97), Hair=(.95,.70,.22), Eyes=(.012,.01,.015), Shine=(1,1,1), Mouth=(.22,.03,.03))}

def build_armature():
    data = bpy.data.armatures.new('Armature'); ob = bpy.data.objects.new('Armature', data); bpy.context.collection.objects.link(ob); bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode='EDIT'); from mathutils import Matrix
    for i, n in enumerate(R.names):
        b = data.edit_bones.new(n); b.head = (0, 0, 0); b.tail = (0, 4, 0); b.matrix = Matrix(R.rest[i].tolist())
        if R.parent[i] >= 0: b.parent = data.edit_bones[R.names[R.parent[i]]]
    bpy.ops.object.mode_set(mode='OBJECT'); return ob

def build(home, arm):
    name = 'SKM_Footballer_' + ('Home' if home else 'Away'); V_, F_, M_, UV_, W_, K_ = [], [], [], [], {}, {}; n0 = 0
    for slot, f, (lo, hi), h, wf, kf in parts(home):
        p, faces = mesh(f, lo, hi, h, 0.12 if h < .5 else 0.0); V_.append(p); F_ += [tuple(int(i) + n0 for i in q) for q in faces]; M_ += [SLOTS.index(slot)] * len(faces)
        torso_mask = (np.abs(p[:, 0]) < 17).astype(float) if slot == 'Shirt' else np.zeros(len(p)); UV_.append((np.stack([p[:, 0] / 100 + .5, p[:, 2] / 150], 1), np.stack([torso_mask, p[:, 1] / 100 + .5], 1)))
        for b, w in wf(p).items(): W_.setdefault(b, []).append((n0, w))
        if kf:
            for k, q in kf(p).items(): K_.setdefault(k, []).append((n0, q))
        print('PART %-5s %-7s verts %6d faces %6d z %.1f..%.1f' % ('home' if home else 'away', slot, len(p), len(faces), p[:, 2].min() if len(p) else 0, p[:, 2].max() if len(p) else 0)); n0 += len(p)
    P = np.concatenate(V_); me = bpy.data.meshes.new(name); me.from_pydata(P.tolist(), [], F_); ob = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(ob)
    for s in SLOTS:
        m = bpy.data.materials.new(('H_' if home else 'A_') + s); m.use_nodes = True; c = LOOK[home][s]; b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (*c, 1); b.inputs['Roughness'].default_value = .3 if s in ('Eyes', 'Boots') else .7; m.diffuse_color = (*c, 1); me.materials.append(m)
    me.polygons.foreach_set('material_index', M_); me.polygons.foreach_set('use_smooth', [True] * len(F_))
    for ch in (0, 1):
        uv = me.uv_layers.new(name='UV%d' % ch); a = np.concatenate([u[ch] for u in UV_]); li = np.zeros(len(me.loops), int); me.loops.foreach_get('vertex_index', li); uv.data.foreach_set('uv', a[li].ravel())
    total = np.zeros(len(P)); full = {b: np.zeros(len(P)) for b in W_}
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
    ob.parent = arm; ob.modifiers.new('Armature', 'ARMATURE').object = arm; me.update(); print('MESH', name, len(P), len(F_)); return ob

bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.unit_settings.system = 'METRIC'; bpy.context.scene.unit_settings.scale_length = 0.01; bpy.context.scene.render.fps = 30
skel = build_armature(); build(True, skel); build(False, skel)
bpy.ops.wm.save_as_mainfile(filepath=S + '/footballers.blend')
