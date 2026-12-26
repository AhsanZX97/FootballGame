"""Makes every sound effect from scratch, as WAV files in Art/Audio/out. Nothing is recorded or sampled, so all of it is ours.

python Art/Audio/make_sounds.py          all of them
python Art/Audio/make_sounds.py Kick     only those with Kick in the name

Phone speakers play next to nothing below about 400 Hz, so whatever has to be heard on one needs something above that: a
kick is a thump for headphones and a smack for phones. Effects are mono, because the game places them on the pitch.
"""
import os
import sys

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt, sosfiltfilt

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")


# Building blocks

def times(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def fade(t, seconds):
    """Dies away to about a third in this long."""
    return np.exp(-t / seconds)


def rise(t, seconds):
    return np.clip(t / seconds, 0.0, 1.0)


def sweep(t, start, end, seconds):
    """A tone that slides from one pitch to another, and settles there."""
    pitch = end + (start - end) * np.exp(-t / seconds)
    return np.sin(2 * np.pi * np.cumsum(pitch) / RATE)


def noise(t, low, high, seed):
    band = butter(2, [low, min(high, RATE * 0.45)], "bandpass", fs=RATE, output="sos")
    made = sosfilt(band, np.random.default_rng(seed).standard_normal(len(t) + RATE // 10))[RATE // 10:]
    return made / np.abs(made).max()


def ring(t, partials):
    """Struck metal, glass or a bell: (pitch, loudness, how long it lasts) for each tone in it."""
    return sum(loud * np.sin(2 * np.pi * pitch * t) * fade(t, lasts) for pitch, loud, lasts in partials)


def pluck(t, pitch, lasts=0.16):
    """One bright rounded note, for chimes and jingles."""
    return ring(t, [(pitch, 1.0, lasts), (pitch * 2, 0.45, lasts * 0.6), (pitch * 3, 0.18, lasts * 0.35), (pitch * 4.02, 0.1, lasts * 0.2)]) * rise(t, 0.002)


def brass(t, pitch, length, seed=0):
    """A section of horns, for a fanfare."""
    voices = np.zeros(len(t))
    for detune in (-0.004, 0.0, 0.005):
        phase = 2 * np.pi * pitch * (1 + detune) * t + 0.25 * np.sin(2 * np.pi * 5.2 * t) * rise(t, 0.3)
        voices += sum(np.sin(k * phase) / k ** 1.25 for k in range(1, 9))
    bright = sosfilt(butter(1, 3600, fs=RATE, output="sos"), voices)
    return bright / 3 * rise(t, 0.02) * np.where(t < length, 1.0, fade(np.maximum(t - length, 0), 0.07))


def place(total, *parts):
    """Lays (start, sound) pairs over each other."""
    mix = np.zeros(int(total * RATE))
    for start, sound in parts:
        at = int(start * RATE)
        room = min(len(sound), len(mix) - at)
        mix[at:at + room] += sound[:room]
    return mix


def crowd(seconds, seed, swell, bright=1.0):
    """Lots of people at once: bands of noise around the vowel they are shouting, each wavering in its own time."""
    t = times(seconds)
    rng = np.random.default_rng(seed)
    total = np.zeros(len(t))
    for centre, loud in ((480, 1.0), (820, 0.9), (1250, 0.6 * bright), (2500, 0.3 * bright)):
        for _ in range(5):
            middle = centre * rng.uniform(0.86, 1.16)
            waver = 1 + 0.45 * np.sin(2 * np.pi * rng.uniform(2.5, 7.0) * t + rng.uniform(0, 6.28))
            total += loud * waver * noise(t, middle * 0.82, middle * 1.2, int(rng.integers(1 << 30)))
    return total / np.abs(total).max() * swell(t)


def notes(names):
    """C4 is middle C."""
    steps = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
    return [440.0 * 2 ** ((steps[n[0]] + n.count("#") - n.count("b") + 12 * (int(n[-1]) + 1) - 69) / 12) for n in names.split()]


# The ball

def kick(take):
    t = times(0.26)
    lean = (1.0, 0.93, 1.08)[take]
    thump = sweep(t, 190 * lean, 78 * lean, 0.028) * fade(t, 0.055)
    body = sweep(t, 620 * lean, 330 * lean, 0.02) * fade(t, 0.034)
    smack = noise(t, 700, 3400, 10 + take) * fade(t, 0.013)
    return 0.8 * thump + 0.75 * body + 0.75 * smack


def power_kick(take):
    t = times(0.55)
    lean = (1.0, 0.92)[take]
    boom = sweep(t, 210 * lean, 52 * lean, 0.045) * fade(t, 0.13)
    body = sweep(t, 900 * lean, 300 * lean, 0.03) * fade(t, 0.06)
    crack = noise(t, 900, 6500, 20 + take) * fade(t, 0.02)
    rush = noise(t, 500, 2400, 30 + take) * fade(t, 0.12) * rise(t, 0.02)
    return np.tanh(1.5 * (0.9 * boom + 0.8 * body + 0.9 * crack + 0.28 * rush))


def bounce(take):
    t = times(0.2)
    lean = (1.0, 1.09, 0.92)[take]
    low = sweep(t, 230 * lean, 150 * lean, 0.02) * fade(t, 0.04)
    # The air inside a ball rings when it is dropped, which is what makes it sound like one.
    air = ring(t, [(560 * lean, 0.8, 0.03), (915 * lean, 0.5, 0.022), (1420 * lean, 0.22, 0.014)])
    slap = noise(t, 900, 3600, 40 + take) * fade(t, 0.006)
    return 0.6 * low + 0.8 * air + 0.45 * slap


def wall(take):
    t = times(0.42)
    lean = (1.0, 1.07, 0.94)[take]
    boards = ring(t, [(196 * lean, 0.8, 0.07), (430 * lean, 0.75, 0.055), (688 * lean, 0.5, 0.04), (1130 * lean, 0.3, 0.03)])
    rattle = noise(t, 1300, 5200, 50 + take) * fade(t, 0.09) * (0.6 + 0.4 * np.sin(2 * np.pi * 34 * t) ** 2)
    slap = noise(t, 500, 2600, 60 + take) * fade(t, 0.012)
    return boards + 0.22 * rattle + 0.6 * slap


def post(take):
    t = times(1.0)
    lean = (1.0, 1.045)[take]
    metal = ring(t, [(612 * lean, 0.9, 0.3), (1406 * lean, 0.6, 0.22), (1423 * lean, 0.4, 0.2), (2570 * lean, 0.3, 0.12), (4080 * lean, 0.14, 0.06)])
    clunk = sweep(t, 420, 210, 0.02) * fade(t, 0.03) + 0.7 * noise(t, 800, 4000, 70 + take) * fade(t, 0.01)
    return metal * rise(t, 0.0015) + 0.8 * clunk


# The referee

def blast(seconds, seed):
    """A pea whistle: two pitches that beat against each other, a rattle, and breath."""
    t = times(seconds + 0.06)
    pea = 0.5 + 0.5 * np.sin(2 * np.pi * 38 * t + 0.6 * np.sin(2 * np.pi * 7 * t))
    wobble = 2 * np.pi * np.cumsum(1 + 0.018 * pea) / RATE
    tone = np.sin(1980 * wobble) + 0.7 * np.sin(2115 * wobble) + 0.12 * np.sin(3960 * wobble)
    breath = noise(t, 1500, 5000, seed)
    held = rise(t, 0.012) * np.clip((seconds + 0.05 - t) / 0.05, 0, 1)
    return (tone * (0.45 + 0.55 * pea) + 0.35 * breath) * held


def whistle(take):
    return blast(0.34, 80)


def full_time(take):
    return place(1.65, (0.0, blast(0.2, 81)), (0.32, blast(0.2, 82)), (0.64, blast(0.85, 83)))


# What happens in a match

def goal(take):
    cheer = crowd(3.4, 90, lambda t: rise(t, 0.16) * np.where(t < 1.3, 1.0, fade(np.maximum(t - 1.3, 0), 0.7)))
    chord = [(at, brass(times(1.2), pitch, length)) for at, length, names in ((0.0, 0.13, "G3 B3 D4 G4"), (0.17, 0.13, "G3 C4 E4 G4"), (0.34, 0.75, "G3 D4 G4 B4 D5")) for pitch in notes(names)]
    horns = place(3.4, *chord)
    return 0.6 * cheer + 0.5 * horns / np.abs(horns).max()


def conceded(take):
    groan = crowd(2.4, 91, lambda t: rise(t, 0.12) * fade(t, 0.75), bright=0.35)
    # The groan itself falls, and so do the horns.
    fall = [(at, brass(times(0.9), pitch, length)) for at, length, name in ((0.0, 0.24, "E4"), (0.28, 0.24, "Eb4"), (0.56, 0.5, "D4")) for pitch in (notes(name)[0], notes(name)[0] / 2)]
    horns = place(2.4, *fall)
    return 0.6 * groan + 0.42 * horns / np.abs(horns).max()


# These two wait for the final whistle, which is blown as they start.

def won(take):
    tune = [(0.95, 0.11, "C4 E4 G4"), (1.1, 0.11, "C4 E4 G4"), (1.25, 0.11, "C4 E4 G4"), (1.4, 0.3, "E4 G4 C5"), (1.75, 0.13, "D4 G4 B4"), (1.93, 1.0, "E4 G4 C5 E5")]
    horns = place(4.4, *[(at, brass(times(1.6), pitch, length)) for at, length, names in tune for pitch in notes(names)])
    cheer = place(4.4, (0.8, crowd(3.6, 92, lambda t: rise(t, 0.5) * np.where(t < 1.9, 1.0, fade(np.maximum(t - 1.9, 0), 0.6)))))
    return 0.62 * horns / np.abs(horns).max() + 0.4 * cheer


def lost(take):
    tune = [(0.95, 0.26, "G4 Eb4"), (1.27, 0.26, "F4 D4"), (1.59, 0.26, "Eb4 C4"), (1.91, 0.8, "D4 B3 G3")]
    horns = place(3.6, *[(at, brass(times(1.4), pitch, length)) for at, length, names in tune for pitch in notes(names)])
    return horns


def style(take):
    t = times(0.42)
    first, second = notes("E5 B5")
    return place(0.42, (0.0, pluck(t, first, 0.08)), (0.055, pluck(t, second, 0.12)))


def super_jump(take):
    t = times(0.6)
    spring = np.sin(2 * np.pi * np.cumsum(260 + 900 * (t / 0.6) ** 1.4 + 26 * np.sin(2 * np.pi * 21 * t)) / RATE) * fade(t, 0.24)
    air = noise(t, 700, 4200, 95) * np.sin(np.pi * np.clip(t / 0.5, 0, 1)) ** 2
    return 0.8 * spring * rise(t, 0.006) + 0.4 * air


def power_up_ready(take):
    """One has landed on the pitch: a bubble popping up."""
    t = times(0.3)
    bubble = np.sin(2 * np.pi * np.cumsum(420 + 900 * np.clip(t / 0.09, 0, 1) ** 2) / RATE) * fade(t, 0.055) * rise(t, 0.004)
    return place(0.42, (0.0, bubble), (0.1, 0.55 * pluck(t, notes("A5")[0], 0.09)))


def power_up_taken(take):
    t = times(0.5)
    run = [(0.055 * step, pluck(t, pitch, 0.12)) for step, pitch in enumerate(notes("C5 E5 G5 C6 E6"))]
    thump = sweep(t, 300, 90, 0.03) * fade(t, 0.06)
    return place(0.85, (0.0, 0.8 * thump), *run)


def freeze(take):
    t = times(1.1)
    rng = np.random.default_rng(97)
    crackle = [(rng.uniform(0.0, 0.42) ** 1.4, 0.5 * ring(times(0.3), [(rng.uniform(2200, 5200), 1.0, 0.04)])) for _ in range(16)]
    ice = ring(t, [(1320, 0.6, 0.35), (1980, 0.5, 0.3), (2637, 0.35, 0.25), (3520, 0.2, 0.18)]) * rise(t, 0.01)
    gust = noise(t, 900, 3000, 98) * np.sin(np.pi * np.clip(t / 0.8, 0, 1)) ** 2
    return place(1.1, (0.0, 0.7 * ice), (0.0, 0.35 * gust), *crackle)


def blast_away(take):
    """Knocked flying by a fireball."""
    t = times(0.9)
    boom = sweep(t, 160, 42, 0.07) * fade(t, 0.2)
    fire = noise(t, 350, 3200, 99) * fade(t, 0.16) * (0.7 + 0.3 * np.sin(2 * np.pi * 23 * t))
    return np.tanh(1.7 * (0.9 * boom + 0.8 * fire + 0.5 * sweep(t, 700, 240, 0.04) * fade(t, 0.07)))


def flatten(take):
    """Trodden on by a giant."""
    t = times(0.6)
    stomp = sweep(t, 170, 55, 0.04) * fade(t, 0.12)
    squash = np.sin(2 * np.pi * np.cumsum(900 * np.exp(-t / 0.09) + 190) / RATE) * fade(t, 0.09)
    return np.tanh(1.4 * (stomp + 0.7 * squash + 0.5 * noise(t, 500, 2600, 100) * fade(t, 0.02)))


def joined(take):
    """Somebody has come into the lobby: a doorbell."""
    t = times(0.7)
    first, second = notes("G5 C6")
    return place(0.9, (0.0, pluck(t, first, 0.22)), (0.15, pluck(t, second, 0.28)))


# The menus

def menu_pick(take):
    t = times(0.07)
    return ring(t, [(1150, 1.0, 0.012), (2300, 0.35, 0.007)]) * rise(t, 0.001)


def menu_press(take):
    t = times(0.16)
    pop = np.sin(2 * np.pi * np.cumsum(520 + 520 * np.clip(t / 0.035, 0, 1)) / RATE) * fade(t, 0.03)
    return pop * rise(t, 0.002) + 0.3 * noise(t, 1500, 5000, 101) * fade(t, 0.004)


def menu_back(take):
    t = times(0.16)
    pop = np.sin(2 * np.pi * np.cumsum(940 - 480 * np.clip(t / 0.045, 0, 1)) / RATE) * fade(t, 0.032)
    return pop * rise(t, 0.002) + 0.2 * noise(t, 1200, 4000, 102) * fade(t, 0.004)


def menu_bought(take):
    """A till: the drawer, then coins."""
    t = times(0.8)
    drawer = noise(t, 900, 4200, 103) * fade(t, 0.018)
    bell = ring(t, [(2093, 1.0, 0.26), (2637, 0.7, 0.24), (4186, 0.35, 0.12), (5274, 0.2, 0.08)]) * rise(t, 0.002)
    return place(0.95, (0.0, 0.5 * drawer), (0.075, 0.55 * drawer), (0.1, 0.8 * bell))


# What each is called, how many takes there are of it, and how loud it is to sound (dB) where phones can play it.
# The takes sit at the same level, and rare or important things sit above the ones that never stop.
SOUNDS = {
    "SFX_Kick": (kick, 3, -21),
    "SFX_PowerKick": (power_kick, 2, -17),
    "SFX_Bounce": (bounce, 3, -23),
    "SFX_Wall": (wall, 3, -22),
    "SFX_Post": (post, 2, -19),
    "SFX_Whistle": (whistle, 1, -21),
    "SFX_FullTime": (full_time, 1, -20),
    "SFX_Goal": (goal, 1, -16),
    "SFX_Conceded": (conceded, 1, -19),
    "SFX_Won": (won, 1, -17),
    "SFX_Lost": (lost, 1, -20),
    "SFX_Style": (style, 1, -21),
    "SFX_SuperJump": (super_jump, 1, -20),
    "SFX_PowerUpReady": (power_up_ready, 1, -23),
    "SFX_PowerUpTaken": (power_up_taken, 1, -19),
    "SFX_Freeze": (freeze, 1, -20),
    "SFX_Blasted": (blast_away, 1, -17),
    "SFX_Flattened": (flatten, 1, -19),
    "SFX_Joined": (joined, 1, -21),
    "UI_Pick": (menu_pick, 1, -31),
    "UI_Press": (menu_press, 1, -25),
    "UI_Back": (menu_back, 1, -26),
    "UI_Bought": (menu_bought, 1, -22),
}


def loudness(sound):
    """How loud its loudest tenth of a second is through a phone's speaker, in dB."""
    speaker = sosfilt(butter(2, [450, 9000], "bandpass", fs=RATE, output="sos"), sound)
    window = min(len(speaker), RATE // 10)
    power = np.convolve(speaker ** 2, np.ones(window) / (RATE // 10), "valid").max()
    return 10 * np.log10(power + 1e-12)


def limit(sound, ceiling=0.9):
    """Rounds off peaks above the ceiling, rather than cutting them flat."""
    knee = ceiling * 0.7
    over = np.abs(sound) > knee
    shaped = sound.copy()
    shaped[over] = np.sign(sound[over]) * (knee + (ceiling - knee) * np.tanh((np.abs(sound[over]) - knee) / (ceiling - knee)))
    return shaped


def finish(sound, target):
    end = min(len(sound), int(0.012 * RATE))
    sound = sound - sound.mean()
    sound[-end:] *= np.linspace(1, 0, end)
    for _ in range(4):
        sound = limit(sound * 10 ** ((target - loudness(sound)) / 20))
    return sound


def save(name, sound):
    os.makedirs(OUT, exist_ok=True)
    wavfile.write(os.path.join(OUT, name + ".wav"), RATE, np.round(np.clip(sound, -1, 1) * 32767).astype(np.int16))


def main():
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    for name, (make, takes, target) in SOUNDS.items():
        if only in name:
            for take in range(takes):
                sound = finish(make(take), target)
                take_name = name if take == 0 else "%s_%d" % (name, take + 1)
                save(take_name, sound)
                print("%-20s %.2f s  phone %6.1f dB  peak %.2f" % (take_name, len(sound) / RATE, loudness(sound), np.abs(sound).max()))


if __name__ == "__main__":
    main()
