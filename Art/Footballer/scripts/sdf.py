"""Signed distance shapes on numpy point clouds, and meshing through OpenVDB."""
import numpy as np, openvdb as vdb
def V(*a): return np.array(a, float)
def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1); return b * (1 - h) + a * h - k * h * (1 - h)
def smax(a, b, k): return -smin(-a, -b, k)
def union(k, *ds):
    r = ds[0]
    for d in ds[1:]: r = smin(r, d, k)
    return r
def ball(P, c, r): return np.linalg.norm(P - c, axis=-1) - r
def ellipsoid(P, c, r, R=None, n=2.0):
    q = P - c
    if R is not None: q = q @ R
    r = np.asarray(r, float); s = (np.abs(q / r) ** n).sum(-1) ** (1 / n)
    return (s - 1) * r.min() if n != 2.0 else np.where(s < 1e-6, -r.min(), s * (s - 1) / np.maximum(np.linalg.norm(q / r**2, axis=-1), 1e-6))
def cone(P, a, b, ra, rb):
    ab = b - a; t = np.clip(((P - a) @ ab) / (ab @ ab), 0, 1); return np.linalg.norm(P - a - t[..., None] * ab, axis=-1) - (ra + (rb - ra) * t)
def chain(P, pts, k=1.5):
    """pts: [(point, radius), ...]"""
    return union(k, *[cone(P, pts[i][0], pts[i+1][0], pts[i][1], pts[i+1][1]) for i in range(len(pts) - 1)])
def plane(P, c, n): n = np.asarray(n, float); return (P - c) @ (n / np.linalg.norm(n))
def rot(x=0, y=0, z=0):
    x, y, z = np.radians([x, y, z]); cx, sx, cy, sy, cz, sz = np.cos(x), np.sin(x), np.cos(y), np.sin(y), np.cos(z), np.sin(z)
    return np.array([[cz,-sz,0],[sz,cz,0],[0,0,1]]) @ np.array([[cy,0,sy],[0,1,0],[-sy,0,cy]]) @ np.array([[1,0,0],[0,cx,-sx],[0,sx,cx]])
# 2D strokes for decals
def seg2(Q, a, b, r):
    a, b = np.array(a, float), np.array(b, float); ab = b - a; t = np.clip(((Q - a) @ ab) / (ab @ ab), 0, 1); return np.linalg.norm(Q - a - t[..., None] * ab, axis=-1) - r
def ell2(Q, c, r, ang=0):
    a = np.radians(ang); q = Q - np.array(c, float); q = np.stack([q[...,0]*np.cos(a)+q[...,1]*np.sin(a), -q[...,0]*np.sin(a)+q[...,1]*np.cos(a)], -1)
    s = np.linalg.norm(q / np.array(r, float), axis=-1); return (s - 1) * min(r)
def mesh(f, lo, hi, h, adapt=0.0):
    lo, hi = np.array(lo, float), np.array(hi, float); n = np.ceil((hi - lo) / h).astype(int) + 1
    ax = [lo[i] + np.arange(n[i]) * h for i in range(3)]
    P = np.stack(np.meshgrid(*ax, indexing='ij'), -1)
    d = f(P).astype(np.float32); g = vdb.FloatGrid(50.0); g.copyFromArray(np.clip(d, -50, 50))
    pts, tris, quads = g.convertToPolygons(isovalue=0.0, adaptivity=adapt)
    pts = pts * h + lo
    faces = [tuple(q) for q in quads] + [tuple(t) for t in tris]
    # orient outward using the field itself
    if faces:
        q = np.array(faces[0][:3]); 
        c = pts[[x for x in faces[0]]].mean(0); nrm = np.cross(pts[q[1]] - pts[q[0]], pts[q[2]] - pts[q[0]]); nrm /= np.linalg.norm(nrm) + 1e-9
        if f((c + nrm * h)[None])[0] < f((c - nrm * h)[None])[0]: faces = [tuple(reversed(x)) for x in faces]
    return pts, faces
