#!/usr/bin/env python3
"""Ресурсы витрины examples/showcase, которые проще нарисовать кодом, чем
хранить чужие: лист кадров пламени (PNG 4x4 кадра) и сетка пруда (glTF
64x64 клетки), по которой шейдер воды гонит волны. Без сторонних библиотек.
Запуск: python3 tools/showcase_assets.py [папка витрины].
"""

import base64
import json
import math
import random
import struct
import sys
import zlib
from pathlib import Path

FRAME = 128
GRID = 4
SIZE = FRAME * GRID
GRID_CELLS = 64
POND_SIZE = 12.0


def write_png(path, width, height, rgba):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    rows = b"".join(b"\x00" + rgba[y * width * 4:(y + 1) * width * 4] for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def value_noise(seed):
    random.seed(seed)
    table = [random.random() for _ in range(256)]

    def lattice(x, y):
        return table[(x * 57 + y * 131) & 255]

    def noise(x, y):
        x0, y0 = math.floor(x), math.floor(y)
        fx, fy = x - x0, y - y0
        sx, sy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        top = lattice(x0, y0) * (1 - sx) + lattice(x0 + 1, y0) * sx
        bottom = lattice(x0, y0 + 1) * (1 - sx) + lattice(x0 + 1, y0 + 1) * sx
        return top * (1 - sy) + bottom * sy

    return noise


def flames(path):
    # Белый язык пламени с мягким краем, рваным шумом, который поднимается
    # от кадра к кадру: цвет даёт градиент эффекта, картинка - форму.
    noise = value_noise(7)
    pixels = bytearray(SIZE * SIZE * 4)
    for frame in range(GRID * GRID):
        ox, oy = (frame % GRID) * FRAME, (frame // GRID) * FRAME
        phase = frame / (GRID * GRID)
        for y in range(FRAME):
            for x in range(FRAME):
                u = (x + 0.5) / FRAME * 2 - 1
                v = 1 - (y + 0.5) / FRAME
                turbulence = 0.0
                amplitude, scale = 0.5, 2.5
                for _ in range(4):
                    turbulence += amplitude * noise(u * scale + 13, (v - phase * 3) * scale + frame * 1.7)
                    amplitude *= 0.5
                    scale *= 2
                # Язык шире внизу и сужается к рваному кончику; изгиб растёт с высотой.
                width = 0.5 * (1 - v) ** 0.55 * (0.75 + 0.5 * turbulence)
                bend = (turbulence - 0.5) * 1.1 * v + 0.12 * math.sin(v * 6 + frame * 0.9) * v
                edge = abs(u + bend) / max(width, 1e-3)
                base = min(1.0, v / 0.15)
                tip = max(0.0, 1 - v * (1.05 + 0.4 * (1 - turbulence)))
                body = max(0.0, 1 - edge * edge) * tip * base * base
                alpha = min(1.0, body * (0.7 + turbulence) * 1.5)
                alpha = alpha * alpha * (3 - 2 * alpha)
                at = ((oy + y) * SIZE + ox + x) * 4
                pixels[at:at + 4] = bytes((255, 255, 255, int(alpha * 255)))
    write_png(path, SIZE, SIZE, bytes(pixels))


def pond(path):
    # Плоскость POND_SIZE x POND_SIZE м в XZ, GRID_CELLS клеток на сторону,
    # нормали вверх, UV от 0 до 1; треугольники против часовой сверху.
    side = GRID_CELLS + 1
    positions, normals, uvs, indices = [], [], [], []
    for row in range(side):
        for column in range(side):
            u, v = column / GRID_CELLS, row / GRID_CELLS
            positions += [(u - 0.5) * POND_SIZE, 0.0, (v - 0.5) * POND_SIZE]
            normals += [0.0, 1.0, 0.0]
            uvs += [u, v]
    for row in range(GRID_CELLS):
        for column in range(GRID_CELLS):
            a = row * side + column
            b, c, d = a + 1, a + side, a + side + 1
            indices += [a, c, b, b, c, d]
    blob = (
        struct.pack(f"<{len(positions)}f", *positions)
        + struct.pack(f"<{len(normals)}f", *normals)
        + struct.pack(f"<{len(uvs)}f", *uvs)
        + struct.pack(f"<{len(indices)}I", *indices)
    )
    count = side * side
    half = POND_SIZE / 2
    views = [(0, count * 12), (count * 12, count * 12), (count * 24, count * 8), (count * 32, len(indices) * 4)]
    gltf = {
        "asset": {"version": "2.0", "generator": "tools/showcase_assets.py"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "Pond", "mesh": 0}],
        "meshes": [{"name": "Pond", "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3}]}],
        "buffers": [{"byteLength": len(blob), "uri": "data:application/octet-stream;base64," + base64.b64encode(blob).decode()}],
        "bufferViews": [{"buffer": 0, "byteOffset": o, "byteLength": n} for o, n in views],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": count, "type": "VEC3", "min": [-half, 0, -half], "max": [half, 0, half]},
            {"bufferView": 1, "componentType": 5126, "count": count, "type": "VEC3"},
            {"bufferView": 2, "componentType": 5126, "count": count, "type": "VEC2"},
            {"bufferView": 3, "componentType": 5125, "count": len(indices), "type": "SCALAR"},
        ],
    }
    path.write_text(json.dumps(gltf))


def main():
    root = Path(sys.argv[1] if len(sys.argv) > 1 else "examples/showcase")
    (root / "textures").mkdir(parents=True, exist_ok=True)
    (root / "models").mkdir(parents=True, exist_ok=True)
    flames(root / "textures" / "Flames.png")
    pond(root / "models" / "Pond.gltf")


if __name__ == "__main__":
    main()
