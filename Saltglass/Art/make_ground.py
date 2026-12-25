#!/usr/bin/env python3
"""Writes Ground.png, the close-up patterns of the ground. It tiles.

Red  sand ripples and stones     Green  plants     Blue  cracked rock     Alpha  crust of snow or salt

The picture is worked out by the game's own code (Source/Saltglass/Core/SgGround.cpp), which the browser
version calls while it starts. Usage: python3 make_ground.py (needs clang++ or g++; CXX overrides)
"""
import os
import shutil
import struct
import subprocess
import tempfile
import zlib

SIZE = 512
HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.join(HERE, '..', 'Source', 'Saltglass', 'Core')
MAIN = '#include <cstdio>\n#include "SgGround.h"\nint main() { const auto p = sg::groundTexture(%d); return std::fwrite(p.data(), 1, p.size(), stdout) == p.size() ? 0 : 1; }\n' % SIZE


def pixels():
    compiler = os.environ.get('CXX') or shutil.which('clang++') or shutil.which('g++')
    if not compiler:
        raise SystemExit('no C++ compiler found')
    with tempfile.TemporaryDirectory() as work:
        source, program = os.path.join(work, 'main.cpp'), os.path.join(work, 'ground')
        with open(source, 'w') as f:
            f.write(MAIN)
        subprocess.run([compiler, '-std=c++17', '-O2', '-I', CORE, source, os.path.join(CORE, 'SgGround.cpp'), '-o', program], check=True)
        return subprocess.run([program], check=True, stdout=subprocess.PIPE).stdout


def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))


def main():
    data, row = pixels(), SIZE * 4
    rows = b''.join(b'\0' + data[y * row:(y + 1) * row] for y in range(SIZE))
    with open(os.path.join(HERE, 'Ground.png'), 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', SIZE, SIZE, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


if __name__ == '__main__':
    main()
