#!/usr/bin/env python3
"""Ресурсы витрины examples/showcase, которые проще нарисовать кодом, чем
хранить чужие: лист кадров пламени (PNG 4x4 кадра), сетка пруда (glTF
64x64 клетки), по которой шейдер воды гонит волны, и бесшовные текстуры
слоёв ландшафта (трава, камень, грунт, снег: цвет, нормали и маска -
затенение, шероховатость, высота). Без сторонних библиотек.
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


LAYER_SIZE = 512


def tiled_noise(seed, period):
    # Шум значений с периодом period клеток: края картинки сходятся.
    random.seed(seed)
    table = [random.random() for _ in range(period * period)]

    def noise(x, y):
        x0, y0 = math.floor(x), math.floor(y)
        fx, fy = x - x0, y - y0
        sx, sy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        x0, y0 = x0 % period, y0 % period
        x1, y1 = (x0 + 1) % period, (y0 + 1) % period
        top = table[y0 * period + x0] * (1 - sx) + table[y0 * period + x1] * sx
        bottom = table[y1 * period + x0] * (1 - sx) + table[y1 * period + x1] * sx
        return top * (1 - sy) + bottom * sy

    return noise


def fbm_map(seed, base, octaves, ridged=False, gain=0.5):
    # Сумма октав бесшовного шума на LAYER_SIZE x LAYER_SIZE, 0..1; ridged -
    # гребни (1 - |2n - 1|): трещины и жилы камня.
    layers = [tiled_noise(seed + i, base << i) for i in range(octaves)]
    total = sum(gain ** i for i in range(octaves))
    values = []
    for y in range(LAYER_SIZE):
        v = y / LAYER_SIZE
        for x in range(LAYER_SIZE):
            u = x / LAYER_SIZE
            value = 0.0
            for i, noise in enumerate(layers):
                n = noise(u * (base << i), v * (base << i))
                value += (1 - abs(2 * n - 1) if ridged else n) * gain ** i
            values.append(value / total)
    return values


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def srgb(channel):
    return int(max(0.0, min(1.0, channel)) ** (1 / 2.2) * 255 + 0.5)


def terrain_layer(root, name, height, albedo, roughness, bump):
    # Цвет по высоте и шуму (albedo(i) -> линейный RGB), нормали из высоты
    # с силой bump, маска: затенение во впадинах, шероховатость, высота.
    size = LAYER_SIZE
    color, normal, mask = bytearray(size * size * 4), bytearray(size * size * 4), bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            i = y * size + x
            h = height[i]
            left, right = height[y * size + (x - 1) % size], height[y * size + (x + 1) % size]
            up, down = height[((y - 1) % size) * size + x], height[((y + 1) % size) * size + x]
            nx, nz = (left - right) * bump, (up - down) * bump
            length = math.sqrt(nx * nx + nz * nz + 1)
            r, g, b = albedo(i)
            occlusion = 0.55 + 0.45 * min(1.0, h * 1.6)
            at = i * 4
            color[at:at + 4] = bytes((srgb(r), srgb(g), srgb(b), 255))
            normal[at:at + 4] = bytes((int((nx / length * 0.5 + 0.5) * 255), int((nz / length * 0.5 + 0.5) * 255), int((1 / length * 0.5 + 0.5) * 255), 255))
            mask[at:at + 4] = bytes((int(occlusion * 255), int(roughness(i) * 255), int(h * 255), 255))
    folder = root / "textures"
    write_png(folder / f"{name} Albedo.png", size, size, bytes(color))
    write_png(folder / f"{name} Normal.png", size, size, bytes(normal))
    write_png(folder / f"{name} Mask.png", size, size, bytes(mask))


def terrain_layers(root):
    # Трава: пятна темнее и светлее, сухие жёлтые стебли поверх.
    patches = fbm_map(11, 4, 4)
    blades = fbm_map(12, 64, 2)
    grass_height = [0.5 * p + 0.5 * b for p, b in zip(patches, blades)]
    terrain_layer(
        root,
        "Grass",
        grass_height,
        lambda i: mix(mix((0.05, 0.11, 0.025), (0.11, 0.19, 0.04), patches[i]), (0.25, 0.22, 0.08), max(0.0, blades[i] - 0.62) * 2.2),
        lambda i: 0.85 + 0.1 * blades[i],
        6.0,
    )
    # Камень: серые слои с тёмными трещинами по гребням шума.
    body = fbm_map(21, 4, 5)
    cracks = fbm_map(22, 8, 4, ridged=True)
    grain = fbm_map(23, 128, 1)
    rock_height = [0.55 * b + 0.35 * (1 - c) + 0.1 * g for b, c, g in zip(body, cracks, grain)]
    terrain_layer(
        root,
        "Rock",
        rock_height,
        lambda i: mix(
            mix((0.08, 0.075, 0.07), (0.4, 0.37, 0.33), min(1.0, max(0.0, body[i] * 1.8 - 0.4)) * (0.8 + 0.4 * grain[i])),
            (0.03, 0.03, 0.03),
            max(0.0, cracks[i] - 0.78) * 4,
        ),
        lambda i: 0.65 + 0.25 * cracks[i],
        10.0,
    )
    # Грунт дорог: бурый, с камешками - светлыми бугорками мелкого шума.
    soil = fbm_map(31, 8, 4)
    pebbles = fbm_map(32, 32, 2)
    dirt_height = [0.6 * s + 0.4 * max(0.0, p - 0.55) * 2.2 for s, p in zip(soil, pebbles)]
    terrain_layer(
        root,
        "Dirt",
        dirt_height,
        lambda i: mix(mix((0.1, 0.07, 0.045), (0.2, 0.15, 0.1), soil[i]), (0.3, 0.28, 0.25), max(0.0, pebbles[i] - 0.6) * 2.5),
        lambda i: 0.9 + 0.08 * soil[i],
        8.0,
    )
    # Снег: белый, во впадинах чуть голубее, плотный и глаже остальных.
    drifts = fbm_map(41, 4, 4)
    terrain_layer(
        root,
        "Snow",
        drifts,
        lambda i: mix((0.6, 0.66, 0.75), (0.85, 0.87, 0.9), drifts[i]),
        lambda i: 0.45 + 0.2 * drifts[i],
        3.0,
    )


def main():
    root = Path(sys.argv[1] if len(sys.argv) > 1 else "examples/showcase")
    (root / "textures").mkdir(parents=True, exist_ok=True)
    (root / "models").mkdir(parents=True, exist_ok=True)
    flames(root / "textures" / "Flames.png")
    pond(root / "models" / "Pond.gltf")
    terrain_layers(root)


if __name__ == "__main__":
    main()
