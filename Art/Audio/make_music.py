"""Makes the stand-in music, MUS_Menu.wav and MUS_Match.wav in Art/Audio/out: a funky loop each, played by a few synthesizers.

python Art/Audio/make_music.py

They are there so that the game has something to play until real tracks are chosen. To use one of those, save it as
Art/Audio/music/MUS_Menu.wav or MUS_Match.wav, which are used in place of these. A track has to loop.

Everything that rings past the end is wrapped round to the start, so the loops have no seam.
"""
import os

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

from make_sounds import OUT, RATE, fade, noise, notes, rise, sweep, times


class Loop:
    """A stretch of music to put notes into, by step. There are 16 steps to a bar."""

    def __init__(self, tempo, bars, swing):
        self.step = 60.0 / tempo / 4
        self.swing = swing
        self.length = int(round(self.step * 16 * bars * RATE))
        self.dry = np.zeros((self.length, 2))
        self.wet = np.zeros((self.length, 2))

    def add(self, bar, step, sound, loud=1.0, pan=0.0, echo=0.0):
        late = self.swing * self.step if int(step) % 2 else 0.0
        at = int(((bar * 16 + step) * self.step + late) * RATE)
        where = (at + np.arange(len(sound))) % self.length
        # Equally loud wherever it is placed.
        sides = np.array([np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)]) * loud
        np.add.at(self.dry, where, sound[:, None] * sides)
        if echo:
            np.add.at(self.wet, where, sound[:, None] * sides * echo)

    def room(self):
        """Echoes in time with the music, and a short tail. Worked out going round and round, like the rest."""
        spectrum = np.fft.rfft(self.wet, axis=0)
        rng = np.random.default_rng(7)
        t = times(0.9)
        tail = rng.standard_normal((len(t), 2)) * fade(t, 0.16)[:, None] * 0.03
        reply = np.zeros((self.length, 2))
        reply[:len(t)] += tail
        for count, side in ((1, 0), (2, 1), (3, 0)):
            reply[int(count * 3 * self.step * RATE), side] += 0.42 ** count
        return np.fft.irfft(spectrum * np.fft.rfft(reply, axis=0), n=self.length, axis=0)

    def mix(self, loud):
        both = self.dry + self.room()
        # Filtered over three times round and cut from the middle, so that the filter does not start cold at the seam.
        rumble = butter(2, 38, "highpass", fs=RATE, output="sos")
        both = sosfilt(rumble, np.vstack([both] * 3), axis=0)[self.length:self.length * 2]
        both = both / np.sqrt(np.mean(both ** 2)) * 10 ** (loud / 20)
        return np.tanh(both * 1.1) / 1.1


# The band

def kick_drum():
    t = times(0.32)
    return sweep(t, 170, 48, 0.035) * fade(t, 0.1) + 0.35 * noise(t, 1200, 5000, 1) * fade(t, 0.004)


def snare(seed=2):
    t = times(0.26)
    return 0.55 * sweep(t, 260, 185, 0.02) * fade(t, 0.05) + 0.7 * noise(t, 900, 8500, seed) * fade(t, 0.055)


def clap():
    t = times(0.3)
    hands = sum(np.where(t >= at, fade(np.maximum(t - at, 0), 0.007), 0) for at in (0.0, 0.011, 0.023)) + np.where(t >= 0.03, fade(np.maximum(t - 0.03, 0), 0.06), 0)
    return 0.6 * noise(t, 800, 4200, 3) * hands


def hat(is_open=False, seed=4):
    t = times(0.24 if is_open else 0.06)
    return noise(t, 6500, 15000, seed) * fade(t, 0.07 if is_open else 0.014)


def shaker(seed):
    t = times(0.09)
    return noise(t, 4500, 11000, seed) * np.sin(np.pi * np.clip(t / 0.08, 0, 1)) ** 2


def conga(pitch):
    t = times(0.24)
    return sweep(t, pitch * 1.25, pitch, 0.012) * fade(t, 0.07) + 0.25 * noise(t, 900, 3500, 5) * fade(t, 0.005)


def bass(pitch, length):
    t = times(length + 0.08)
    held = np.where(t < length, 1.0, fade(np.maximum(t - length, 0), 0.02)) * rise(t, 0.004)
    # Bright as it is plucked, then rounder: each overtone dies away sooner than the one below.
    tone = sum(np.sin(2 * np.pi * pitch * k * t) / k * np.exp(-t * (k - 1) * 3.2) for k in range(1, 9))
    return np.tanh(1.3 * tone) * held * (0.55 + 0.45 * fade(t, 0.25))


