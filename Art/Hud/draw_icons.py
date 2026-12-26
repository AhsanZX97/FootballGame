"""Draws Icons.png, the little stickers on the match's screen: every power-up, and a few for the rest. Run it with:
python Art/Hud/draw_icons.py

Then import it with import_icons.py. The order of CELLS has to match EPowerUp and EHudIcon in UI/StickerPainter.h.
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

CELL = 256
ACROSS = 4
SMOOTH = 4
WIDE = CELL * SMOOTH

INK = (0, 14, 32)
WHITE = (255, 255, 255)

# In parts of a cell. The edge and the outline go round the outside of what is drawn, which has to leave room.
OUTLINE = 0.042
EDGE = 0.03


def mix(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def grown(mask, by):
    """The mask, swollen by a round brush."""
    wide = np.asarray(mask, dtype=np.float32) / 255
    reach = by * WIDE
    y, x = np.ogrid[-WIDE // 2:WIDE // 2, -WIDE // 2:WIDE // 2]
    brush = np.fft.ifftshift((x * x + y * y <= reach * reach).astype(np.float32))
    spread = np.fft.irfft2(np.fft.rfft2(wide) * np.fft.rfft2(brush), s=wide.shape)
    return Image.fromarray(((spread > 0.5) * 255).astype(np.uint8))


class Sticker:
    """Colours are piled up with fill, and finish puts the outline round all of it. Everything goes from 0 to 1 across the cell."""

    def __init__(self):
        self.face = Image.new("RGBA", (WIDE, WIDE), (0, 0, 0, 0))
        self.extra = Image.new("L", (WIDE, WIDE), 0)

    @staticmethod
    def mask(draw):
        made = Image.new("L", (WIDE, WIDE), 0)
        draw(ImageDraw.Draw(made))
        return made

    def fill(self, mask, top, bottom=None):
        """From one colour at the top of the mask to another at the bottom."""
        box = mask.getbbox()
        bottom = bottom or top
        rows = [mix(top, bottom, min(1, max(0, (y - box[1]) / (box[3] - box[1])))) for y in range(WIDE)]
        paint = Image.fromarray(np.repeat(np.array(rows, dtype=np.uint8)[:, None, :], WIDE, axis=1), "RGB")
        self.face.paste(paint, (0, 0), mask)
        return self

    def finish(self):
        solid = self.face.getchannel("A").point(lambda a: 255 if a else 0)
        out = Image.new("RGBA", (WIDE, WIDE), (0, 0, 0, 0))
        out.paste(WHITE + (255,), (0, 0), grown(solid, OUTLINE + EDGE))
        out.paste(INK + (255,), (0, 0), grown(solid, OUTLINE))
        out.alpha_composite(self.face)
        return out.resize((CELL, CELL), Image.LANCZOS)


def at(points):
    return [(x * WIDE, y * WIDE) for x, y in points]


def polygon(points):
    return Sticker.mask(lambda d: d.polygon(at(points), fill=255))


def rounded(points, by):
    """A polygon with its corners rounded off."""
    return grown(polygon(points), by)


def curved(points):
    """Cuts the corners off a polygon, and then the corners that leaves."""
    for _ in range(4):
        points = [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for a, b in zip(points, points[1:] + points[:1]) for t in (0.25, 0.75)]
    return points


def disc(x, y, r):
    return Sticker.mask(lambda d: d.ellipse(((x - r) * WIDE, (y - r) * WIDE, (x + r) * WIDE, (y + r) * WIDE), fill=255))


def both(a, b):
    return Image.fromarray(np.minimum(np.asarray(a), np.asarray(b)))


def without(a, b):
    return Image.fromarray(np.minimum(np.asarray(a), 255 - np.asarray(b)))


def either(*masks):
    out = np.asarray(masks[0])
    for mask in masks[1:]:
        out = np.maximum(out, np.asarray(mask))
    return Image.fromarray(out)


def turned(mask, degrees):
    return mask.rotate(degrees, resample=Image.BICUBIC, center=(WIDE / 2, WIDE / 2)).point(lambda a: 255 if a > 127 else 0)


def flipped(mask):
    return mask.transpose(Image.FLIP_TOP_BOTTOM)


ARROW = [(0.5, 0.15), (0.82, 0.48), (0.64, 0.48), (0.64, 0.83), (0.36, 0.83), (0.36, 0.48), (0.18, 0.48)]


def giant():
    shape = rounded(ARROW, 0.03)
    shine = both(shape, polygon([(0.5, 0.14), (0.14, 0.5), (0.43, 0.5), (0.43, 0.9), (0.3, 0.9), (0.3, 0.4)]))
    return Sticker().fill(shape, (190, 245, 70), (70, 190, 30)).fill(both(shape, turned(shine, 0)), (225, 255, 140), (120, 220, 60))


def shrink():
    shape = flipped(rounded(ARROW, 0.03))
    shine = both(shape, polygon([(0.3, 0.05), (0.43, 0.05), (0.43, 0.5), (0.52, 0.9), (0.14, 0.5), (0.3, 0.5)]))
    return Sticker().fill(shape, (178, 112, 255), (105, 40, 225)).fill(shine, (214, 170, 255), (150, 85, 250))


def bolt():
    shape = rounded([(0.6, 0.14), (0.24, 0.55), (0.46, 0.55), (0.38, 0.86), (0.76, 0.42), (0.53, 0.42)], 0.025)
    shine = both(shape, polygon([(0.6, 0.1), (0.2, 0.56), (0.36, 0.56), (0.58, 0.28)]))
    return Sticker().fill(shape, (255, 226, 40), (255, 160, 0)).fill(shine, (255, 247, 160), (255, 226, 70))


def flame(scale, up):
    points = []
    for x, y in [(0.52, 0.10), (0.60, 0.25), (0.72, 0.36), (0.79, 0.52), (0.77, 0.68), (0.67, 0.80), (0.5, 0.85), (0.33, 0.80), (0.23, 0.68),
                 (0.22, 0.52), (0.29, 0.38), (0.35, 0.47), (0.41, 0.40), (0.43, 0.25)]:
        points.append((0.5 + (x - 0.5) * scale, 0.86 - (0.86 - y) * scale - up))
    return rounded(curved(points), 0.028 * scale)


def fireball():
    return Sticker().fill(flame(1.0, 0), (255, 120, 20), (240, 40, 10)).fill(flame(0.66, 0.025), (255, 190, 20), (255, 140, 0)).fill(flame(0.36, 0.05), (255, 250, 190), (255, 225, 70))


def magnet():
    outer = either(disc(0.5, 0.56, 0.29), polygon([(0.21, 0.2), (0.79, 0.2), (0.79, 0.56), (0.21, 0.56)]))
    inner = either(disc(0.5, 0.56, 0.105), polygon([(0.395, 0.05), (0.605, 0.05), (0.605, 0.56), (0.395, 0.56)]))
    shape = turned(without(outer, inner), -16)
    tips = both(shape, turned(polygon([(0.1, 0.05), (0.9, 0.05), (0.9, 0.34), (0.1, 0.34)]), -16))
    rim = both(shape, turned(polygon([(0.1, 0.34), (0.9, 0.34), (0.9, 0.375), (0.1, 0.375)]), -16))
    return Sticker().fill(shape, (255, 70, 150), (215, 0, 90)).fill(tips, (255, 255, 255), (205, 215, 230)).fill(rim, INK)


def snowflake():
    def arm(draw):
        def line(a, b):
            draw.line(at([a, b]), fill=255, width=round(0.085 * WIDE))
            for x, y in at([a, b]):
                r = 0.0425 * WIDE
                draw.ellipse((x - r, y - r, x + r, y + r), fill=255)
        line((0.5, 0.5), (0.5, 0.14))
        line((0.5, 0.29), (0.385, 0.19))
        line((0.5, 0.29), (0.615, 0.19))
    one = Sticker.mask(arm)
    return Sticker().fill(either(*[turned(one, 60 * side) for side in range(6)]), (225, 248, 255), (90, 195, 255))


def star(x, y, r, turn, colours):
    points = []
    for corner in range(10):
        angle = math.radians(turn + corner * 36 - 90)
        reach = r if corner % 2 == 0 else r * 0.5
        points.append((x + math.cos(angle) * reach, y + math.sin(angle) * reach))
    return rounded(points, 0.022), colours


def dizzy():
    sticker = Sticker()
    for mask, (top, bottom) in (star(0.33, 0.36, 0.17, -14, ((255, 240, 130), (255, 190, 30))), star(0.7, 0.33, 0.13, 12, ((255, 200, 235), (255, 120, 200))),
                                star(0.56, 0.68, 0.19, 5, ((255, 160, 215), (240, 70, 165)))):
        sticker.fill(mask, top, bottom)
    return sticker


def beach_ball():
    ball = disc(0.5, 0.5, 0.35)
    sticker = Sticker().fill(ball, (255, 255, 255), (215, 230, 240))
    centre = (0.43, 0.4)
    for slice_at, colours in ((-100, ((255, 95, 80), (235, 50, 40))), (20, ((255, 215, 40), (255, 175, 0))), (140, ((20, 215, 175), (0, 170, 140)))):
        fan = [centre] + [(centre[0] + math.cos(math.radians(slice_at + d)) * 0.8, centre[1] + math.sin(math.radians(slice_at + d)) * 0.8) for d in range(0, 61, 6)]
        sticker.fill(both(ball, polygon(fan)), *colours)
    return sticker.fill(disc(centre[0], centre[1], 0.055), WHITE).fill(both(ball, without(disc(0.36, 0.33, 0.22), disc(0.39, 0.37, 0.22))), WHITE)


def moon():
    planet = disc(0.5, 0.5, 0.25)

    def loop(draw):
        draw.ellipse((0.07 * WIDE, 0.385 * WIDE, 0.93 * WIDE, 0.615 * WIDE), outline=255, width=round(0.055 * WIDE))
    ring = turned(Sticker.mask(loop), 20)
    front = both(ring, turned(polygon([(0, 0.5), (1, 0.5), (1, 1), (0, 1)]), 20))
    sticker = Sticker().fill(ring, (255, 214, 110), (255, 180, 50)).fill(planet, (200, 185, 255), (125, 105, 235))
    sticker.fill(both(planet, disc(0.42, 0.41, 0.065)), (165, 145, 250)).fill(both(planet, disc(0.58, 0.4, 0.04)), (165, 145, 250))
    sticker.fill(without(both(planet, grown(front, 0.022)), front), INK)
    return sticker.fill(front, (255, 214, 110), (255, 180, 50))


def crown():
    shape = rounded([(0.18, 0.32), (0.36, 0.5), (0.5, 0.22), (0.64, 0.5), (0.82, 0.32), (0.76, 0.76), (0.24, 0.76)], 0.03)
    sticker = Sticker().fill(either(shape, disc(0.17, 0.3, 0.055), disc(0.5, 0.2, 0.055), disc(0.83, 0.3, 0.055)), (255, 232, 70), (255, 165, 0))
    sticker.fill(both(shape, polygon([(0, 0.66), (1, 0.66), (1, 0.7), (0, 0.7)])), (232, 128, 0))
    return sticker.fill(disc(0.5, 0.57, 0.045), (255, 80, 70)).fill(disc(0.35, 0.6, 0.032), (60, 170, 255)).fill(disc(0.65, 0.6, 0.032), (60, 170, 255))


def cloud():
    shape = either(disc(0.33, 0.45, 0.15), disc(0.52, 0.36, 0.19), disc(0.69, 0.46, 0.14), rounded([(0.3, 0.46), (0.7, 0.46), (0.7, 0.55), (0.3, 0.55)], 0.05))
    sticker = Sticker()
    for x, y in ((0.32, 0.74), (0.5, 0.8), (0.68, 0.74)):
        drop = either(disc(x, y, 0.045), polygon([(x - 0.04, y - 0.018), (x + 0.012, y - 0.115), (x + 0.044, y - 0.008)]))
        sticker.fill(drop, (120, 210, 255), (30, 140, 240))
    return sticker.fill(shape, (205, 215, 235), (120, 135, 170))


def football():
    ball = disc(0.5, 0.5, 0.36)
    sticker = Sticker().fill(ball, (255, 255, 255), (205, 215, 230))

    def around(radius, turn):
        angle = math.radians(turn - 90)
        return 0.5 + math.cos(angle) * radius, 0.5 + math.sin(angle) * radius
    sticker.fill(polygon([around(0.15, side * 72) for side in range(5)]), INK)
    for side in range(5):
        seam = Sticker.mask(lambda d, s=side: d.line(at([around(0.13, s * 72), around(0.3, s * 72)]), fill=255, width=round(0.03 * WIDE)))
        patch = polygon([around(0.27, side * 72 - 18), around(0.27, side * 72 + 18), around(0.4, side * 72 + 27), around(0.4, side * 72 - 27)])
        sticker.fill(both(ball, either(seam, patch)), INK)
    return sticker


CELLS = [giant, bolt, fireball, magnet, snowflake, shrink, dizzy, beach_ball, moon, crown, cloud, football]

sheet = Image.new("RGBA", (CELL * ACROSS, CELL * ACROSS), (0, 0, 0, 0))
for index, draw in enumerate(CELLS):
    sheet.paste(draw().finish(), (index % ACROSS * CELL, index // ACROSS * CELL))

# The colour of what cannot be seen, or a dark rim creeps in from it as the picture is scaled down.
pixels = np.asarray(sheet).copy()
pixels[pixels[..., 3] == 0] = (255, 255, 255, 0)
Image.fromarray(pixels, "RGBA").save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "Icons.png"))
