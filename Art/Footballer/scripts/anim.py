"""Fits Epic's captured strides to the footballer and poses the football moves. Writes animated.blend.
Axes: front -Y, left +X. Angles in degrees: pitch + leans forward, yaw + turns left, roll + leans left."""
import bpy, sys, numpy as np
S = sys.argv[-1]; sys.path.insert(0, S)
from rig import Rig
from mathutils import Matrix
FPS = 60; bpy.context.scene.render.fps = FPS
R = Rig(S + '/mocap.npz'); N = R.names; X = R.ix; P0 = R.rest[:, :3, 3]; R0 = R.rest[:, :3, :3]; npz = np.load(S + '/mocap.npz')
unit = lambda v: v / max(np.linalg.norm(v), 1e-9)
def rx(a): a = np.radians(a); c, s = np.cos(a), np.sin(a); return np.array([[1,0,0],[0,c,-s],[0,s,c]])
def ry(a): a = np.radians(a); c, s = np.cos(a), np.sin(a); return np.array([[c,0,s],[0,1,0],[-s,0,c]])
def rz(a): a = np.radians(a); c, s = np.cos(a), np.sin(a); return np.array([[c,-s,0],[s,c,0],[0,0,1]])
def eul(p, y, r): return rz(y) @ rx(p) @ ry(r)
# ---- quaternions
def m2q(M): return np.array(Matrix(M.tolist()).to_quaternion())
def q2m(q): q = q / np.linalg.norm(q); w, x, y, z = q; return np.array([[1-2*(y*y+z*z),2*(x*y-w*z),2*(x*z+w*y)],[2*(x*y+w*z),1-2*(x*x+z*z),2*(y*z-w*x)],[2*(x*z-w*y),2*(y*z+w*x),1-2*(x*x+y*y)]])
def slerp(a, b, t):
    if a @ b < 0: b = -b
    q = a * (1 - t) + b * t; return q / np.linalg.norm(q)
def qmul(a, b): w,x,y,z = a; W,Xx,Y,Z = b; return np.array([w*W-x*Xx-y*Y-z*Z, w*Xx+x*W+y*Z-z*Y, w*Y-x*Z+y*W+z*Xx, w*Z+x*Y-y*Xx+z*W])
def qpow(q, k):
    q = q if q[0] >= 0 else -q; a = np.arccos(np.clip(q[0], -1, 1)); s = np.sin(a)
    return q if s < 1e-6 else np.concatenate([[np.cos(a * k)], q[1:] / s * np.sin(a * k)])
conj = lambda q: q * np.array([1, -1, -1, -1])

def globals_from(local_rot, pelvis_pos):
    G = np.tile(np.eye(4), (len(N), 1, 1))
    for i in range(1, len(N)):
        L = np.eye(4); L[:3, :3] = local_rot[i]; L[:3, 3] = pelvis_pos if N[i] == 'pelvis' else R.local[i][:3, 3]; G[i] = G[R.parent[i]] @ L
    return G
SOLE = [('foot', np.array([0, 6.0, -7.2])), ('ball', np.array([0, 0.0, -1.6])), ('ball', np.array([0, -8.0, -1.4]))]
def clearance(G):
    """Lowest point of the boots."""
    return min((G[X[b + s]][:3, :3] @ R0[X[b + s]].T @ off + G[X[b + s]][:3, 3])[2] for b, off in SOLE for s in ('_l', '_r'))
def fix_ik(G):
    for s in 'lr': G[X['ik_foot_' + s]] = G[X['foot_' + s]]; G[X['ik_hand_' + s]] = G[X['hand_' + s]]
    G[X['ik_foot_root']] = G[X['ik_hand_root']] = np.eye(4); G[X['ik_hand_gun']] = G[X['hand_r']]; return G

# ---- captured clips ------------------------------------------------------------------------------------------------------
def source(name):
    A = npz['anim_' + name].astype(float); src = np.tile(np.eye(4), (len(A), len(N), 1, 1))
    for i in range(1, len(N)): src[:, i] = A[:, R.src_index[i] if False else SRC[i]]
    return src
