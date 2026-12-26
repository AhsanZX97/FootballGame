"""Draws Coin.png, a gold coin with a football on it in the logo's colours. Run it with: python Art/Menu/draw_coin.py

Then import it with import_coin.py. It has to read at the size of a word, so there is little on it.
"""
import math
import os

from PIL import Image, ImageDraw, ImageFilter

SIZE = 256
SMOOTH = 4
WIDE = SIZE * SMOOTH
MIDDLE = WIDE / 2

INK = (0, 14, 32, 255)
RIM = (255, 176, 0, 255)
SHADE = (232, 128, 0, 255)
LIGHT = (255, 232, 92)
DARK = (255, 190, 16)
WHITE = (255, 255, 255, 255)


def disc(draw, radius, colour, drop=0.0):
    r = radius * WIDE
    y = MIDDLE + drop * WIDE
    draw.ellipse((MIDDLE - r, y - r, MIDDLE + r, y + r), fill=colour)


def point(radius, turn):
    angle = math.radians(turn - 90)
    return (MIDDLE + math.cos(angle) * radius * WIDE, MIDDLE + math.sin(angle) * radius * WIDE)


coin = Image.new("RGBA", (WIDE, WIDE), (0, 0, 0, 0))
draw = ImageDraw.Draw(coin)
disc(draw, 0.495, INK)
disc(draw, 0.435, SHADE)
disc(draw, 0.425, RIM, -0.01)

# The face fades from light at the top to gold at the bottom.
face = Image.new("RGBA", (WIDE, WIDE))
paint = ImageDraw.Draw(face)
for y in range(WIDE):
    t = min(1.0, max(0.0, (y / WIDE - 0.17) / 0.66))
    paint.line((0, y, WIDE, y), fill=tuple(round(a + (b - a) * t) for a, b in zip(LIGHT, DARK)) + (255,))
mask = Image.new("L", (WIDE, WIDE), 0)
disc(ImageDraw.Draw(mask), 0.335, 255)
coin.paste(face, (0, 0), mask)

# A football: a patch in the middle, and seams out to the edge.
seams = Image.new("RGBA", (WIDE, WIDE), (0, 0, 0, 0))
draw = ImageDraw.Draw(seams)
for side in range(5):
    draw.line((point(0.13, side * 72), point(0.34, side * 72)), fill=INK, width=round(0.04 * WIDE))
    draw.polygon([point(0.27, side * 72 - 15), point(0.27, side * 72 + 15), point(0.36, side * 72 + 21), point(0.36, side * 72 - 21)], fill=INK)
draw.polygon([point(0.155, side * 72) for side in range(5)], fill=INK)
coin.paste(seams, (0, 0), Image.composite(seams.getchannel("A"), Image.new("L", (WIDE, WIDE), 0), mask))

# A glint along the top left of the rim.
glint = Image.new("RGBA", (WIDE, WIDE), (0, 0, 0, 0))
box = [MIDDLE - 0.385 * WIDE, MIDDLE - 0.395 * WIDE, MIDDLE + 0.385 * WIDE, MIDDLE + 0.375 * WIDE]
ImageDraw.Draw(glint).arc(box, 195, 265, fill=WHITE, width=round(0.03 * WIDE))
coin.alpha_composite(glint.filter(ImageFilter.GaussianBlur(SMOOTH)))

coin.resize((SIZE, SIZE), Image.LANCZOS).save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "Coin.png"))
