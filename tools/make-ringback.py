#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Makes qml/sounds/ringback.wav, the tone heard while a call we started
# waits for someone to answer: 425 Hz for 1 s, then 4 s quiet (the
# European ring-back tone), made from nothing but a sine wave.
import math, struct, wave, os

RATE = 8000
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'qml', 'sounds', 'ringback.wav')
frames = bytearray()
for i in range(RATE * 5):
    t = i / RATE
    if t < 1.0:
        fade = min(1.0, t / 0.02, (1.0 - t) / 0.02)  # no clicks
        v = 0.35 * fade * math.sin(2 * math.pi * 425 * t)
    else:
        v = 0.0
    frames += struct.pack('<h', int(v * 32767))
with wave.open(out, 'wb') as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(bytes(frames))
print(out)