allnames = [str(n) for n in npz['names']]; SRC = [None] + [allnames.index(n) for n in N[1:]]
def locals_of(G):
    L = np.zeros((len(G), len(N), 4)); pel = G[:, X['pelvis'], :3, 3]
    for i in range(1, len(N)):
        p = R.parent[i]
        for f in range(len(G)): L[f, i] = m2q(G[f, p, :3, :3].T @ G[f, i, :3, :3])
    L[:, 0] = [1, 0, 0, 0]; return L, pel
def sample(L, pel, t):
    i = int(np.floor(t)); a = t - i; j = min(i + 1, len(L) - 1); return np.array([slerp(L[i, b], L[j, b], a) for b in range(len(N))]), pel[i] * (1 - a) + pel[j] * a
LEG = 60 / R.src_rest[X['pelvis']][2, 3]
LIMBS = {'thigh': 1, 'calf': 1, 'foot': 1, 'ball': 1}
def loop(name, cycles, length, out=32, legs=1.0, arms=1.0, lean=0.0, bob=1.0, elbows=0.0):
    G = source(name); L, pel = locals_of(G); cyc = length / cycles
    d = G[:, X['foot_l'], 2, 3] - G[:, X['foot_r'], 2, 3]; k = np.arange(int(round(cyc * 1000))) / 1000; w = np.interp(k, np.arange(len(d)), d); ph = np.angle(np.sum(w * np.exp(-2j * np.pi * k / cyc)))
    t0 = (-ph / (2 * np.pi)) % 1 * cyc
    if t0 + 2 * cyc > len(G) - 1.01: t0 = max(0, t0 - cyc)
    frames = []
    for u in np.arange(out + 1) / out:
        qa, pa = sample(L, pel, min(t0 + cyc * (u + 1), len(G) - 1.001)); qb, pb = sample(L, pel, t0 + cyc * u); frames.append((np.array([slerp(qa[b], qb[b], u) for b in range(len(N))]), pa * (1 - u) + pb * u))
    Q = np.array([f[0] for f in frames]); PP = np.array([f[1] for f in frames])
    mean = Q[0].copy()
    for b in range(len(N)):
        q = np.array([v if v @ Q[0, b] >= 0 else -v for v in Q[:-1, b]]); mean[b] = q.mean(0) / np.linalg.norm(q.mean(0))
        n = N[b][:-2]; k_ = legs if n in ('thigh', 'calf') else arms if n in ('upperarm', 'lowerarm', 'clavicle') else 1
        if k_ != 1: Q[:, b] = [qmul(mean[b], qpow(qmul(conj(mean[b]), v), k_)) for v in Q[:, b]]
    srcc = [min((g[X[b + s]][:3, :3] @ R.src_rest[X[b + s]][:3, :3].T @ o + g[X[b + s]][:3, 3])[2] for b, o in (('foot', np.array([0, 5., -8])), ('ball', np.array([0, 0., -1])), ('ball', np.array([0, -6., -1]))) for s in ('_l', '_r')) for g in [G[min(int(t0 + cyc * u), len(G) - 1)] for u in np.arange(out + 1) / out]]
    srcc = np.array(srcc); srcc = np.maximum(srcc - srcc.min(), 0) * LEG * bob; srcc[-1] = srcc[0]; srcc = (np.roll(srcc[:-1], 1) + srcc[:-1] * 2 + np.roll(srcc[:-1], -1)) / 4; srcc = np.append(srcc, srcc[0])
    out_ = []; cx = PP[:-1, :2].mean(0)
    for f in range(out + 1):
        rot = np.array([q2m(q) for q in Q[f]]); pp = np.array([(PP[f, 0] - cx[0]) * LEG, (PP[f, 1] - cx[1]) * LEG, 60.0]); g = globals_from(rot, pp)
        if lean: g = tilt_upper(g, lean)
        g[1:, 2, 3] += srcc[f] - clearance(g); out_.append(fix_ik(g))
    return np.array(out_)
