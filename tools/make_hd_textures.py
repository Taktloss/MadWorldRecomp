#!/usr/bin/env python3
"""Vergrößert ausgegebene Spieltexturen (texture_dumps) und zieht dabei harte Kanten nach.

MadWorlds Texturen sind fast alle Strichzeichnungen in Schwarz und Weiß. Darum genügt es, weich zu vergrößern und
den Übergang an harten Kanten schmal zu machen; weiche Verläufe (Lichtscheine, Schatten) bleiben unverändert.
Die Ausgabe enthält Spielmaterial und gehört nie ins Repo.

make_hd_textures.py texture_dumps texture_replacements [Faktor=4] [größte Seite=2048; Bögen mit Schrift und Anzeigen das Doppelte]
"""
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

VIDEO = {(320, 184), (640, 368), (320, 192), (640, 384)}  # Bilder der Videos, jedes nur einmal zu sehen


def read_dds(path):
    data = open(path, "rb").read()
    height, width = struct.unpack_from("<2I", data, 12)
    if data[:4] != b"DDS " or len(data) != 128 + width * height * 4:
        raise ValueError(f"{path}: keine RGBA8-Ausgabe von Aurora")
    return np.frombuffer(data, np.uint8, offset=128).reshape(height, width, 4)


def write_dds(path, levels):
    height, width = levels[0].shape[:2]
    header = struct.pack("<7I44x", 124, 0x2100F, height, width, width * 4, 0, len(levels))
    header += struct.pack("<8I", 32, 0x41, 0, 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000)
    header += struct.pack("<5I", 0x401008, 0, 0, 0, 0)
    with open(path, "wb") as out:
        out.write(b"DDS " + header)
        for level in levels:
            out.write(level.tobytes())


def tiles(image, axis):
    """Passt der eine Rand an den anderen? Dann wird die Textur wohl gekachelt."""
    first, second = image.take(0, axis).astype(int), image.take(-1, axis).astype(int)
    inner = image.take(1, axis).astype(int)
    return np.abs(first - second).mean() <= np.abs(first - inner).mean() * 1.5 + 4


def resize(channel, size, method):
    return np.asarray(Image.fromarray(channel.astype(np.float32), "F").resize(size, method))


def neighbourhood(channel, pick):
    result = channel
    for axis in (0, 1):
        result = pick.reduce([np.roll(result, s, axis) for s in (-1, 0, 1)])
    return result


def blur(channel, sigma):
    reach = int(np.ceil(sigma * 2))
    weights = np.exp(-0.5 * (np.arange(-reach, reach + 1) / sigma) ** 2)
    for axis in (0, 1):
        channel = sum(np.roll(channel, s, axis) * w for s, w in zip(range(-reach, reach + 1), weights / weights.sum())).astype(np.float32)
    return channel


def enlarge(image, factor):
    """image: uint8 (Höhe, Breite, 4)"""
    pad = 4
    padded = image
    for axis in (0, 1):
        widths = [(0, 0)] * 3
        widths[axis] = (pad, pad)
        padded = np.pad(padded, widths, mode="wrap" if tiles(image, axis) else "edge")
    size = (padded.shape[1] * factor, padded.shape[0] * factor)
    result = np.empty((size[1], size[0], 4), np.float32)
    for c in range(4):
        source = padded[:, :, c].astype(np.float32)
        smooth = resize(source, size, Image.Resampling.BICUBIC)
        # Etwas weicher vor dem Nachziehen, sonst bleiben an Schrägen die Stufen der kleinen Textur stehen.
        rounded = blur(smooth, factor * 0.45)
        low = resize(neighbourhood(source, np.minimum), size, Image.Resampling.BILINEAR)
        high = resize(neighbourhood(source, np.maximum), size, Image.Resampling.BILINEAR)
        span = high - low
        t = np.clip((rounded - low) / np.maximum(span, 1), 0, 1)
        steep = np.clip((t - 0.5) * factor * 0.75 + 0.5, 0, 1)
        steep = steep * steep * (3 - 2 * steep)
        # Nur harte Kanten: unter 80 Stufen Unterschied zwischen Nachbarn nichts tun, ab 160 ganz.
        hard = np.clip((span - 80) / 80, 0, 1)
        result[:, :, c] = smooth * (1 - hard) + (low + steep * span) * hard
    cut = pad * factor
    return np.clip(result[cut:-cut, cut:-cut] + 0.5, 0, 255).astype(np.uint8)


def mip_chain(image):
    levels = [image]
    while max(levels[-1].shape[:2]) > 1:
        height, width = levels[-1].shape[:2]
        size = (max(width // 2, 1), max(height // 2, 1))
        levels.append(np.stack([np.clip(resize(levels[-1][:, :, c], size, Image.Resampling.BOX) + 0.5, 0, 255) for c in range(4)], 2)
                      .astype(np.uint8))
    return levels


def is_sheet(image):
    """Bogen mit Schrift und Anzeigen: groß und viel Durchsichtiges zwischen vielen kleinen Bildern. Das Spiel selbst erkennt sie daran, wie sie gezeichnet werden."""
    return min(image.shape[:2]) >= 512 and (image[:, :, 3] < 20).mean() > 0.25


def convert(job):
    source, target, factor, limit = job
    image = read_dds(source)
    height, width = image.shape[:2]
    if is_sheet(image):
        limit *= 2
    while factor > 1 and max(width, height) * factor > limit:
        factor //= 2
    if factor < 2 or (width, height) in VIDEO:
        return 0
    write_dds(target, mip_chain(enlarge(image, factor)))
    return os.path.getsize(target)


def main():
    source, target = sys.argv[1:3]
    factor = int(sys.argv[3]) if len(sys.argv) > 3 else 4
    limit = int(sys.argv[4]) if len(sys.argv) > 4 else 2048
    os.makedirs(target, exist_ok=True)
    jobs = [(os.path.join(source, n), os.path.join(target, n), factor, limit) for n in sorted(os.listdir(source)) if n.endswith(".dds")]
    with ProcessPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
        sizes = [s for s in pool.map(convert, jobs) if s]
    print(f"{len(sizes)} von {len(jobs)} Texturen vergrößert, {sum(sizes) / 1e6:.0f} MB")


if __name__ == "__main__":
    main()
