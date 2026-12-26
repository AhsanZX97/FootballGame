"""Models everything that stands around the pitch, and writes each one to out/SM_<name>.fbx.
Everything is in cm, stands on z = 0 and faces +X. Where it all goes is up to Source/FootballGame/Match/Scenery.cpp.

Colours are painted on the points, so that one material (M_Scenery) draws the lot. They are stored with a gamma of 2.2,
and alpha is how much a point does NOT glow, so that shapes without any paint are plain white.

Run scenery.sh. Names after it make only those, and JF_SHEET=file.png draws a picture of them."""
import math
import os
import sys

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
V = lambda *a: np.array(a, float)
unit = lambda v: np.asarray(v, float) / np.linalg.norm(v)


def turn(x=0, y=0, z=0):
    """Degrees, about X, then Y, then Z."""
    x, y, z = np.radians([x, y, z])
    X = np.array([[1, 0, 0], [0, math.cos(x), -math.sin(x)], [0, math.sin(x), math.cos(x)]])
    Y = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    Z = np.array([[math.cos(z), -math.sin(z), 0], [math.sin(z), math.cos(z), 0], [0, 0, 1]])
    return Z @ Y @ X


def icosphere(level):
    t = (1 + 5 ** .5) / 2
    points = [unit(p) for p in ((-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1))]
    faces = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    for _ in range(level):
        middles, finer = {}, []

        def middle(a, b):
            key = (min(a, b), max(a, b))
            if key not in middles:
                middles[key] = len(points)
                points.append(unit(points[a] + points[b]))
            return middles[key]
        for a, b, c in faces:
            ab, bc, ca = middle(a, b), middle(b, c), middle(c, a)
            finer += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        faces = finer
    return np.array(points), faces


def lumps(P, seed, count=5):
    """Smooth noise between about -1 and 1."""
    rng = np.random.RandomState(seed)
    return sum(np.sin(P @ (unit(rng.normal(size=3)) * rng.uniform(1.5, 4.0)) + rng.uniform(0, 7)) for _ in range(count)) / count * 1.6


