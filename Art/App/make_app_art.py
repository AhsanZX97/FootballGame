"""Makes the Android icons and launch picture, and T_Loading.png for the loading screen, from Icon.png and Feature.png. Needs numpy, scipy and Pillow:

python Art/App/make_app_art.py

Android's go straight to Build/Android/res, where packaging picks them up. After changing Feature.png, run import_loading.py as well.
"""
import os

import numpy as np
from PIL import Image
from scipy import ndimage

HERE = os.path.dirname(os.path.abspath(__file__))
RES = os.path.join(HERE, "..", "..", "Build", "Android", "res")

# The icon before Android 8, in pixels. The folder without a density is what Unreal's own icon is in, so it has to be replaced too.
OLD_ICONS = {"drawable": 48, "drawable-ldpi": 36, "drawable-mdpi": 48, "drawable-hdpi": 72, "drawable-xhdpi": 96, "drawable-xxhdpi": 144, "drawable-xxxhdpi": 192}

# Since then the phone cuts the icon into a shape of its own: a 108 square of which it shows the middle 72 at most, as a circle on many phones.
LAYER, SHOWN = 432, 288
# How wide the logo's rounded square is drawn. The players' arms just fit in the circle.
DRAWN = 284
# The glow around the logo's edge, which would show up as a line once there is something beyond it.
RIM = 22

# Wide enough for the longest phones. The game cuts off what does not fit at the sides.
LOADING = (2256, 940)
# How much of each side is used to carry on from it, and how far out it is blurred by how much.
EDGE = 100
SOFTEN = (12, 3), (40, 8), (110, 18)


def save(image, *path):
    path = os.path.join(*path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    image.save(path, optimize=True)


def spread(rgb, known, blur):
    """Fills in what is not known from the nearest pixel that is, softer the further out it is."""
    away, (rows, columns) = ndimage.distance_transform_edt(~known, return_indices=True)
    filled = rgb[rows, columns]
    soft = np.stack([ndimage.gaussian_filter(filled[..., c], blur, mode="nearest") for c in range(3)], -1)
    share = np.clip(away / blur, 0, 1)[..., None]
    return filled * (1 - share) + soft * share


def make_icons():
    icon = Image.open(os.path.join(HERE, "Icon.png")).convert("RGBA")
    icon = icon.crop(icon.getchannel("A").point(lambda a: 255 * (a > 127)).getbbox())
    for folder, size in OLD_ICONS.items():
        # Halving colours that are see-through at the edge would bring in whatever is hidden there.
        save(icon.convert("RGBa").resize((size, size), Image.LANCZOS).convert("RGBA"), RES, folder, "icon.png")

    size = round(icon.width * LAYER / DRAWN)
    layer = np.zeros((size, size, 4))
    left, top = (size - icon.width) // 2, (size - icon.height) // 2
    layer[top:top + icon.height, left:left + icon.width] = np.asarray(icon, float)
    known = ndimage.distance_transform_edt(layer[..., 3] > 250) > RIM
    whole = Image.fromarray(np.uint8(np.clip(spread(layer[..., :3], known, 24), 0, 255).round()))
    save(whole.resize((LAYER, LAYER), Image.LANCZOS), RES, "drawable-nodpi", "icon_picture.png")


def make_loading():
    feature = Image.open(os.path.join(HERE, "Feature.png")).convert("RGB")
    feature = np.asarray(feature.resize((round(feature.width * LOADING[1] / feature.height), LOADING[1]), Image.LANCZOS), float)
    side = (LOADING[0] - feature.shape[1]) // 2
    beyond = ((0, 0), (side, LOADING[0] - feature.shape[1] - side), (0, 0))

    # Only the stadium at the very edge is mirrored, over and over, or there would be a second striker. The blur hides that.
    strips = np.pad(feature[:, :EDGE], ((0, 0), (side, 0), (0, 0)), mode="symmetric"), np.pad(feature[:, -EDGE:], beyond[:1] + ((0, beyond[1][1]), (0, 0)), mode="symmetric")
    whole = np.concatenate([strips[0], feature[:, EDGE:-EDGE], strips[1]], 1)
    x = np.arange(LOADING[0])
    outside = np.maximum(side - x, x - (side + feature.shape[1] - 1))
    for reach, blur in SOFTEN:
        soft = np.stack([ndimage.gaussian_filter(whole[..., c], (blur, blur * 2), mode="nearest") for c in range(3)], -1)
        share = np.clip(outside / reach, 0, 1)[None, :, None]
        whole = whole * (1 - share) + soft * share
    whole = Image.fromarray(np.uint8(np.clip(whole, 0, 255).round()))
    save(whole, HERE, "T_Loading.png")

    # Android stretches this one over the screen, so it is cut to the shape of most phones. In a folder for a density, it would be blown up in memory first.
    width = round(LOADING[1] * 20 / 9)
    left = (LOADING[0] - width) // 2
    save(whole.crop((left, 0, left + width, LOADING[1])), RES, "drawable-nodpi", "launch_picture.png")


make_icons()
make_loading()
