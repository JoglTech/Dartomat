#!/usr/bin/env python3
"""Synthesizes the app's sound effects (app/resources/sounds/*.wav).

Made from sine waves and noise, so they belong to the project. Run again
after changing a sound: python3 tools/make_sounds.py
"""
import math
import os
import random
import struct
import wave

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "app", "resources", "sounds")


def silence(seconds):
    return [0.0] * int(seconds * RATE)


def mix(target, source, start_seconds=0.0, gain=1.0):
    start = int(start_seconds * RATE)
    if len(target) < start + len(source):
        target.extend([0.0] * (start + len(source) - len(target)))
    for i, value in enumerate(source):
        target[start + i] += gain * value
    return target


def bell(frequency, seconds, decay=4.0):
    samples = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        envelope = math.exp(-decay * t) * min(1.0, t / 0.004)
        value = math.sin(2 * math.pi * frequency * t) + 0.35 * math.sin(2 * math.pi * 2 * frequency * t) \
            + 0.12 * math.sin(2 * math.pi * 3 * frequency * t)
        samples.append(envelope * value)
    return samples


def tone(frequency, seconds, decay=3.0):
    """A soft square-ish tone (odd harmonics), for the bust."""
    samples = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        envelope = math.exp(-decay * t) * min(1.0, t / 0.005) * min(1.0, (seconds - t) / 0.02)
        value = sum(math.sin(2 * math.pi * k * frequency * t) / k for k in (1, 3, 5))
        samples.append(envelope * value)
    return samples


def noise(seconds, low, high, rising, gain=1.0):
    """Filtered noise whose brightness moves from low to high (or back)."""
    random.seed(7)
    samples = []
    a = b = 0.0
    count = int(seconds * RATE)
    for i in range(count):
        position = i / count
        cutoff = low + (high - low) * (position if rising else 1 - position)
        coefficient = 1 - math.exp(-2 * math.pi * cutoff / RATE)
        a += coefficient * (random.uniform(-1, 1) - a)
        b += coefficient * (a - b)
        envelope = math.sin(math.pi * position) ** 2
        samples.append(gain * envelope * b)
    return samples


def thud():
    samples = []
    for i in range(int(0.12 * RATE)):
        t = i / RATE
        frequency = 90 + 110 * math.exp(-40 * t)
        envelope = math.exp(-35 * t) * min(1.0, t / 0.002)
        samples.append(envelope * math.sin(2 * math.pi * frequency * t))
    click = noise(0.012, 2500, 2500, True, 0.8)
    return mix(samples, click)


def save(name, samples, peak=0.8):
    biggest = max(abs(value) for value in samples) or 1.0
    scale = peak / biggest
    fade = int(0.004 * RATE)
    frames = bytearray()
    for i, value in enumerate(samples):
        edge = min(1.0, (len(samples) - i) / fade)
        frames += struct.pack("<h", int(max(-1.0, min(1.0, value * scale * edge)) * 32767))
    os.makedirs(OUT, exist_ok=True)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes(bytes(frames))


def main():
    save("hit", thud(), 0.7)
    save("miss", noise(0.2, 300, 1200, False), 0.35)
    save("takeout", noise(0.35, 400, 3000, True), 0.45)
    save("bust", mix(tone(330, 0.16, 6), tone(247, 0.3, 5), 0.15), 0.6)

    checkout = []
    for index, frequency in enumerate((523.25, 659.25, 783.99, 1046.5)):
        mix(checkout, bell(frequency, 0.7), 0.09 * index)
    save("checkout", checkout, 0.75)

    maximum = []
    for index, frequency in enumerate((392.0, 523.25, 659.25, 783.99, 1046.5, 1318.5)):
        mix(maximum, bell(frequency, 0.6), 0.07 * index)
    for frequency in (523.25, 659.25, 783.99, 1046.5):
        mix(maximum, bell(frequency, 1.0, 2.5), 0.5, 0.6)
    save("maximum", maximum, 0.8)

    win = []
    for index, frequency in enumerate((392.0, 523.25, 659.25)):
        mix(win, bell(frequency, 0.35, 6), 0.16 * index)
    for frequency in (392.0, 523.25, 659.25, 783.99):
        mix(win, bell(frequency, 1.3, 2.0), 0.5, 0.7)
    save("win", win, 0.8)


if __name__ == "__main__":
    main()
