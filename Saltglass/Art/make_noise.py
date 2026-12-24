#!/usr/bin/env python3
"""Writes Noise.png, the one texture of SALTGLASS. It tiles, and every material pattern is made from it.

Red    smooth noise in five octaves      Green  the same, larger, in four octaves
Blue   borders between random cells (dark lines on salt)

Tools/WebPreview/preview.js makes the same picture in the browser. Usage: python3 make_noise.py
"""
import math
import os
import struct
import zlib

SIZE = 256


def mix32(a, b):
    return (a * b) & 0xFFFFFFFF


def random(x, y, seed):
    h = (mix32(x, 374761393) + mix32(y, 668265263) + mix32(seed, 1442695041)) & 0xFFFFFFFF
    h = mix32(h ^ (h >> 13), 1274126177)
    return (h ^ (h >> 16)) / 4294967296.0


def octave(cells, seed):
    """One layer of smooth value noise as a flat list."""
    grid = [[random(i, j, seed) for i in range(cells)] for j in range(cells)]
    steps = []
    for k in range(SIZE):
        at = k * cells / SIZE
        i = int(at)
        f = at - i
        steps.append((i, (i + 1) % cells, f * f * (3.0 - 2.0 * f)))
    out = []
    for j, j2, v in steps:
        top, bottom = grid[j], grid[j2]
        for i, i2, u in steps:
            out.append((top[i] * (1.0 - u) + top[i2] * u) * (1.0 - v) + (bottom[i] * (1.0 - u) + bottom[i2] * u) * v)
    return out


def layered(first_cells, octaves, first_seed, gain):
    total, weight = [0.0] * (SIZE * SIZE), 0.5
    for o in range(octaves):
        layer = octave(first_cells << o, o + first_seed)
        total = [t + weight * gain * v for t, v in zip(total, layer)]
        weight *= 0.5
    return total


def borders():
    points = [(random(i, 1, 9) * SIZE, random(i, 2, 9) * SIZE) for i in range(90)]
    out = []
    for y in range(SIZE):
        for x in range(SIZE):
            nearest = second = 1.0e9
            for px, py in points:
                dx, dy = abs(px - x), abs(py - y)
                dx, dy = min(dx, SIZE - dx), min(dy, SIZE - dy)
                d = dx * dx + dy * dy
                if d < nearest:
                    nearest, second = d, nearest
                elif d < second:
                    second = d
            out.append(127 + min(127.0, (math.sqrt(second) - math.sqrt(nearest)) * 11.0))
    return out


def stretch(v):
    return max(0.0, min(255.0, ((v - 0.5) * 1.9 + 0.5) * 255.0))


def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))


def main():
    red = [int(stretch(v / 0.97)) for v in layered(8, 5, 0, 1.0)]
    green = [int(stretch(v / 0.966)) for v in layered(4, 4, 20, 1.03)]
    blue = [int(v) for v in borders()]
    rows = bytearray()
    for y in range(SIZE):
        rows.append(0)  # no filter
        for k in range(y * SIZE, (y + 1) * SIZE):
            rows += bytes((red[k], green[k], blue[k]))
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Noise.png')
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', SIZE, SIZE, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes(rows), 9)) + chunk(b'IEND', b''))
    print(path, os.path.getsize(path), 'bytes')


if __name__ == '__main__':
    main()
