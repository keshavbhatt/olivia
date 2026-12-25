"""A few bars of chords, bass and drums, so the visualizer has something to move to."""
import wave

import numpy as np

RATE = 44100
BEAT = 60 / 108
CHORDS = [(57, 60, 64, 67), (53, 57, 60, 64), (48, 55, 60, 64), (55, 59, 62, 67)]


def tone(note, seconds, kind=(1, .5, .33, .25, .16, .12, .08, .06)):
    t = np.arange(int(seconds * RATE)) / RATE
    pitch = 440 * 2 ** ((note - 69) / 12)
    return sum(part * np.sin(2 * np.pi * pitch * (k + 1) * t) for k, part in enumerate(kind)) * np.exp(-t * 1.8)


def put(into, sound, at, loud):
    start = int(at * RATE)
    end = min(len(into), start + len(sound))
    into[start:end] += loud * sound[:end - start]


def air(length, rng):
    """Strings and cymbals in one: noise that falls with the pitch and swells in slow waves along it."""
    size = 4096
    pitch = np.fft.rfftfreq(size, 1 / RATE)
    out = np.zeros(length + size)
    fade = np.hanning(size)
    for step, at in enumerate(range(0, length, size // 2)):
        turn = step * size / 2 / RATE
        swell = sum(np.exp(-((np.log2(pitch + 1) - centre - .7 * np.sin(turn * speed)) / .55) ** 2)
                    for centre, speed in ((6.6, 1.1), (8.4, .7), (10.2, 1.3), (12.1, .9), (13.4, 1.7)))
        beat = .55 + .45 * np.exp(-((turn / BEAT) % 1) * 3)
        phases = np.exp(2j * np.pi * rng.random(len(pitch)))
        out[at:at + size] += np.fft.irfft(phases * swell * beat / (pitch + 60) ** .3, size) * fade
    return out[:length] / np.abs(out).max()


def write(file, bars=8):
    rng = np.random.default_rng(3)
    out = np.zeros(int(bars * 4 * BEAT * RATE))
    t = np.arange(int(.3 * RATE)) / RATE
    kick = np.sin(2 * np.pi * (48 * t + 9 * (1 - np.exp(-t * 34)))) * np.exp(-t * 13)
    noise = rng.normal(size=len(t))
    snare, hat = noise * np.exp(-t * 22), np.diff(noise, prepend=0) * np.exp(-t * 60)
    for bar in range(bars):
        chord, at = CHORDS[bar % 4], bar * 4 * BEAT
        for note in chord:
            put(out, tone(note, 3.8 * BEAT), at, .10)
        for eighth in range(8):
            put(out, tone(chord[0] - 24, .5 * BEAT), at + eighth * BEAT / 2, .22)
            put(out, tone(chord[(eighth * 3 + bar) % 4] + 12 * (1 + eighth % 2), .9 * BEAT), at + eighth * BEAT / 2, .10)
            put(out, hat, at + eighth * BEAT / 2, .05)
        for beat in range(4):
            put(out, kick if beat % 2 == 0 else snare, at + beat * BEAT, .55 if beat % 2 == 0 else .16)
    out = out / np.abs(out).max() + 1.3 * air(len(out), rng)
    out = np.int16(out / np.abs(out).max() * 26000)
    with wave.open(str(file), "wb") as sound:
        sound.setnchannels(1)
        sound.setsampwidth(2)
        sound.setframerate(RATE)
        sound.writeframes(out.tobytes())
