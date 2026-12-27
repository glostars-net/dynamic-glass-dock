#!/usr/bin/env python3
"""Synthesizes the dock's hover ticks: assets/sounds/dock-hover-{1,2,3}.wav.

Each is a short, rounded wooden tap: a low sine with two quieter, faster-fading partials. The raised-cosine
attack and tail start and end at zero, so there is no click at either edge.
"""

import math
import struct
import wave
from pathlib import Path

RATE = 48000
DURATION = 0.042
ATTACK = 0.0025
RELEASE = 0.014
PEAK_DBFS = -6.0
# Ratio to the base pitch, level, decay time in seconds.
PARTIALS = ((1.0, 1.0, 0.0085), (2.02, 0.22, 0.0045), (3.1, 0.06, 0.0025))
# Base pitch in Hz, level in dB relative to PEAK_DBFS.
VARIANTS = ((920.0, 0.0), (965.0, -0.8), (880.0, -0.4))


def tick(pitch: float) -> list[float]:
    samples = []
    count = round(DURATION * RATE)
    for i in range(count):
        t = i / RATE
        # The pitch eases down a little, like something being touched rather than a beep.
        phase = 2 * math.pi * pitch * (t + 0.0012 * (1 - math.exp(-t / 0.006)))
        value = sum(level * math.exp(-t / decay) * math.sin(ratio * phase) for ratio, level, decay in PARTIALS)
        if t < ATTACK:
            value *= 0.5 - 0.5 * math.cos(math.pi * t / ATTACK)
        left = (count - 1 - i) / RATE
        if left < RELEASE:
            value *= 0.5 - 0.5 * math.cos(math.pi * left / RELEASE)
        samples.append(value)
    return samples


def main() -> None:
    folder = Path(__file__).resolve().parent.parent / "assets" / "sounds"
    folder.mkdir(parents=True, exist_ok=True)
    for index, (pitch, level) in enumerate(VARIANTS, start=1):
        samples = tick(pitch)
        gain = 10 ** ((PEAK_DBFS + level) / 20) / max(abs(s) for s in samples)
        with wave.open(str(folder / f"dock-hover-{index}.wav"), "wb") as out:
            out.setnchannels(1)
            out.setsampwidth(2)
            out.setframerate(RATE)
            out.writeframes(b"".join(struct.pack("<h", round(s * gain * 32767)) for s in samples))


if __name__ == "__main__":
    main()