def tilt_upper(G, deg):
    """Leans the trunk about the hips; the legs stay as captured."""
    M = np.eye(4); c = G[X['pelvis']][:3, 3]; H = G.copy(); up = [i for i in range(len(N)) if under(i, 'spine_01')]
    for i in up:
        T = np.eye(4); k = {'spine_01': .4, 'spine_02': .7}.get(N[i], 1.0) * (0.55 if under(i, 'neck_01') else 1.0); T[:3, :3] = rx(deg); T[:3, 3] = c - T[:3, :3] @ c; H[i] = T @ G[i]
    h = X['neck_01']; fix = rx(-deg * .6); c2 = H[h][:3, 3].copy()
    for i in up:
        if under(i, 'neck_01'): T = np.eye(4); T[:3, :3] = fix; T[:3, 3] = c2 - fix @ c2; H[i] = T @ H[i]
    return H
def under(i, n):
    while i >= 0:
        if N[i] == n: return True
        i = R.parent[i]
    return False
def straight(name, legs=1.0):
    """A whole clip, foot height kept."""
    G = source(name); L, pel = locals_of(G); out = []
    for f in range(len(G)):
        rot = np.array([q2m(q) for q in L[f]]); pp = np.array([pel[f, 0] * LEG, (pel[f, 1] - R.src_rest[X['pelvis']][1, 3]) * LEG, 60.0]); g = globals_from(rot, pp); g[1:, 2, 3] -= clearance(g); out.append(fix_ik(g))
    return np.array(out)

# ---- posed moves ---------------------------------------------------------------------------------------------------------
AN = {s: P0[X['foot_' + s]] for s in 'lr'}
DEF = dict(pel=(0, 0, 0), hip=(0, 0, 0), spine=(0, 0, 0), head=(0, 0, 0), curl=(.35,),
           Lf=(11, 1, 8.2), Rf=(-11, 1, 8.2), Lr=(0, 8, 0), Rr=(0, -8, 0), Lk=(.18, -1, 0), Rk=(-.18, -1, 0), Lt=(0,), Rt=(0,),
           Lh=(8, -5, -25), Rh=(-8, -5, -25), Le=(.55, .8, -.1), Re=(-.55, .8, -.1), Lw=(0, 0, 0), Rw=(0, 0, 0), shrug=(0,))
def pchip(ts, vs, t):
    ts = np.array(ts, float); vs = np.array(vs, float)
    if len(ts) == 1 or t <= ts[0]: return vs[0]
    if t >= ts[-1]: return vs[-1]
    h = np.diff(ts); d = np.diff(vs, axis=0) / h[:, None]; m = np.zeros_like(vs)
    for i in range(1, len(ts) - 1):
        same = d[i-1] * d[i] > 0; w1, w2 = 2*h[i]+h[i-1], h[i]+2*h[i-1]
        with np.errstate(divide='ignore', invalid='ignore'): m[i] = np.where(same, (w1 + w2) / (w1 / np.where(d[i-1] == 0, 1, d[i-1]) + w2 / np.where(d[i] == 0, 1, d[i])), 0)
    i = min(np.searchsorted(ts, t, 'right') - 1, len(h) - 1); u = (t - ts[i]) / h[i]
    return (1+2*u)*(1-u)**2*vs[i] + u*(1-u)**2*h[i]*m[i] + u*u*(3-2*u)*vs[i+1] + u*u*(u-1)*h[i]*m[i+1]
def frame(u, f): u = unit(u); f = unit(f - u * (f @ u)); return np.stack([u, f, np.cross(u, f)], 1)
def two_bone(H, T, a, b, pole):
    d = T - H; l = np.clip(np.linalg.norm(d), abs(a - b) + .5, (a + b) * .9985); u = unit(d); x = (a*a - b*b + l*l) / (2*l); h = np.sqrt(max(a*a - x*x, 0)); p = unit(pole - u * (pole @ u)); K = H + u * x + p * h; return K, H + u * l
def swing(a, b):
    """The shortest rotation taking direction a to direction b."""
    a, b = unit(a), unit(b); v = np.cross(a, b); c = a @ b; K = np.array([[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]]); return np.eye(3) + K + K @ K / max(1 + c, 1e-3)
