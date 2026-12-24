"""Draws T_Face.png, the eyes, brows, mouths and cheek marks a face is made of, and T_Digits.png for shirt numbers. Plain Python with numpy and Pillow.

T_Face is a grid of 8 by 8 cells. Red is the line colour, green the second colour (iris, or the inside of a mouth) and blue is always white.
Eyes, brows and cheeks are drawn as the one on the right of the screen and mirrored, so right is outwards. A cell is 13cm across for eyes, 14 for brows,
18 for mouths and 24 for cheeks, whose left edge is the middle of the face. The order here is the order of the lists in Source/FootballGame/Locker/Wardrobe.cpp."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
CELL, GRID, SS = 256, 8, 2
N = CELL * SS
Y, X = np.mgrid[0:N, 0:N]
UNIT_X, UNIT_Y = (X + .5) / N - .5, .5 - (Y + .5) / N      # -0.5 to 0.5, up is positive


class Cell:
    """Draws in cm on a cell of the given width."""
    def __init__(self, width):
        self.x, self.y, self.px = UNIT_X * width, UNIT_Y * width, width / N
        self.rgb = np.zeros((N, N, 3))

    def put(self, sd, channel):
        """Paints over whatever is there. sd is a signed distance, negative inside."""
        a = np.clip(.5 - sd / (self.px * SS), 0, 1)[..., None]
        ink = np.zeros(3) if channel is None else np.eye(3)[channel]
        self.rgb = self.rgb * (1 - a) + ink * a
        return self

    def oval(self, cx, cy, rx, ry, turn=0):
        t = np.radians(turn); x, y = self.x - cx, self.y - cy
        u, v = x * np.cos(t) + y * np.sin(t), -x * np.sin(t) + y * np.cos(t)
        k = np.sqrt((u / rx) ** 2 + (v / ry) ** 2)
        return k * (k - 1) / np.maximum(np.sqrt((u / rx ** 2) ** 2 + (v / ry ** 2) ** 2), 1e-6)

    def line(self, *points, r=.6, r2=None):
        """A stroke through the points, thinning from r to r2."""
        d = np.full((N, N), 1e3); n = len(points) - 1; r2 = r if r2 is None else r2
        for i, ((ax, ay), (bx, by)) in enumerate(zip(points, points[1:])):
            dx, dy = bx - ax, by - ay; t = np.clip(((self.x - ax) * dx + (self.y - ay) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
            d = np.minimum(d, np.hypot(self.x - ax - t * dx, self.y - ay - t * dy) - (r + (r2 - r) * (i + t) / n))
        return d

    def arc(self, cx, cy, rx, ry, a0, a1, r=.6, r2=None, n=24):
        a = np.radians(np.linspace(a0, a1, n)); return self.line(*[(cx + rx * np.cos(t), cy + ry * np.sin(t)) for t in a], r=r, r2=r2)

    def heart(self, cx, cy, size):
        x, y = np.abs(self.x - cx) / size, (self.y - cy) / size + .55
        d = np.where(x + y > 1, np.hypot(x - .25, y - .75) - np.sqrt(2) / 4, np.sqrt(np.minimum(x ** 2 + (y - 1) ** 2, (x - .5 * np.maximum(x + y, 0)) ** 2 + (y - .5 * np.maximum(x + y, 0)) ** 2)) * np.sign(x - y))
        return d * size

    def below(self, y, slope=0): return self.y - y - slope * self.x
    def above(self, y, slope=0): return y + slope * self.x - self.y


INK, SECOND, WHITE = 0, 1, 2
both = np.maximum
either = np.minimum


# ---- eyes ----------------------------------------------------------------------------------------------------------------
def eye(draw):
    c = Cell(13); draw(c); return c
def lit(c, x=-1.2, y=2.4, k=1): c.put(c.oval(x, y, 1.35 * k, 1.7 * k), WHITE).put(c.oval(x + 2.5, y - 5, .7 * k, .8 * k), WHITE)
def bright(c): c.put(c.oval(0, 0, 3.7, 5.7), INK); lit(c)
def dots(c): c.put(c.oval(0, 0, 2.3, 2.9), INK)
def tall(c): c.put(c.oval(0, 0, 1.7, 4.4), INK)
def coloured(c): c.put(c.oval(0, 0, 4.0, 5.6), INK).put(c.oval(0, -.6, 3.1, 4.5), SECOND).put(c.oval(0, 0, 1.8, 2.7), INK); lit(c)
def round_(c): c.put(c.oval(0, 0, 5.2, 5.6), INK).put(c.oval(0, 0, 4.5, 4.9), WHITE).put(c.oval(-.7, -.3, 2.7, 3.2), SECOND).put(c.oval(-.7, -.3, 1.5, 1.8), INK).put(c.oval(-1.4, 1.1, .7, .8), WHITE)
def lashes(c):
    round_(c); c.put(c.arc(0, 0, 5.0, 5.4, 20, 160, r=.75), INK)
    for a, b in (((3.9, 3.6), (5.9, 5.0)), ((4.9, 1.9), (6.2, 2.8))): c.put(c.line(a, b, r=.55, r2=.2), INK)
def lidded(top, slope):
    def draw(c):
        white = both(c.oval(0, 0, 5.2, 5.2), c.below(top, slope)); c.put(white - .7, INK).put(white, WHITE)
        c.put(both(c.oval(-.4, -.6, 2.6, 3.1), white), SECOND).put(both(c.oval(-.4, -.6, 1.4, 1.7), white), INK).put(c.line((-5.3, top - 5.3 * slope), (5.4, top + 5.4 * slope), r=.8), INK)
    return draw
sleepy, angry, worried = lidded(.6, 0), lidded(1.6, .38), lidded(1.6, -.38)
def cat(c): c.put(c.oval(0, 0, 5.4, 4.5, 14), INK).put(c.oval(0, 0, 4.6, 3.7, 14), SECOND).put(c.oval(0, 0, 1.0, 3.5), INK).put(c.oval(-1.3, 1.5, .7, .8), WHITE).put(c.line((4.4, 1.9), (6.1, 3.9), r=.8, r2=.2), INK)
def narrow(c): shape = both(c.oval(0, -2.4, 5.8, 4.6), c.oval(0, 2.0, 5.8, 4.0)); c.put(shape - .55, INK).put(shape, WHITE).put(both(c.oval(-.2, 0, 1.9, 2.4), shape), SECOND).put(both(c.oval(-.2, 0, 1.0, 1.3), shape), INK)
def happy(c): c.put(c.arc(0, -2.6, 4.0, 4.8, 12, 168, r=.95), INK)
def closed(c): c.put(c.arc(0, 1.6, 4.0, 3.4, 195, 345, r=.85), INK)
def wink(c): c.put(c.line((4.0, 3.2), (-3.0, 0), (4.0, -3.2), r=.95), INK)
def cross(c): c.put(either(c.line((-3.2, -3.4), (3.2, 3.4), r=1.0), c.line((-3.2, 3.4), (3.2, -3.4), r=1.0)), INK)
def hearts(c): c.put(c.heart(0, 0, 9.2), SECOND).put(c.oval(-2.4, 2.4, .8, .9), WHITE)
def stars(c):
    a = np.arctan2(c.x, c.y) * 5 / (2 * np.pi); t = np.abs(a - np.round(a)) * 2; d = np.hypot(c.x, c.y) - 5.6 * (1 - .5 * t ** .8); c.put(d, SECOND)
def swirl(c): a = np.linspace(0, 5.2 * np.pi, 70); c.put(c.line(*[(.30 * t * np.cos(t), .32 * t * np.sin(t)) for t in a], r=.5), INK)
EYES = [bright, dots, tall, coloured, round_, lashes, sleepy, angry, worried, cat, narrow, happy, closed, wink, cross, hearts, stars, swirl]


# ---- brows ---------------------------------------------------------------------------------------------------------------
def brow(draw):
    c = Cell(14); c.put(draw(c), INK); return c
BROWS = [
    lambda c: c.line((-3.9, -.5), (0, 1.0), (3.8, -.3), r=1.05, r2=.85),
    lambda c: c.line((-4.2, 0), (4.2, 0), r=1.15),
    lambda c: c.line((-4.4, -.8), (0, 1.0), (4.6, .4), r=1.9, r2=1.2),
    lambda c: c.line((-4.0, -.4), (0, .8), (4.0, 0), r=.5),
    lambda c: c.line((-4.2, -1.6), (1.4, 1.4), (4.6, .2), r=1.5, r2=.4),
    lambda c: c.oval(-1.6, 0, 2.0, 1.4),
    lambda c: both(c.line((-3.9, -.5), (0, 1.0), (4.2, -.3), r=1.3, r2=1.0), -c.line((1.6, -3), (2.6, 3), r=.55))]


# ---- mouths --------------------------------------------------------------------------------------------------------------
def mouth(draw):
    c = Cell(18); draw(c); return c
def smile(c): c.put(c.arc(0, 5.2, 7.0, 6.2, 222, 318, r=.75), INK)
def flat(c): c.put(c.line((-3.6, 0), (3.6, 0), r=.7), INK)
def little(c): c.put(c.arc(0, 1.2, 2.2, 1.8, 200, 340, r=.65), INK)
def smirk(c): c.put(c.line((-4.4, -.1), (-2.8, -.7), (-1.0, -.9), (.8, -.7), (2.4, -.1), (3.8, .9), (4.9, 2.2), r=.7), INK)
def frown(c): c.put(c.arc(0, -5.0, 6.4, 5.6, 48, 132, r=.75), INK)
def open_(w, h, teeth=True, tongue=True):
    def draw(c):
        shape = both(c.oval(0, 1.6, w, h), c.below(1.6)); c.put(shape - .7, INK)
        if tongue: c.put(both(c.oval(0, 1.6 - h, w * .62, h * .48), shape), SECOND)
        if teeth: c.put(both(both(shape, c.above(1.6 - h * .3)), np.abs(c.x) - w), WHITE)
    return draw
grin, laugh = open_(5.6, 4.4), open_(7.2, 7.2)
def shout(c): shape = c.oval(0, -.6, 5.0, 6.0); c.put(shape - .7, INK).put(both(c.oval(0, -5.4, 3.4, 3.2), shape), SECOND).put(both(shape, c.above(3.2)), WHITE)
def gasp(c): c.put(c.oval(0, -.4, 2.6, 3.2), INK).put(c.oval(0, -1.8, 1.5, 1.3), SECOND)
def tongue_out(c): c.put(c.oval(1.2, -2.4, 2.7, 3.2), INK).put(c.oval(1.2, -2.3, 2.0, 2.5), SECOND).put(c.line((1.2, -1.2), (1.2, -2.8), r=.25), INK).put(both(c.arc(0, 5.2, 7.0, 6.2, 222, 318, r=.75), c.above(-1.6)), INK)
def gritted(c):
    box = np.maximum(np.abs(c.x) - 4.6, np.abs(c.y) - 1.7) - .5; c.put(box - .7, INK).put(box, WHITE).put(both(either(np.min([np.abs(c.x - k) for k in (-3, -1, 1, 3)], axis=0), np.abs(c.y)) - .22, box), INK)
def cat_mouth(c): c.put(either(c.arc(-2.1, 1.0, 2.1, 1.9, 185, 360, r=.6), c.arc(2.1, 1.0, 2.1, 1.9, 180, 355, r=.6)), INK)
def fangs(c):
    c.put(c.arc(0, 5.2, 7.0, 6.2, 218, 322, r=.7), INK)
    for x in (-2.7, 2.7): tooth = both(np.abs(c.x - x) + (-c.y - 1.0) * .42 - 1.1, np.maximum(c.below(-.9), c.above(-3.4))); c.put(tooth - .4, INK).put(tooth, WHITE)
def wavy(c): x = np.linspace(-5, 5, 30); c.put(c.line(*[(t, .9 * np.sin(t * 1.9)) for t in x], r=.65), INK)
def kiss(c): c.put(either(c.arc(0, 1.2, 1.7, 1.2, -100, 95, r=.65), c.arc(0, -1.2, 1.7, 1.2, -95, 100, r=.65)), INK)
def gap(c): grin(c); c.put(both(np.abs(c.x) - .55, both(c.above(.2), c.below(1.7))), INK)
MOUTHS = [smile, flat, little, smirk, frown, grin, laugh, shout, gasp, tongue_out, gritted, cat_mouth, fangs, wavy, kiss, gap]


# ---- cheeks --------------------------------------------------------------------------------------------------------------
def cheek(draw):
    """x runs from the middle of the face, 0, outwards."""
    c = Cell(24); c.x = c.x + 12; d = draw(c)
    if isinstance(d, tuple): c.rgb[..., INK] = np.clip(d[0], 0, 1)
    else: c.put(d, INK)
    return c
def soft(sd, fade): return (np.clip(-sd / fade, 0, 1) ** .8,)
CHEEKS = [
    lambda c: soft(c.oval(13.5, 0, 5.0, 3.6), 2.2),
    lambda c: np.min([c.line((10.5 + i * 2.6, -1.7), (12.1 + i * 2.6, 1.7), r=.5) for i in range(3)], axis=0),
    lambda c: soft(both(c.oval(0, 1.5, 18.5, 3.8), c.x - 18), 2.4),
    lambda c: np.min([c.oval(x, y, .75, .75) for x, y in ((9.5, 1.2), (12.4, 2.2), (15.2, 1.0), (11.0, -1.4), (13.8, -1.2), (7.2, -.4))], axis=0),
    lambda c: np.min([c.line((11.5, y), (19.5, y * 1.9 + .6), r=.45, r2=.25) for y in (2.0, 0, -2.0)], axis=0),
    lambda c: c.line(*[(13.5 + .27 * t * np.cos(t), .27 * t * np.sin(t)) for t in np.linspace(0, 4.4 * np.pi, 60)], r=.45),
    lambda c: c.heart(13.5, 0, 6.0),
    lambda c: both(either(np.abs(c.y - 1.5) - 1.15, np.abs(c.y + 1.9) - 1.15), np.abs(c.x - 12.5) - 5.0)]


def shrink(rgb): return rgb.reshape(CELL, SS, CELL, SS, 3).mean((1, 3))
def face_sheet():
    sheet = np.zeros((CELL * GRID, CELL * GRID, 3))
    for first, draw, kinds in ((0, eye, EYES), (24, brow, BROWS), (32, mouth, MOUTHS), (48, cheek, CHEEKS)):
        for i, kind in enumerate(kinds):
            row, column = divmod(first + i, GRID); sheet[row * CELL:(row + 1) * CELL, column * CELL:(column + 1) * CELL] = shrink(draw(kind).rgb)
    return sheet


# ---- numbers -------------------------------------------------------------------------------------------------------------
# Strokes on a grid 0..1 across and 0..1 up. Drawn blocky, like shirt numbers.
DIGITS = {
    0: [[(0, .15), (0, .85), (.2, 1), (.8, 1), (1, .85), (1, .15), (.8, 0), (.2, 0), (0, .15)]], 1: [[(.12, .82), (.5, 1), (.5, 0)], [(.1, 0), (.9, 0)]],
    2: [[(0, .82), (.2, 1), (.8, 1), (1, .85), (1, .62), (0, .14), (0, 0), (1, 0)]], 3: [[(0, 1), (1, 1), (.45, .58), (.8, .58), (1, .44), (1, .15), (.8, 0), (.2, 0), (0, .15)]],
    4: [[(.75, 0), (.75, 1), (0, .3), (1, .3)]], 5: [[(1, 1), (.05, 1), (.05, .58), (.8, .58), (1, .44), (1, .15), (.8, 0), (.2, 0), (0, .12)]],
    6: [[(.95, .88), (.78, 1), (.2, 1), (0, .85), (0, .15), (.2, 0), (.8, 0), (1, .15), (1, .42), (.8, .56), (0, .56)]], 7: [[(0, 1), (1, 1), (.35, 0)]],
    8: [[(.2, .54), (.04, .7), (.04, .86), (.2, 1), (.8, 1), (.96, .86), (.96, .7), (.8, .54), (.2, .54), (0, .38), (0, .15), (.2, 0), (.8, 0), (1, .15), (1, .38), (.8, .54)]],
    9: [[(.05, .12), (.22, 0), (.8, 0), (1, .15), (1, .85), (.8, 1), (.2, 1), (0, .85), (0, .58), (.2, .44), (1, .44)]]}
def digit_sheet():
    """Eight across and two down, each 128 by 256."""
    w, h, s = 128, 256, 4; sheet = np.zeros((h * 2, w * 8)); y, x = np.mgrid[0:h * s, 0:w * s] / s
    for n, strokes in DIGITS.items():
        d = np.full(x.shape, 1e3)
        for points in strokes:
            q = [(29 + a * 70, 230 - b * 204) for a, b in points]
            for (ax, ay), (bx, by) in zip(q, q[1:]):
                t = np.clip(((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2), 0, 1); d = np.minimum(d, np.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay)))
        row, column = divmod(n, 8); sheet[row * h:(row + 1) * h, column * w:(column + 1) * w] = np.clip(17.5 - d, 0, 1).reshape(h, s, w, s).mean((1, 3))
    return np.repeat(sheet[..., None], 3, 2)


def save(name, pixels): Image.fromarray((np.clip(pixels, 0, 1) * 255 + .5).astype(np.uint8)).save(os.path.join(HERE, name), optimize=True); print('drew', name, pixels.shape)
if __name__ == '__main__':
    save('T_Face.png', face_sheet()); save('T_Digits.png', digit_sheet())