def keys(pitch, length):
    """An electric piano, which is one tone bending another."""
    t = times(length + 0.25)
    held = np.where(t < length, 1.0, fade(np.maximum(t - length, 0), 0.06)) * rise(t, 0.003)
    bark = 1.6 * fade(t, 0.12) + 0.35
    tone = np.sin(2 * np.pi * pitch * t + bark * np.sin(2 * np.pi * pitch * t)) + 0.18 * np.sin(2 * np.pi * pitch * 14 * t) * fade(t, 0.03)
    return tone * held * fade(t, 0.9) * (1 + 0.12 * np.sin(2 * np.pi * 5 * t))


def scratch_guitar(pitch, seed):
    """A muted string: a short burst of noise going round a loop as long as the note."""
    length = int(0.11 * RATE)
    period = int(RATE / pitch)
    string = np.random.default_rng(seed).uniform(-1, 1, period)
    out = np.empty(length)
    for index in range(length):
        out[index] = string[index % period]
        string[index % period] = 0.985 * 0.5 * (string[index % period] + string[(index + 1) % period])
    t = times(0.11)[:length]
    return sosfilt(butter(1, 350, "highpass", fs=RATE, output="sos"), out) * fade(t, 0.045)


def horn_stab(pitch, length):
    t = times(length + 0.12)
    held = np.where(t < length, 1.0, fade(np.maximum(t - length, 0), 0.03)) * rise(t, 0.012)
    tone = sum(np.sin(k * 2 * np.pi * pitch * detune * t) / k ** 1.15 for detune in (0.997, 1.0, 1.004) for k in range(1, 10))
    return sosfilt(butter(1, 4200, fs=RATE, output="sos"), tone) / 3 * held


def whistler(pitch, length, slide=0.0):
    """The tune: somebody whistling to themselves."""
    t = times(length + 0.1)
    held = np.where(t < length, 1.0, fade(np.maximum(t - length, 0), 0.025)) * rise(t, 0.02)
    bend = pitch * (1 + 0.007 * np.sin(2 * np.pi * 5.6 * t) * rise(t, 0.2) - slide * np.exp(-t / 0.03))
    phase = 2 * np.pi * np.cumsum(bend) / RATE
    return (np.sin(phase) + 0.12 * np.sin(2 * phase) + 0.06 * noise(t, pitch * 0.9, pitch * 1.6, 6)) * held


def drums(loop, bar, fill=False, busy=False, clapping=True):
    for step in ((0, 7, 10) if bar % 2 == 0 else (0, 3, 10)):
        loop.add(bar, step, kick_drum(), 0.95)
    for step in (4, 12):
        loop.add(bar, step, snare(), 0.42, 0.05, 0.12)
        if clapping:
            loop.add(bar, step, clap(), 0.5, -0.12, 0.2)
    for step in range(0, 16) if busy else range(0, 16, 2):
        loud = 0.17 if step % 4 == 2 else 0.11 if step % 2 == 0 else 0.06
        loop.add(bar, step, hat(seed=20 + step), loud, 0.3)
    loop.add(bar, 14, hat(True), 0.13, 0.3)
    for step in range(16):
        loop.add(bar, step, shaker(40 + step), 0.09 if step % 4 == 2 else 0.045, -0.4)
    if fill:
        for step, loud in ((11, 0.2), (13, 0.28), (14, 0.34), (15, 0.42)):
            loop.add(bar, step, snare(8 + step), loud, 0.05, 0.1)


def chord(loop, bar, step, names, length, loud):
    for index, pitch in enumerate(notes(names)):
        loop.add(bar, step, keys(pitch, length), loud, -0.35 + 0.2 * index, 0.25)