def solve(q, body):
    """One frame from pose parameters."""
    D = [None] * len(N); Pn = np.zeros((len(N), 3)); D[0] = np.eye(3)
    pel = P0[X['pelvis']] + q['pel']; Dp = eul(*q['hip']); sp = np.array(q['spine']) / 5; hd = np.array(q['head']); legs = {}
    for s in 'lr':
        U = s.upper(); T = np.array(q[U + 'f']); pole = np.array(q[U + 'k'], float); rot = np.array(q[U + 'r'], float); Fr = eul(*rot)
        if body: T = pel + Dp @ (T - P0[X['pelvis']]); pole = Dp @ pole; Fr = Dp @ Fr
        hp = pel + Dp @ (P0[X['thigh_' + s]] - P0[X['pelvis']]); h, k, a = P0[X['thigh_' + s]], P0[X['calf_' + s]], P0[X['foot_' + s]]
        K, A = two_bone(hp, T, np.linalg.norm(k - h), np.linalg.norm(a - k), pole); f = np.array([0, -1., 0])
        legs['thigh_' + s] = frame(K - hp, pole) @ frame(k - h, f).T; legs['calf_' + s] = frame(A - K, pole if np.linalg.norm(np.cross(unit(A - K), unit(pole))) > .08 else pole + Dp @ np.array([0, 0, .3])) @ frame(a - k, f).T; legs['foot_' + s] = Fr; legs['ball_' + s] = Fr @ rx(-q[U + 't'][0])
    chest = Dp
    for _ in range(5): chest = chest @ eul(*sp)
    for i in range(1, len(N)):
        n = N[i]; p = R.parent[i]; Pn[i] = Pn[p] + D[p] @ (P0[i] - P0[p]); D[i] = D[p]
        if n == 'pelvis': Pn[i] = pel; D[i] = Dp
        elif n.startswith('spine'): D[i] = D[p] @ eul(*sp)
        elif n == 'neck_01': D[i] = D[p] @ eul(*(hd * .3))
        elif n == 'neck_02': D[i] = D[p] @ eul(*(hd * .2))
        elif n == 'head': D[i] = D[p] @ eul(*(hd * .5))
        elif n.startswith('clavicle'): D[i] = D[p] @ ry(-q['shrug'][0] if n.endswith('l') else q['shrug'][0])
        elif n in legs: D[i] = legs[n]
        elif n.startswith('upperarm_') and 'twist' not in n:
            s = n[-1]; U = s.upper(); a, b, c = (P0[X[m + s]] for m in ('upperarm_', 'lowerarm_', 'hand_')); T = Pn[i] + chest @ np.array(q[U + 'h'], float); pole = chest @ np.array(q[U + 'e'], float)
            K, W = two_bone(Pn[i], T, np.linalg.norm(b - a), np.linalg.norm(c - b), pole); e0 = b - (a + c) / 2
            legs['ua' + s] = swing(D[p] @ (b - a), K - Pn[i]) @ D[p]; legs['lowerarm_' + s] = swing(legs['ua' + s] @ (c - b), W - K) @ legs['ua' + s];     # no twist, which would wring the sleeve legs['hand_' + s] = legs['lowerarm_' + s] @ eul(*q[U + 'w']); D[i] = legs['ua' + s]
        elif any(n.startswith(g) for g in ('index', 'middle', 'ring', 'pinky')) and 'meta' not in n:
            ax = R0[i][:, 2]; a = np.radians(q['curl'][0] * 62 * (1 if n[-1] == 'l' else 1)); w = ax; K_ = np.array([[0,-w[2],w[1]],[w[2],0,-w[0]],[-w[1],w[0],0]]); D[i] = D[p] @ (np.eye(3) + np.sin(CURL * a) * K_ + (1 - np.cos(a)) * K_ @ K_)
    G = np.tile(np.eye(4), (len(N), 1, 1))
    for i in range(1, len(N)): G[i][:3, :3] = D[i] @ R0[i]; G[i][:3, 3] = Pn[i]
    return fix_ik(G)
CURL = -1
def mirror(q):
    m = {}; flip = {'pel': (-1, 1, 1), 'hip': (1, -1, -1), 'spine': (1, -1, -1), 'head': (1, -1, -1)}
    for k, v in q.items():
        if k in flip: m[k] = tuple(np.array(v) * flip[k])
        elif k[0] in 'LR' and len(k) == 2: m[('R' if k[0] == 'L' else 'L') + k[1]] = tuple(np.array(v) * ((-1, 1, 1) if k[1] in 'fkhe' else (1, -1, -1) if k[1] in 'rw' else (1,)))
        else: m[k] = v
    return m
