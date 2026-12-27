#!/usr/bin/env python3
"""Synthesizes the dock's hover sounds: assets/sounds/dock-hover-{soft,wood,deep,tick}-{1,2,3}.wav.

Each is a short tap: a body whose pitch drops as it lands, quieter overtones that keep it audible on small speakers,
and for the lower ones a breath of dull noise at the moment of contact. Everything is damped quickly, so nothing rings,
and both ends fade to zero, so nothing clicks.
"""

import math
import random
import struct
import wave
from pathlib import Path
from typing import NamedTuple

RATE = 48000
DROP_TIME = 0.006


class Sound(NamedTuple):
    body: float  # Hz, where the pitch settles
    decay: float  # seconds, like every time below
    overtones: tuple[tuple[float, float, float], ...]  # ratio to the body, level, decay
    lowpass: float | None  # Hz
    # Pitch relative to the body and level in dB of each take, so that repeats don't sound mechanical.
    takes: tuple[tuple[float, float], ...] = ((1.0, 0.0), (1.05, -0.6), (0.955, -0.3))
    drop: float = 0.45  # how much higher the pitch starts, as a share of the body
    contact: tuple[float, float] = (0.55, 0.0022)  # level and decay of the noise
    duration: float = 0.085
    attack: float = 0.0015
    release: float = 0.025
    peak: float = -1.0  # dBFS; low sounds need more level to seem as loud


SOUNDS = {
    "soft": Sound(235.0, 0.012, ((2.35, 0.42, 0.0065),), 1400.0),
    "wood": Sound(330.0, 0.009, ((2.62, 0.5, 0.005),), 2000.0),
    "deep": Sound(170.0, 0.015, ((2.5, 0.5, 0.008),), 1000.0),
    "tick": Sound(
        body=920.0,
        decay=0.0085,
        overtones=((2.02, 0.22, 0.0045), (3.1, 0.06, 0.0025)),
        lowpass=None,
        takes=((1.0, 0.0), (1.049, -0.8), (0.957, -0.4)),
        drop=0.2,
        contact=(0.0, 0.001),
        duration=0.042,
        attack=0.0025,
        release=0.014,
        peak=-6.0,
    ),
}


def lowpass(samples: list[float], cutoff: float) -> list[float]:
    keep = math.exp(-2 * math.pi * cutoff / RATE)
    state = 0.0
    out = []
    for sample in samples:
        state = (1 - keep) * sample + keep * state
        out.append(state)
    return out


def render(sound: Sound, pitch: float, seed: int) -> list[float]:
    noise = random.Random(seed)
    contact, contact_decay = sound.contact
    count = round(sound.duration * RATE)
    samples = []
    phase = 0.0
    for i in range(count):
        t = i / RATE
        phase += 2 * math.pi * pitch * (1 + sound.drop * math.exp(-t / DROP_TIME)) / RATE
        value = math.exp(-t / sound.decay) * math.sin(phase)
        for ratio, level, decay in sound.overtones:
            value += level * math.exp(-t / decay) * math.sin(ratio * phase)
        value += contact * math.exp(-t / contact_decay) * noise.uniform(-1, 1)
        samples.append(value)
    if sound.lowpass is not None:
        samples = lowpass(lowpass(samples, sound.lowpass), sound.lowpass)
    for i in range(count):
        t, left = i / RATE, (count - 1 - i) / RATE
        if t < sound.attack:
            samples[i] *= 0.5 - 0.5 * math.cos(math.pi * t / sound.attack)
        if left < sound.release:
            samples[i] *= 0.5 - 0.5 * math.cos(math.pi * left / sound.release)
    return samples


def main() -> None:
    folder = Path(__file__).resolve().parent.parent / "assets" / "sounds"
    folder.mkdir(parents=True, exist_ok=True)
    for name, sound in SOUNDS.items():
        for take, (pitch, level) in enumerate(sound.takes, start=1):
            samples = render(sound, sound.body * pitch, take)
            gain = 10 ** ((sound.peak + level) / 20) / max(abs(s) for s in samples)
            with wave.open(str(folder / f"dock-hover-{name}-{take}.wav"), "wb") as out:
                out.setnchannels(1)
                out.setsampwidth(2)
                out.setframerate(RATE)
                out.writeframes(b"".join(struct.pack("<h", round(s * gain * 32767)) for s in samples))


if __name__ == "__main__":
    main()
