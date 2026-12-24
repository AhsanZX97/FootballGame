"""The footballer's skeleton: Epic's bone names and axes, with a small body and a big head. Units are cm, front is -Y, left is +X."""
import numpy as np

class Rig:
    def __init__(self, npz):
        d = np.load(npz)
        names = [str(n) for n in d['names']]; par = list(d['parents']); rest = d['rest'].astype(float)
        keep = [i for i, n in enumerate(names) if n not in ('interaction', 'center_of_mass')]
        self.src_index = [None] + keep
        self.names = ['root'] + [names[i] for i in keep]
        ix = {n: i for i, n in enumerate(self.names)}
        self.ix = ix
        self.parent = [-1] + [ix[names[par[i]]] if par[i] >= 0 else 0 for i in keep]
        src = np.concatenate([np.eye(4)[None], rest[keep]])
        self.src_rest = src
        new = np.zeros_like(src)
        for i, n in enumerate(self.names):
            p = self.parent[i]
            if p < 0: new[i] = np.eye(4); continue
            loc = np.linalg.inv(src[p]) @ src[i]
            loc[:3, 3] *= self.scale(n)
            new[i] = new[p] @ loc
            if n == 'pelvis': new[i][:3, 3] = (0, 0, 60)
        for side in 'lr':
            for a, b in (('ik_foot_', 'foot_'), ('ik_hand_', 'hand_')): new[ix[a + side]] = new[ix[b + side]]
        new[ix['ik_hand_gun']] = new[ix['hand_r']]
        self.rest = new
        self.local = np.array([new[i] if self.parent[i] < 0 else np.linalg.inv(new[self.parent[i]]) @ new[i] for i in range(len(new))])
        self.src_local = np.array([src[i] if self.parent[i] < 0 else np.linalg.inv(src[self.parent[i]]) @ src[i] for i in range(len(src))])

    @staticmethod
    def scale(n):
        b = n[:-2] if n.endswith(('_l', '_r')) else n
        if b.startswith('spine') : return 0.60
        if b in ('neck_01',): return 0.60
        if b in ('neck_02', 'head'): return 0.45
        if b == 'clavicle': return 0.62
        if b == 'upperarm': return 0.76
        if b in ('lowerarm',) or b.startswith('upperarm_twist'): return 0.55
        if b in ('hand',) or b.startswith('lowerarm_twist'): return 0.52
        if b == 'thigh': return 0.85
        if b == 'calf' or b.startswith('thigh_twist'): return 0.565
        if b == 'foot' or b.startswith('calf_twist'): return 0.59
        if b == 'ball': return 0.9
        return 0.8

    def pos(self, n): return self.rest[self.ix[n]][:3, 3].copy()