def move(length, keys, body=False, base=None, loop_=False, ground=True):
    base = {**DEF, **(base or {})}; keys = [(t, dict(k)) for t, k in keys]; tr = {}
    for n, v in base.items():
        ks = [(t, k[n]) for t, k in keys if n in k]
        if not ks or ks[0][0] > 0: ks = [(0, v)] + ks
        if loop_ and ks[-1][0] < length: ks.append((length, ks[0][1]))
        tr[n] = ks
    out = []
    for f in range(int(round(length * FPS)) + 1):
        t = f / FPS; g = solve({n: pchip([a for a, _ in ks], [b for _, b in ks], t) for n, ks in tr.items()}, body)
        if ground and clearance(g) < 0: g[1:, 2, 3] -= clearance(g)
        out.append(g)
    return np.array(out)
def sided(length, keys, base=None, **kw):
    yield 'R', move(length, keys, base=base, **kw); yield 'L', move(length, [(t, mirror(k)) for t, k in keys], base=mirror(base) if base else None, **kw)

exec(open(S + '/moves.py').read())

# ---- write actions -------------------------------------------------------------------------------------------------------
arm = bpy.data.objects['Armature']; inv_local = np.linalg.inv(R.local)
for pb in arm.pose.bones: pb.rotation_mode = 'QUATERNION'
def write(name, Gs):
    act = bpy.data.actions.new(name); act.use_fake_user = True; slot = act.slots.new(id_type='OBJECT', name='Armature'); bag = act.layers.new('Layer').strips.new(type='KEYFRAME').channelbag(slot, ensure=True); n = len(Gs); fr = np.arange(n, dtype=float)
    for i, b in enumerate(N):
        p = R.parent[i]; q = np.zeros((n, 4)); l = np.zeros((n, 3))
        for f in range(n):
            loc = Gs[f][i] if p < 0 else np.linalg.inv(Gs[f][p]) @ Gs[f][i]; B = inv_local[i] @ loc; q[f] = m2q(B[:3, :3]); l[f] = B[:3, 3]
            if f and q[f] @ q[f-1] < 0: q[f] = -q[f]
        for path, arr in (('rotation_quaternion', q), ('location', l)):
            for c in range(arr.shape[1]):
                fc = bag.fcurves.new('pose.bones["%s"].%s' % (b, path), index=c); fc.keyframe_points.add(n); fc.keyframe_points.foreach_set('co', np.stack([fr, arr[:, c]], 1).ravel()); fc.keyframe_points.foreach_set('interpolation', [1] * n); fc.update()
    lows = [clearance(g) for g in Gs]; fl = np.array([g[X['foot_l']][:3, 3] for g in Gs]); fr_ = np.array([g[X['foot_r']][:3, 3] for g in Gs])
    print('ACT %-14s frames %3d boots low %.1f..%.1f  stride L %.0f R %.0f  head z %.0f..%.0f' % (name, n, min(lows), max(lows), np.ptp(fl[:, 1]), np.ptp(fr_[:, 1]), min(g[X['head']][2, 3] for g in Gs), max(g[X['head']][2, 3] for g in Gs)))
for n, g in CLIPS.items(): write(n, g)
for n, g in CLIPS.items():
    if n.startswith(('Walk', 'Jog', 'Sprint')):
        v = []                                                     # how far the planted foot slides back is how far the body travels
        for s in 'lr':
            b = np.array([x[X['ball_' + s]][:3, 3] for x in g]); low = b[:, 2] < b[:, 2].min() + 1.5; d = np.linalg.norm(np.diff(b[:, :2], axis=0), axis=1); v += list(d[low[:-1] & low[1:]])
        print('CHECK %-11s ground covered per stride pair %.0f cm (planted samples %d)' % (n, np.median(v) * (len(g) - 1), len(v)))
bpy.ops.wm.save_as_mainfile(filepath=S + '/animated.blend')