class Model:
    def __init__(self):
        self.points, self.faces, self.paint, self.smooth, self.count = [], [], [], [], 0

    def add(self, points, faces, colour, glow=0.0, smooth=False, shade=None):
        """Colour is one for all, one for each point, or a function of the points. Shade is (low, high, how dark at the low end)."""
        points = np.asarray(points, float)
        colour = colour(points) if callable(colour) else colour
        paint = np.ones((len(points), 4))
        paint[:, :3] = colour
        if shade:
            paint[:, :3] *= (shade[2] + (1 - shade[2]) * np.clip((points[:, 2] - shade[0]) / (shade[1] - shade[0]), 0, 1))[:, None]
        paint[:, 3] = 1 - np.asarray(glow)
        self.points.append(points)
        self.paint.append(paint)
        self.faces += [tuple(int(i) + self.count for i in face) for face in faces]
        self.smooth += [smooth] * len(faces)
        self.count += len(points)
        return self

    def box(self, middle, size, colour, rot=None, top=1.0, **more):
        """Top is how wide the top is next to the bottom."""
        x, y, z = np.asarray(size, float) / 2
        corners = np.array([(sx * x * (top if sz > 0 else 1), sy * y * (top if sz > 0 else 1), sz * z) for sz in (-1, 1) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
        corners = corners @ (np.eye(3) if rot is None else rot).T + np.asarray(middle, float)
        points, faces = [], []
        for face in ((3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
            faces.append(range(len(points), len(points) + 4))
            points += [corners[i] for i in face]
        return self.add(points, faces, colour, **more)

    def ball(self, middle, radii, colour, level=2, rough=0.0, seed=1, rot=None, smooth=True, **more):
        points, faces = icosphere(level)
        bumps = 1 + rough * lumps(points, seed)[:, None] if rough else 1
        points = (points * bumps * radii) @ (np.eye(3) if rot is None else rot).T + np.asarray(middle, float)
        if smooth:
            return self.add(points, faces, colour, smooth=True, **more)
        flat = np.concatenate([points[list(f)] for f in faces])
        return self.add(flat, [(i, i + 1, i + 2) for i in range(0, len(flat), 3)], colour, **more)

    def tube(self, path, radii, colour, sides=8, smooth=True, caps=True, **more):
        """Follows a path of points."""
        path = np.asarray(path, float)
        radii = np.broadcast_to(np.asarray(radii, float), len(path))
        points = []
        for i, at in enumerate(path):
            along = unit(path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)])
            across = unit(np.cross(along, (0, 1, 0) if abs(along[1]) < .9 else (1, 0, 0)))
            other = np.cross(along, across)
            angles = np.arange(sides) * 2 * math.pi / sides
            points += [at + radii[i] * (math.cos(a) * across + math.sin(a) * other) for a in angles]
        faces = [(r * sides + s, r * sides + (s + 1) % sides, (r + 1) * sides + (s + 1) % sides, (r + 1) * sides + s) for r in range(len(path) - 1) for s in range(sides)]
        if caps:
            faces += [tuple(range(sides))[::-1], tuple(range((len(path) - 1) * sides, len(path) * sides))]
        return self.add(points, faces, colour, smooth=smooth, **more)

    def turned(self, outline, colours, sides=12, glows=None, smooth=False, spin=0.0, twist=0.0, square=0.0):
        """Spins an outline of (radius, height) round the middle, with a colour for each band of it. Twist is degrees for each cm up."""
        for i, ((r0, z0), (r1, z1)) in enumerate(zip(outline, outline[1:])):
            colour, glow = colours[i % len(colours)], glows[i % len(glows)] if glows else 0
            ring = []
            for r, z in ((r0, z0), (r1, z1)):
                a = np.radians(spin + twist * z) + np.arange(sides) * 2 * math.pi / sides
                ring.append(np.stack([np.cos(a) * r, np.sin(a) * r, np.full(sides, z)], 1))
            if smooth:
                self.add(np.concatenate(ring), [(s, (s + 1) % sides, sides + (s + 1) % sides, sides + s) for s in range(sides)], colour, glow, True)
                continue
            points = np.concatenate([[ring[0][s], ring[0][(s + 1) % sides], ring[1][(s + 1) % sides], ring[1][s]] for s in range(sides)])
            self.add(points, [range(4 * s, 4 * s + 4) for s in range(sides)], colour, glow)
        return self

    def cap(self, radius, z, colour, sides=12, spin=0.0, **more):
        a = np.radians(spin) + np.arange(sides) * 2 * math.pi / sides
        return self.add(np.stack([np.cos(a) * radius, np.sin(a) * radius, np.full(sides, z)], 1), [range(sides)], colour, **more)

    def slab(self, outline, z0, z1, colour, axis=2, **more):
        """A flat shape, given going round to the left, made thick along an axis."""
        n = len(outline)
        order = {0: (2, 0, 1), 1: (0, 2, 1), 2: (0, 1, 2)}[axis]
        outline = outline[::-1] if axis == 1 else outline       # that way round is a mirror image
        flat = [np.array([(x, y, z) for x, y in outline], float)[:, order] for z in (z0, z1)]
        points = [*flat[0][::-1], *flat[1]]
        faces = [range(n), range(n, 2 * n)]
        for i in range(n):
            j = (i + 1) % n
            faces.append(range(len(points), len(points) + 4))
            points += [flat[0][i], flat[0][j], flat[1][j], flat[1][i]]
        return self.add(points, faces, colour, **more)


# ---- colours -------------------------------------------------------------------------------------------------------------
WHITE, CREAM, DARK = (.85, .86, .84), (.82, .72, .52), (.03, .032, .045)
BARK, WOOD, PALE_WOOD = (.20, .10, .045), (.38, .19, .075), (.58, .36, .17)
STONE, SLATE, ROOF = (.42, .42, .44), (.12, .13, .16), (.62, .13, .07)
CYAN, PINK, AMBER, VIOLET = (.05, .75, 1.0), (1.0, .08, .55), (1.0, .55, .12), (.45, .15, 1.0)
SAND, CLAY, MUD = (.76, .50, .24), (.60, .27, .12), (.70, .44, .23)


def mix(a, b, t):
    t = np.asarray(t, float)
    return np.asarray(a) * (1 - t[..., None]) + np.asarray(b) * t[..., None]


def leafy(low, high, z0, z1, seed=1):
    """Lighter toward the top, with patches."""
    return lambda P: mix(low, high, np.clip((P[:, 2] - z0) / (z1 - z0) + .12 * lumps(P / 60, seed), 0, 1))


# ---- the park ------------------------------------------------------------------------------------------------------------
def round_tree(blobs, low, high, trunk, girth, seed):
    m = Model()
    m.tube([(0, 0, -20), (3, 2, 40), (-4, 4, trunk * .6), (0, 0, trunk)], [girth * 1.7, girth * 1.05, girth * .85, girth * .7], BARK, 8, shade=(0, trunk, .75))
    for side in (-1, 1):
        m.tube([(0, 0, trunk * .62), (side * 55, side * 22, trunk * .95), (side * 85, side * 30, trunk * 1.2)], [girth * .5, girth * .42, girth * .3], BARK, 6)
    bottom, top = min(z - r * .8 for x, y, z, r in blobs), max(z + r for x, y, z, r in blobs)
    for i, (x, y, z, r) in enumerate(blobs):
        m.ball((x, y, z), (r, r, r * .84), leafy(low, high, bottom, top, seed), 2 if r > 130 else 1, .07, seed + i)
    return m


GREENS = ((.035, .15, .035), (.20, .46, .07)), ((.06, .20, .03), (.36, .56, .09)), ((.55, .16, .24), (.95, .55, .62))


def tree_oak():
    return round_tree([(0, 0, 480, 205), (135, 40, 400, 135), (-130, -55, 420, 140), (10, -125, 400, 120), (-25, 130, 430, 125), (50, 20, 590, 120)], *GREENS[0], 290, 27, 3)


def tree_elm():
    return round_tree([(0, 0, 420, 150), (15, 10, 570, 165), (-20, -10, 720, 125), (90, -50, 480, 95), (-85, 55, 500, 100)], *GREENS[1], 300, 22, 8)


def tree_blossom():
    return round_tree([(0, 0, 380, 160), (115, 45, 330, 110), (-110, 25, 340, 115), (10, -105, 330, 100), (-10, 35, 475, 100)], *GREENS[2], 230, 20, 5)


def pine():
    m = Model().tube([(0, 0, -20), (0, 0, 160)], [24, 18], BARK, 7)
    for i, (z, r, h) in enumerate(((110, 190, 270), (270, 155, 240), (420, 118, 215), (560, 80, 190))):
        m.turned([(r * .30, z + 26), (r, z), (r * .52, z + h * .42), (0.5, z + h)], [(.02, .09, .04), (.05, .24, .09), (.08, .33, .12)], 11, spin=i * 17)
    return m


def bush():
    m = Model()
    for x, y, z, r in ((0, 0, 45, 62), (58, 14, 34, 46), (-56, -10, 36, 48), (8, -44, 32, 42)):
        m.ball((x, y, z), (r, r, r * .85), leafy((.03, .14, .03), (.16, .42, .08), 0, 100, 4), 1 if r < 60 else 2, .08, int(r))
    return m


def flowers():
    m, rng = Model(), np.random.RandomState(6)
    m.ball((0, 0, 0), (95, 60, 10), (.05, .22, .04), 1, .1)
    for i in range(20):
        a, d = rng.uniform(0, 7), rng.uniform(0, 1) ** .5
        x, y, z = math.cos(a) * d * 82, math.sin(a) * d * 48, rng.uniform(20, 34)
        m.tube([(x, y, 0), (x, y, z)], 1.4, (.06, .28, .05), 3, caps=False)
        m.ball((x, y, z), (8.5, 8.5, 6), ((.95, .16, .12), (.98, .72, .08), (.95, .93, .95), (.72, .22, .85))[i % 4], 0)
    return m


def bench():
    m = Model()
    for y in (-68, 68):
        m.box((0, y, 21), (44, 7, 42), SLATE).box((-22, y, 62), (7, 7, 56), SLATE, turn(y=-10))
    for i in range(3):
        m.box((-14 + i * 15, 0, 45), (12, 170, 5), WOOD).box((-24 - i * 2.5, 0, 60 + i * 14), (4, 170, 11), WOOD, turn(y=-10))
    return m


def floodlight():
    m = Model().tube([(0, 0, 0), (0, 0, 820)], [17, 10], STONE, 8).box((0, 0, 14), (62, 62, 28), STONE)
    m.box((12, 0, 850), (16, 236, 118), SLATE, turn(y=18))
    for y in (-78, -26, 26, 78):
        for z in (-28, 28):
            m.box(V(12, 0, 850) + turn(y=18) @ V(11, y, z), (9, 42, 42), (1.0, .96, .82), turn(y=18), glow=.35)
    return m


def stand():
    """Five steps of seats under a roof."""
    m = Model()
    for row in range(5):
        x, z = -row * 82, 42 + row * 40
        m.box((x - 41, 0, z / 2), (82, 1240, z), (.50, .51, .54), shade=(0, 90, .7))
        for i in range(20):
            y = -589 + i * 62
            seat = (.04, .22, .72) if (i // 5 + row) % 2 else (.90, .90, .92)
            m.box((x - 38, y, z + 20), (40, 48, 7), seat).box((x - 58, y, z + 40), (7, 48, 42), seat)
    m.box((-418, 0, 210), (12, 1240, 420), (.80, .81, .82), shade=(0, 300, .6))
    for y in (-600, -200, 200, 600):
        m.tube([(-400, y, 0), (-400, y, 470)], 9, SLATE, 6).tube([(-400, y, 440), (40, y, 505)], 8, SLATE, 6)
    m.box((-190, 0, 498), (520, 1300, 14), (.03, .26, .74), turn(y=-8))
    m.box((66, 0, 528), (8, 1300, 34), WHITE, turn(y=-8))
    return m


def person(shirt, hair, skin, cheering, seated):
    """Built like the footballers: mostly head."""
    m = Model()
    up = 0 if seated else 44
    if seated:
        for y in (-10, 10):
            m.tube([(0, y, 8), (30, y, 8), (32, y, -22)], [9, 8, 7], (.07, .09, .20), 6)
    else:
        for y in (-9, 9):
            m.tube([(0, y, 0), (0, y, 48)], [8, 10], (.07, .09, .20), 6).ball((5, y, 5), (13, 8, 6), DARK, 1)
    m.ball((0, 0, 24 + up), (19, 23, 27), shirt, 1)
    m.ball((2, 0, 74 + up), (27, 28, 27), skin, 1 if seated else 2)
    m.ball((-5, 0, 83 + up), (27, 30, 25), hair, 1 if seated else 2, .04)
    for y in (-10, 10):
        m.ball((27, y, 74 + up), (3, 3.4, 5.5), DARK, 1)
    for y in (-1, 1):
        if cheering:
            m.tube([(0, y * 20, 36 + up), (6, y * 38, 62 + up), (4, y * 42, 98 + up)], [8, 7, 6.5], shirt, 6).ball((4, y * 42, 104 + up), (8, 8, 8), skin, 1)
        else:
            m.tube([(0, y * 20, 36 + up), (10, y * 29, 16 + up), (22, y * 20, 8 + up)], [8, 7, 6.5], shirt, 6).ball((25, y * 19, 8 + up), (7.5, 7.5, 7.5), skin, 1)
    return m


PALE, TAN, BROWN = (.80, .48, .32), (.56, .29, .15), (.22, .10, .05)
BLUE_SHIRT, RED_SHIRT = (.03, .28, .85), (.88, .12, .05)
PEOPLE = dict(
    Fan_A=lambda: person(BLUE_SHIRT, (.10, .045, .02), PALE, True, True), Fan_B=lambda: person(RED_SHIRT, (.02, .018, .02), BROWN, True, True),
    Fan_C=lambda: person((.95, .70, .08), (.70, .40, .10), PALE, False, True), Fan_D=lambda: person((.88, .88, .90), (.03, .02, .02), TAN, False, True),
    Walker_A=lambda: person((.10, .55, .30), (.45, .12, .04), PALE, False, False), Walker_B=lambda: person((.62, .20, .75), (.02, .018, .02), BROWN, False, False))


def clubhouse():
    m = Model().box((0, 0, 14), (620, 980, 28), STONE).box((0, 0, 165), (540, 900, 300), CREAM, shade=(0, 260, .8))
    for side in (-1, 1):
        m.box((side * 152, 0, 398), (400, 1000, 22), ROOF, turn(y=side * 34))
    m.slab([(-262, 310), (262, 310), (0, 478)], -444, 444, CREAM, axis=1)
    m.box((278, 0, 128), (14, 112, 210), (.05, .24, .55)).box((288, 34, 120), (8, 8, 24), AMBER)
    for y in (-320, -180, 180, 320):
        m.box((272, y, 180), (8, 96, 110), WHITE).box((277, y, 180), (6, 78, 92), (.16, .34, .46))
        m.box((280, y, 118), (26, 104, 18), WOOD).ball((284, y, 132), (14, 48, 13), (.90, .16, .20), 1, .15, 5)
    m.box((282, 0, 300), (10, 360, 62), (.03, .26, .74))
    m.turned([(34, 0), (34, 10), (0.5, 11)], [WHITE], 14)
    return m


def fountain():
    """A round pond with a jet in the middle."""
    m = Model().turned([(330, 0), (330, 42), (296, 42), (296, 20)], [STONE, (.60, .60, .62), STONE], 22)
    m.cap(297, 28, (.10, .42, .62), 22)
    m.turned([(46, 0), (34, 90), (92, 112), (92, 124), (0.5, 116)], [STONE, STONE, (.60, .60, .62), (.18, .55, .75)], 14)
    m.turned([(7, 110), (12, 190), (30, 216), (52, 190), (66, 118)], [(.70, .88, .95)], 10, smooth=True)
    return m


def hill():
    """Soft, and 1 m high, for stretching."""
    a, r = np.meshgrid(np.arange(28) * 2 * math.pi / 28, np.linspace(0, 1, 9))
    z = 100 * (.5 + .5 * np.cos(np.pi * r)) * (1 + .10 * np.sin(3 * a) * r)
    points = np.stack([np.cos(a) * r * 100, np.sin(a) * r * 100, z], -1).reshape(-1, 3)
    faces = [(i * 28 + j, (i + 1) * 28 + j, (i + 1) * 28 + (j + 1) % 28, i * 28 + (j + 1) % 28) for i in range(8) for j in range(28)]
    return Model().add(points, faces, lambda P: mix((.10, .33, .07), (.20, .46, .10), P[:, 2] / 100), smooth=True)


def picnic():
    m = Model()
    cloth = np.array([(x * 40, y * 40, 2) for x in range(-2, 2) for y in range(-2, 2)], float)
    for i, corner in enumerate(cloth):
        m.box(corner + (20, 20, 0), (40, 40, 3), (.85, .10, .08) if (i // 4 + i) % 2 else (.90, .88, .84))
    m.box((-24, 18, 22), (46, 32, 34), PALE_WOOD, turn(z=20)).tube([(-40, 12, 38), (-26, 18, 62), (-10, 24, 38)], 2.5, WOOD, 5)
    m.ball((30, -20, 10), (12, 12, 10), (.85, .12, .08), 1).ball((44, 6, 9), (10, 10, 9), (.35, .62, .10), 1)
    return m


# ---- the city ------------------------------------------------------------------------------------------------------------
STEEL, NIGHT, GLASS = (.075, .085, .16), (.035, .038, .085), (.05, .09, .19)


def windows(m, rng, face, width, z0, z1, floor=330.0, column=210.0, lit=.55, colours=(AMBER, CYAN, (.95, .85, .65))):
    """Rows of them up one side of a building. Face turns a point across the side, how far out and a height into a place."""
    columns = max(1, int(width / column))
    for row in range(int((z1 - z0) / floor)):
        warm = colours[rng.randint(len(colours))]
        for i in range(columns):
            on = rng.uniform() < lit
            y, z = (i - (columns - 1) / 2) * column, z0 + (row + .5) * floor
            w, h = column * .36, floor * .30
            m.add([face(y - w, 4, z - h), face(y + w, 4, z - h), face(y + w, 4, z + h), face(y - w, 4, z + h)], [(0, 1, 2, 3)], np.array(warm) * rng.uniform(.5, 1) if on else GLASS, rng.uniform(.10, .22) if on else 0)


def sides(half, depth=None):
    """The four sides of a square block, for windows()."""
    depth = half if depth is None else depth
    return [(2 * depth, lambda y, out, z: (half + out, y, z)), (2 * depth, lambda y, out, z: (-half - out, -y, z)), (2 * half, lambda x, out, z: (-x, depth + out, z)), (2 * half, lambda x, out, z: (x, -depth - out, z))]


def edges(m, half, depth, z0, z1, colour, glow=.30, wide=16):
    """A strip of light up each corner and round the top."""
    for x in (-1, 1):
        for y in (-1, 1):
            m.box((x * half, y * depth, (z0 + z1) / 2), (wide, wide, z1 - z0), colour, glow=glow)
    for x in (-1, 1):
        m.box((x * half, 0, z1), (wide, 2 * depth + wide, wide), colour, glow=glow)
        m.box((0, x * depth, z1), (2 * half + wide, wide, wide), colour, glow=glow)


def rooftop_plant(m, rng, half, depth, z):
    for _ in range(4):
        s = rng.uniform(70, 150)
        m.box((rng.uniform(-.55, .55) * half, rng.uniform(-.55, .55) * depth, z + s * .35), (s * 1.4, s, s * .7), STEEL)


def tower_steps():
    """Three blocks, each narrower than the one below."""
    m, rng = Model(), np.random.RandomState(2)
    for half, z0, z1, colour in ((520, 0, 4300, CYAN), (400, 4300, 6300, CYAN), (260, 6300, 7600, PINK)):
        m.box((0, 0, (z0 + z1) / 2), (half * 2, half * 2, z1 - z0), STEEL)
        for width, face in sides(half):
            windows(m, rng, face, width * .86, z0 + 160, z1 - 160)
        edges(m, half, half, z0, z1, colour)
    m.tube([(0, 0, 7600), (0, 0, 8900)], [34, 5], STONE, 6).ball((0, 0, 8900), (44, 44, 44), PINK, 1, glow=.6)
    return m


def tower_round():
    """A drum ringed with light."""
    m, rng = Model(), np.random.RandomState(5)
    outline, colours, glows, z = [(470, 0)], [], [], 0
    while z < 6600:
        lit = rng.uniform() < .62
        for r, up, colour, glow in ((470, 210, NIGHT, 0), (470, 150, (.30, .75, .95) if lit else GLASS, .16 if lit else 0)):
            z += up
            outline.append((r, z))
            colours.append(colour)
            glows.append(glow)
    m.turned(outline, colours, 18, glows)
    m.turned([(470, z), (560, z + 60), (560, z + 150), (430, z + 210), (0.5, z + 210)], [STEEL, VIOLET, STEEL, NIGHT], 18, [0, .45, 0, 0])
    m.turned([(240, z + 210), (200, z + 480), (0.5, z + 620)], [(.20, .55, .80), (.30, .70, .95)], 14, [.10, .18])
    return m


def tower_twist():
    m, rng = Model(), np.random.RandomState(9)
    outline, colours, glows = [(640, 0)], [], []
    for i in range(24):
        z = (i + 1) * 330
        outline += [(640 - i * 12, z - 110), (640 - i * 12, z)]
        colours += [STEEL, (PINK, VIOLET, (.95, .55, .75))[rng.randint(3)]]
        glows += [0, .20 if rng.uniform() < .8 else 0]
    m.turned(outline, colours, 4, glows, twist=.011, spin=45)
    top = outline[-1]
    return m.turned([top, (top[0] + 30, top[1] + 60), (0.5, top[1] + 60)], [PINK, NIGHT], 4, [.5, 0], twist=.011, spin=45)


def tower_slab():
    """Wide and thin, with a landing pad on top."""
    m, rng = Model(), np.random.RandomState(14)
    half, depth, top = 330, 640, 5600
    m.box((0, 0, top / 2), (half * 2, depth * 2, top), NIGHT)
    for width, face in sides(half, depth):
        windows(m, rng, face, width * .9, 160, top - 160, 300, 230, .5, (AMBER, (1.0, .75, .45), PINK))
    edges(m, half, depth, 0, top, AMBER, .28)
    rooftop_plant(m, rng, half, depth * .5, top)
    m.turned([(60, top), (60, top + 190), (300, top + 230), (300, top + 262), (0.5, top + 262)], [STEEL, STEEL, AMBER, STEEL], 16, [0, 0, .4, 0])
    m.turned([(210, top + 266), (170, top + 266)], [CYAN], 16, [.5])
    return m


def tower_low():
    """The sort you look down on, so the roof is what matters."""
    m, rng = Model(), np.random.RandomState(21)
    half, top = 560, 6000
    m.box((0, 0, top / 2), (half * 2, half * 2, top), STEEL)
    for width, face in sides(half):
        windows(m, rng, face, width * .88, 120, top - 120, 300, 220)
    edges(m, half, half, 0, top, CYAN, .30, 18)
    m.box((-200, 180, top + 90), (480, 420, 180), NIGHT).box((-200, 180, top + 186), (500, 440, 14), VIOLET, glow=.25)
    for i in range(4):
        m.box((300, -380 + i * 150, top + 60), (260, 110, 12), (.04, .16, .42), turn(y=20))
    m.turned([(150, top + 2), (150, top + 20), (0.5, top + 20)], [CYAN, NIGHT], 14, [.4, 0])
    return m


def hover_car():
    m = Model()
    body = [(-215, 34), (-190, 22), (150, 20), (222, 38), (196, 62), (92, 76), (-205, 84), (-222, 60)]
    m.slab([(x, z) for x, z in body], -78, 78, (.95, .95, .97), axis=1)
    m.slab([(-150, 82), (84, 74), (22, 116), (-96, 118)], -62, 62, (.03, .09, .16), axis=1)
    for y in (-1, 1):
        m.box((200, y * 52, 50), (30, 34, 14), (1.0, .95, .80), glow=.9).box((-216, y * 48, 68), (18, 46, 12), (1.0, .06, .06), glow=.8)
        m.box((-30, y * 80, 34), (300, 8, 9), CYAN, glow=.6).box((-196, y * 70, 104), (46, 6, 44), (.95, .95, .97), turn(y=-20))
    m.box((-10, 0, 14), (300, 110, 8), CYAN, glow=.7)
    return m


def billboard():
    """A screen as wide as a house, with a football on it. It faces +X."""
    m = Model().box((-30, 0, 460), (50, 1500, 860), STEEL).box((0, 0, 460), (14, 1440, 800), (.04, .03, .16), glow=.06)
    for z in (62, 858):
        m.box((4, 0, z), (20, 1500, 18), PINK, glow=.6)
    for y in (-744, 744):
        m.box((4, y, 460), (20, 18, 812), PINK, glow=.6)

    def disc(y, z, r, n, x, colour, glow, spin=0.0):
        a = np.radians(spin) + np.arange(n) * 2 * math.pi / n
        m.add(np.stack([np.full(n, x), y + np.cos(a) * r, z + np.sin(a) * r], 1), [range(n)], colour, glow)
    disc(0, 460, 300, 28, 9, (.92, .95, 1.0), .28)
    disc(0, 460, 104, 5, 11, (.03, .03, .10), 0, 90)
    for i in range(5):
        a = math.radians(90 + 72 * i)
        disc(math.cos(a) * 246, 460 + math.sin(a) * 246, 66, 5, 11, (.03, .03, .10), 0, 270 + 72 * i)
        m.box((10.5, math.cos(a) * 150, 460 + math.sin(a) * 150), (2, 12, 110), (.03, .03, .10), turn(x=72 * i))
    for side in (-1, 1):
        for i, (w, colour) in enumerate(((190, CYAN), (140, AMBER), (90, PINK))):
            m.box((9, side * (690 - w / 2 - 20), 600 - i * 140), (3, w, 44), colour, glow=.4)
    return m


def deck():
    """What the pitch stands on, high above the street. Its top is just under the grass. Sized for a pitch of 30 x 18 m."""
    m = Model()
    x, y, cut = 2050, 1450, 520
    outline = [(x - cut, -y), (x, -y + cut), (x, y - cut), (x - cut, y), (-x + cut, y), (-x, y - cut), (-x, -y + cut), (-x + cut, -y)]
    m.slab(outline, -180, -6, (.10, .11, .20))
    rim = [(px * 1.012, py * 1.012) for px, py in outline]
    m.slab(rim, -70, -38, CYAN, glow=.45)
    m.slab([(px * .72, py * .72) for px, py in outline], -700, -180, STEEL)
    m.slab([(px * .74, py * .74) for px, py in outline], -470, -430, PINK, glow=.45)
    for i, (px, py) in enumerate(outline):
        nx, ny = outline[(i + 1) % 8]
        for t in np.linspace(.12, .88, 5):
            m.box((px + (nx - px) * t - .05 * px, py + (ny - py) * t - .05 * py, -4), (60, 60, 6), CYAN, glow=.35)
    m.turned([(420, -6000), (420, -700)], [NIGHT], 12)
    for k in range(9):
        m.turned([(432, -5600 + k * 560), (432, -5540 + k * 560)], [VIOLET], 12, [.5])
    return m


# ---- the desert ----------------------------------------------------------------------------------------------------------
LEVEL = 4600.0      # how far from the pitch the sand stays flat, so that things can stand on it


def dunes():
    """The whole desert, level round the pitch and rolling away from it."""
    reach = np.concatenate([[0], np.geomspace(900, 26000, 44)])
    axis = np.concatenate([-reach[:0:-1], reach])
    x, y = np.meshgrid(axis, axis, indexing='ij')
    far = np.maximum(np.abs(x) - 1700, 0) ** 2 + np.maximum(np.abs(y) - 1100, 0) ** 2
    far = np.sqrt(far)

    def crest(a, size, phase, bend):
        """Long and gentle on the windward side, steep on the other."""
        along, across = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
        t = np.mod((along + bend * np.sin(across / (size * 1.7) + phase)) / size + phase, 1.0)
        return np.where(t < .7, np.sin(t / .7 * math.pi / 2) ** 2, np.cos((t - .7) / .3 * math.pi / 2) ** 2)
    rolling = .62 * crest(.35, 3600, .30, 900) + .38 * crest(1.0, 2300, .1, 500)
    height = np.clip((far - LEVEL) / 7000, 0, 1) ** .9 * rolling * 1750 + np.clip((far - 9000) / 15000, 0, 1) * 1500 * (.4 + .6 * crest(.8, 9000, .5, 2500))
    z = height - 5
    points = np.stack([x, y, z], -1).reshape(-1, 3)
    n = len(axis)
    faces = [(i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1) for i in range(n - 1) for j in range(n - 1)]
    return Model().add(points, faces, lambda P: mix((.70, .42, .19), (.90, .62, .32), np.clip(P[:, 2] / 1500 + .25 + .10 * lumps(P / 900, 2), 0, 1)), smooth=True)


def dune():
    """One on its own, with the wind behind it, 1 m high for stretching."""
    x, y = np.meshgrid(np.linspace(-1, 1, 25), np.linspace(-1, 1, 21), indexing='ij')
    top = .30 - .55 * y ** 2                        # the crest curls back at the ends
    front, back = np.clip((x + 1) / (top + 1), 0, 1), np.clip((1 - x) / (1 - top), 0, 1)
    z = np.where(x < top, np.sin(front * math.pi / 2) ** 2, np.clip(back * 1.9 - .9, 0, 1) ** 1.2) * (1 - y ** 2) ** 1.5 * 100
    points = np.stack([x * 100, y * 100, z - 3], -1).reshape(-1, 3)
    faces = [(i * 21 + j, (i + 1) * 21 + j, (i + 1) * 21 + j + 1, i * 21 + j + 1) for i in range(24) for j in range(20)]
    return Model().add(points, faces, lambda P: mix((.72, .44, .20), (.92, .64, .33), P[:, 2] / 100), smooth=True)


def palm(lean, tall, seed):
    m, rng = Model(), np.random.RandomState(seed)
    path = [V(lean * (t ** 2), 0, tall * t - 10) for t in np.linspace(0, 1, 9)]
    for i in range(8):
        m.tube([path[i], path[i + 1]], [21 - i * 1.2, 15.5 - i * .9], ((.34, .19, .09), (.44, .26, .13))[i % 2], 8, smooth=False)
    top = path[-1]
    for i in range(11):
        a, droop, length = i * 2 * math.pi / 11 + rng.uniform(-.15, .15), rng.uniform(.75, 1.15), rng.uniform(230, 290)
        out, side = V(math.cos(a), math.sin(a), 0), V(-math.sin(a), math.cos(a), 0)
        spine = [top + out * length * t + V(0, 0, 75 * math.sin(t * 2.2) - 190 * droop * t ** 2.4) for t in np.linspace(.02, 1, 7)]
        wide = [6, 34, 46, 46, 38, 24, 3]
        points, faces = [], []
        for at, w in zip(spine, wide):
            points += [at, at + side * w - V(0, 0, w * .42), at - side * w - V(0, 0, w * .42), at - V(0, 0, 3)]
        for k in range(6):
            c, d = k * 4, k * 4 + 4
            faces += [(c, d, d + 1, c + 1), (c, c + 2, d + 2, d), (c + 3, c + 1, d + 1, d + 3), (c + 3, d + 3, d + 2, c + 2)]
        m.add(points, faces, lambda P, o=out: mix((.10, .30, .05), (.34, .56, .10), np.clip((P - top) @ o / 260, 0, 1)))
    for i in range(4):
        a = i * 1.7
        m.ball(top + V(math.cos(a) * 20, math.sin(a) * 20, -16), (13, 13, 14), (.36, .16, .06), 1)
    return m


def cactus():
    skin = lambda P: mix((.05, .22, .09), (.13, .42, .16), np.clip(P[:, 2] / 380, 0, 1))
    m = Model().tube([(0, 0, -10), (0, 0, 60), (0, 0, 300), (0, 0, 352), (0, 0, 372)], [36, 40, 38, 27, 6], skin, 10)
    for side, z, up in ((1, 130, 270), (-1, 175, 320)):
        m.tube([(0, side * 30, z), (0, side * 82, z + 6), (0, side * 100, z + 40), (0, side * 100, up - 16), (0, side * 100, up)], [21, 23, 24, 20, 5], skin, 8)
    return m.ball((0, 0, 376), (15, 15, 11), (.95, .25, .45), 1).ball((0, 100, 272), (11, 11, 9), (.95, .25, .45), 1)


def rock(seed, radii):
    m = Model()
    colour = lambda P: mix((.42, .20, .10), (.72, .42, .22), np.clip(P[:, 2] / (radii[2] * 1.6) + .1 * lumps(P / 40, seed), 0, 1))
    m.ball((0, 0, radii[2] * .45), radii, colour, 2, .16, seed, smooth=False)
    return m.ball((radii[0] * .85, radii[1] * .5, radii[2] * .15), V(*radii) * .42, colour, 1, .16, seed + 3, smooth=False)


def mesa():
    """A flat-topped mountain in stripes, 30 m high."""
    rng, m, sides_ = np.random.RandomState(4), Model(), 22
    a = np.arange(sides_) * 2 * math.pi / sides_
    wobble = 1 + .10 * np.sin(3 * a + 1) + .07 * np.sin(7 * a) + rng.uniform(-.05, .05, sides_)
    bands = [(2600, -200), (2050, 700), (1650, 1100), (1600, 1650), (1500, 1720), (1470, 2300), (1360, 2380), (1320, 2900), (1230, 3000)]
    strata = [(.70, .42, .21), (.64, .33, .16), (.55, .22, .10), (.76, .48, .27), (.60, .25, .11), (.80, .54, .32), (.56, .22, .10), (.72, .40, .20)]
    rings = [np.stack([np.cos(a) * r * wobble, np.sin(a) * r * wobble * .8, np.full(sides_, z)], 1) for r, z in bands]
    for i, colour in enumerate(strata):
        points = np.concatenate([[rings[i][s], rings[i][(s + 1) % sides_], rings[i + 1][(s + 1) % sides_], rings[i + 1][s]] for s in range(sides_)])
        m.add(points, [range(4 * s, 4 * s + 4) for s in range(sides_)], colour)
    return m.add(rings[-1], [range(sides_)], (.78, .50, .27))


def pyramid():
    """Eighteen courses of stone, with a pale cap."""
    m, half, courses, up = Model(), 2300.0, 18, 160.0
    for i in range(courses):
        w = half * (1 - i / courses)
        shade = .88 + .12 * ((i * 7) % 3) / 2
        m.box((0, 0, (i + .5) * up), (w * 2, w * 2, up), np.array((.78, .54, .27) if i < 15 else (.93, .84, .62)) * shade)
    return m


def hut(tall, dome, seed):
    """A mud house with rounded corners."""
    m, rng = Model(), np.random.RandomState(seed)
    half, corner = 230.0, 60.0
    outline = []
    for cx, cy, start in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for k in range(4):
            a = math.radians(start + k * 30)
            outline.append((cx * (half - corner) + math.cos(a) * corner, cy * (half - corner) + math.sin(a) * corner))
    m.slab(outline, -20, tall, MUD, shade=(0, tall, .78))
    m.slab([(x * 1.05, y * 1.05) for x, y in outline], tall, tall + 26, (.80, .53, .29))
    if dome:
        m.turned([(178, tall + 26), (172, tall + 80), (140, tall + 138), (84, tall + 178), (0.5, tall + 194)], [(.86, .80, .68)], 16, smooth=True)
        m.tube([(0, 0, tall + 190), (0, 0, tall + 240)], [5, 2], AMBER, 5)
    m.box((half + 2, 20, 88), (10, 96, 176), (.05, .24, .36)).box((half + 4, 20, 182), (22, 128, 16), WOOD)
    for y in (-130, 145):
        m.box((half + 1, y, tall * .62), (8, 54, 70), (.10, .06, .05)).box((half + 4, y, tall * .62 - 40), (20, 66, 10), WOOD)
    for i in range(5):
        m.tube([(half - 20, -170 + i * 85, tall - 34), (half + 44, -170 + i * 85, tall - 34)], 9, WOOD, 6)
    if not dome:
        for i in range(3):
            m.box((-60 + rng.uniform(-60, 60), -90 + i * 90, tall + 46), (60, 50, 40), (.62, .20, .12) if i % 2 else PALE_WOOD)
    return m


def tent():
    """An awning in stripes, held up by poles, with a rug under it."""
    m = Model()
    for i in range(10):
        y0, y1 = -300 + i * 60, -240 + i * 60
        sag = lambda y: -26 * math.sin((y + 300) / 600 * math.pi)
        colour = (.80, .12, .07) if i % 2 else (.90, .82, .66)
        for x0, z0, x1, z1 in ((190, 196, 0, 292), (0, 292, -190, 196)):
            p = [(x0, y0, z0 + sag(y0)), (x0, y1, z0 + sag(y1)), (x1, y1, z1 + sag(y1)), (x1, y0, z1 + sag(y0))]
            m.add(p + p[::-1], [(0, 1, 2, 3), (4, 5, 6, 7)], colour)
        m.box((192, (y0 + y1) / 2, 184 + sag((y0 + y1) / 2)), (4, 58, 30), colour)
    for y in (-296, 296):
        for x, z in ((186, 200), (0, 296), (-186, 200)):
            m.tube([(x, y, -5), (x, y, z)], 6, WOOD, 6)
    m.box((0, 0, 2), (300, 480, 5), (.52, .06, .08)).box((0, 0, 4), (240, 420, 4), (.86, .55, .16)).box((0, 0, 5.5), (200, 380, 4), (.10, .16, .40))
    for x, y, c in ((-90, -140, (.86, .55, .16)), (-100, 0, (.80, .12, .07)), (-90, 140, (.05, .34, .42))):
        m.ball((x, y, 24), (34, 46, 22), c, 1)
    return m


def camel():
    fur, light = (.62, .36, .15), (.74, .48, .24)
    m = Model().ball((0, 0, 190), (118, 52, 56), fur, 2).ball((0, 0, 244), (48, 34, 46), light, 2)
    m.tube([(92, 0, 190), (140, 0, 186), (168, 0, 236), (176, 0, 292)], [40, 32, 25, 21], fur, 9).ball((196, 0, 304), (42, 24, 25), fur, 2).ball((226, 0, 296), (22, 19, 17), light, 1)
    for y in (-1, 1):
        m.ball((172, y * 21, 326), (7, 5, 14), fur, 1).ball((206, y * 22, 312), (5, 4, 6), DARK, 1)
        for x, bend in ((74, 8), (-78, -10)):
            m.tube([(x, y * 30, 178), (x + bend, y * 30, 92), (x, y * 30, 14)], [21, 13, 10], fur, 7).ball((x + 5, y * 30, 7), (19, 14, 9), light, 1)
    m.tube([(-114, 0, 200), (-136, 0, 150), (-134, 0, 118)], [7, 5, 9], fur, 5)
    m.slab([(-52, 196), (52, 196), (46, 262), (0, 292), (-46, 262)], -56, 56, (.80, .12, .07), axis=1)
    return m.slab([(-54, 190), (54, 190), (54, 204), (-54, 204)], -58, 58, AMBER, axis=1)


def pots():
    m = Model()
    for x, y, s, c in ((0, 0, 1.0, CLAY), (62, 28, .72, (.72, .40, .20)), (48, -44, .55, (.12, .34, .42))):
        outline = [(20 * s, 0), (40 * s, 34 * s), (36 * s, 66 * s), (17 * s, 84 * s), (23 * s, 96 * s), (15 * s, 96 * s)]
        part = Model().turned(outline, [c, np.array(c) * 1.15, c, np.array(c) * .8, DARK], 12, smooth=True)
        for points in part.points:
            points += V(x, y, 0)
        m.points += part.points
        m.paint += part.paint
        m.faces += [tuple(i + m.count for i in f) for f in part.faces]
        m.smooth += part.smooth
        m.count += part.count
    return m


def oasis():
    """Water with a damp green edge, lying almost flat."""
    n = 30
    a = np.arange(n) * 2 * math.pi / n
    r = 620 * (1 + .14 * np.sin(2 * a + .6) + .08 * np.sin(5 * a))
    m = Model()
    for scale, z, colour in ((1.22, 1.0, (.30, .38, .12)), (1.10, 3.0, (.22, .42, .14)), (1.0, 5.0, (.04, .42, .50)), (.72, 7.0, (.03, .30, .46))):
        m.add(np.stack([np.cos(a) * r * scale, np.sin(a) * r * scale * .66, np.full(n, z)], 1), [range(n)], colour)
    rng = np.random.RandomState(3)
    for i in range(34):
        t = rng.uniform(0, 7)
        k = 620 * (1 + .14 * math.sin(2 * t + .6) + .08 * math.sin(5 * t)) * rng.uniform(1.02, 1.12)
        x, y = math.cos(t) * k, math.sin(t) * k * .66
        m.tube([(x, y, 0), (x + rng.uniform(-14, 14), y + rng.uniform(-14, 14), rng.uniform(45, 95))], [5, .8], (.16, .44, .10), 4, caps=False)
    return m


def tumbleweed():
    """Rolls about its own middle, so unlike the rest it is not stood on the ground."""
    m, rng = Model(), np.random.RandomState(7)
    for i in range(9):
        spin = turn(rng.uniform(0, 180), rng.uniform(0, 180), rng.uniform(0, 180))
        r = rng.uniform(36, 48)
        ring = [spin @ V(math.cos(t) * r, math.sin(t) * r, rng.uniform(-7, 7)) for t in np.linspace(0, 2 * math.pi, 11)]
        m.tube(ring, 2.6, ((.42, .24, .10), (.56, .35, .15))[i % 2], 4, caps=False)
    return m


MODELS = dict(
    Tree_Oak=tree_oak, Tree_Elm=tree_elm, Tree_Blossom=tree_blossom, Tree_Pine=pine, Bush=bush, Flowers=flowers, Bench=bench, Floodlight=floodlight, Stand=stand, **PEOPLE,
    Clubhouse=clubhouse, Fountain=fountain, Hill=hill, Picnic=picnic,
    Tower_Steps=tower_steps, Tower_Round=tower_round, Tower_Twist=tower_twist, Tower_Slab=tower_slab, Tower_Low=tower_low, HoverCar=hover_car, Billboard=billboard, Deck=deck,
    Dunes=dunes, Dune=dune, Palm_A=lambda: palm(150, 560, 2), Palm_B=lambda: palm(-70, 420, 6), Cactus=cactus, Rock_A=lambda: rock(3, (150, 120, 95)), Rock_B=lambda: rock(11, (90, 105, 130)), Mesa=mesa, Pyramid=pyramid,
    Hut_Dome=lambda: hut(300, True, 3), Hut_Flat=lambda: hut(360, False, 5), Tent=tent, Camel=camel, Pots=pots, Oasis=oasis, Tumbleweed=tumbleweed)


def build(name, model):
    points = np.concatenate(model.points)
    paint = np.concatenate(model.paint)
    paint[:, :3] = np.clip(paint[:, :3], 0, 1) ** (1 / 2.2)
    mesh = bpy.data.meshes.new('SM_' + name)
    mesh.from_pydata(points.tolist(), [], model.faces)
    mesh.polygons.foreach_set('use_smooth', model.smooth)
    corners = np.zeros(len(mesh.loops), int)
    mesh.loops.foreach_get('vertex_index', corners)
    mesh.color_attributes.new('Paint', 'FLOAT_COLOR', 'CORNER').data.foreach_set('color', paint[corners].astype(np.float32).ravel())
    mesh.materials.append(bpy.data.materials.get('Paint') or bpy.data.materials.new('Paint'))
    mesh.update()
    thing = bpy.data.objects.new('SM_' + name, mesh)
    bpy.context.collection.objects.link(thing)
    triangles = sum(len(face) - 2 for face in model.faces)
    print('MESH %-14s triangles %6d  %s .. %s' % (name, triangles, points.min(0).round().astype(int), points.max(0).round().astype(int)))
    return thing


def picture(things, file):
    """All of them in a grid, each as big as its square allows."""
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE_NEXT'
    scene.eevee.taa_render_samples = 8
    scene.view_settings.view_transform = 'Standard'
    material = bpy.data.materials['Paint']
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader, colour, power, glow = nodes['Principled BSDF'], nodes.new('ShaderNodeVertexColor'), nodes.new('ShaderNodeGamma'), nodes.new('ShaderNodeMath')
    colour.layer_name, power.inputs[1].default_value, glow.operation = 'Paint', 2.2, 'MULTIPLY_ADD'
    glow.inputs[1].default_value, glow.inputs[2].default_value = -8, 8
    links.new(colour.outputs['Color'], power.inputs[0])
    links.new(power.outputs[0], shader.inputs['Base Color'])
    links.new(power.outputs[0], shader.inputs['Emission Color'])
    links.new(colour.outputs['Alpha'], glow.inputs[0])
    links.new(glow.outputs[0], shader.inputs['Emission Strength'])
    shader.inputs['Roughness'].default_value = .85
    world = bpy.data.worlds.new('w')
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes['Background'].inputs[0].default_value = (.5, .62, .8, 1)
    world.node_tree.nodes['Background'].inputs[1].default_value = .7
    sun = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN'))
    sun.data.energy = 3
    sun.rotation_euler = (math.radians(45), 0, math.radians(60))
    scene.collection.objects.link(sun)
    columns = math.ceil(math.sqrt(len(things) * 1.6))
    rows = math.ceil(len(things) / columns)
    for i, thing in enumerate(things):
        box = np.array([c[:] for c in thing.bound_box])
        middle, size = (box.min(0) + box.max(0)) / 2, np.linalg.norm(box.max(0) - box.min(0))
        scale = 1.15 / size
        thing.rotation_euler = (0, 0, math.radians(-55))
        turned = turn(z=-55) @ middle
        thing.scale = (scale,) * 3
        # Laid out on the plane that faces the camera.
        right, up = V(1, 0, 0), V(0, math.sin(math.radians(22)), math.cos(math.radians(22)))
        thing.location = right * (i % columns) + up * -(i // columns) - turned * scale
    camera = bpy.data.objects.new('camera', bpy.data.cameras.new('camera'))
    camera.data.type, camera.data.ortho_scale = 'ORTHO', max(columns, rows)
    middle = V(1, 0, 0) * (columns - 1) / 2 - V(0, math.sin(math.radians(22)), math.cos(math.radians(22))) * (rows - 1) / 2
    camera.location = middle + V(0, -math.cos(math.radians(22)), math.sin(math.radians(22))) * 30
    camera.rotation_euler = (math.radians(68), 0, 0)
    scene.collection.objects.link(camera)
    scene.camera = camera
    scene.render.resolution_x, scene.render.resolution_y = 1800, 1800 * rows // columns
    scene.render.filepath = file
    bpy.ops.render.render(write_still=True)
    print('SHEET', file)


if __name__ == '__main__':
    only = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    bpy.ops.wm.read_factory_settings(use_empty=True)
    units = bpy.context.scene.unit_settings
    units.system, units.scale_length = 'METRIC', 0.01
    os.makedirs(HERE + '/out', exist_ok=True)
    made = []
    for name, model in MODELS.items():
        if only and not any(part in name for part in only):
            continue
        thing = build(name, model())
        made.append(thing)
        bpy.ops.object.select_all(action='DESELECT')
        thing.select_set(True)
        bpy.context.view_layer.objects.active = thing
        bpy.ops.export_scene.fbx(filepath='%s/out/SM_%s.fbx' % (HERE, name), use_selection=True, object_types={'MESH'}, global_scale=1.0, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE',
                                 axis_forward='-Z', axis_up='Y', use_mesh_modifiers=False, mesh_smooth_type='FACE', colors_type='LINEAR', path_mode='STRIP', bake_anim=False)
    if os.environ.get('JF_SHEET'):
        picture(made, os.environ['JF_SHEET'])