def menu():
    """Sunny and unhurried: 16 bars in C, with the tune coming in halfway through."""
    loop = Loop(100, 16, 0.18)
    harmony = [("E3 G3 B3 D4", "C2"), ("G3 C4 E4 A4", "A1"), ("F3 A3 C4 E4", "D2"), ("F3 A3 B3 E4", "G1")]
    for bar in range(16):
        names, root = harmony[bar % 4]
        low = notes(root)[0]
        fifth = low * 1.5
        drums(loop, bar, fill=bar % 8 == 7, clapping=bar >= 4)
        for step, pitch, length in ((0, low, 0.26), (3, low, 0.09), (6, low * 2, 0.11), (7, fifth, 0.09), (10, low, 0.2), (13, fifth, 0.1), (14, low * 2, 0.12)):
            loop.add(bar, step, bass(pitch, length), 0.4)
        chord(loop, bar, 2, names, 0.16, 0.11)
        chord(loop, bar, 6, names, 0.32, 0.1)
        chord(loop, bar, 11, names, 0.14, 0.11)
        for step in (1, 3, 5, 8, 9, 13, 15):
            loop.add(bar, step, scratch_guitar(notes("E4")[0] if step % 4 else notes("G4")[0], bar * 16 + step), 0.13, 0.55, 0.1)
        loop.add(bar, 11, conga(330), 0.15, -0.5, 0.1)
        loop.add(bar, 14, conga(250), 0.17, -0.5, 0.1)
    tune = [
        (0, "E5", 3, 0), (3, "G5", 2, 0), (6, "A5", 3, 0.05), (10, "G5", 4, 0),
        (16, "E5", 2, 0), (19, "C5", 2, 0), (22, "D5", 2, 0), (24, "E5", 6, 0.05),
        (32, "F5", 3, 0), (35, "A5", 2, 0), (38, "C6", 4, 0.05), (43, "A5", 3, 0),
        (48, "G5", 3, 0), (51, "F5", 2, 0), (54, "E5", 2, 0), (56, "D5", 6, 0.05)]
    for phrase in (8, 12):
        for step, name, steps, slide in tune:
            loop.add(phrase + step // 16, step % 16, whistler(notes(name)[0], steps * loop.step * 0.9, slide), 0.17, 0.1, 0.5)
    for bar in (7, 15):
        for step, names in ((8, "G4 B4 D5"), (10, "G4 B4 D5"), (13, "A4 C5 E5")):
            for pitch in notes(names):
                loop.add(bar, step, horn_stab(pitch, 0.1), 0.09, 0.2, 0.3)
    return loop.mix(-17)


def match():
    """Leaner, quicker and in a minor key, with no tune to get tired of: 16 bars led by the bass."""
    loop = Loop(112, 16, 0.12)
    harmony = [("G3 B3 D4 F#4", "E2"), ("G3 B3 D4 F#4", "E2"), ("G3 C4 E4 A4", "A1"), ("F#3 A3 C4 E4", "B1")]
    for bar in range(16):
        names, root = harmony[bar % 4]
        low = notes(root)[0]
        full = bar >= 8
        drums(loop, bar, fill=bar % 8 == 7, busy=full, clapping=full)
        line = ((0, 1, 0.16), (2, 1, 0.07), (3, 2, 0.09), (6, 1.782, 0.11), (8, 1, 0.12), (10, 1.189, 0.1), (11, 1.335, 0.1), (13, 1.5, 0.09), (14, 1.782, 0.13))
        for step, above, length in line:
            loop.add(bar, step, bass(low * above, length), 0.42)
        if bar % 2 == 1 or full:
            chord(loop, bar, 4, names, 0.12, 0.1)
            chord(loop, bar, 7, names, 0.12, 0.1)
        for step in (2, 3, 6, 9, 10, 14):
            loop.add(bar, step, scratch_guitar(notes("B3")[0] if step % 3 else notes("E4")[0], bar * 16 + step), 0.16, 0.5, 0.08)
        for step, pitch in ((3, 330), (6, 330), (7, 250), (11, 330), (14, 250), (15, 250)):
            loop.add(bar, step, conga(pitch), 0.13, -0.5, 0.08)
        if bar % 4 == 3:
            for step in (0, 3):
                for pitch in notes("F#4 A4 D5"):
                    loop.add(bar, step, horn_stab(pitch, 0.09), 0.1, 0.2, 0.35)
    return loop.mix(-17)


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, make in (("MUS_Menu", menu), ("MUS_Match", match)):
        music = make()
        wavfile.write(os.path.join(OUT, name + ".wav"), RATE, np.round(music * 32767).astype(np.int16))
        seam = np.abs(music[0] - music[-1]).max()
        print("%s %.1f s  loudness %.1f dB  peak %.2f  jump at the seam %.3f (usual step %.3f)" % (
            name, len(music) / RATE, 10 * np.log10(np.mean(music ** 2)), np.abs(music).max(), seam, np.abs(np.diff(music, axis=0)).max()))


if __name__ == "__main__":
    main()
