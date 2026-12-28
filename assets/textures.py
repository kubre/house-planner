import hashlib
import io
import json
import struct
import subprocess
import sys
import zipfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

SIZE = 512
SKY = (3072, 448)
MATERIALS = [
    ("oak_veneer_01", 2),
    ("Marble021", 1),
    ("rough_linen", 1),
    ("Carpet016", 1),
    ("painted_plaster_wall", 1),
    ("Marble026", 1),
    ("Grass001", 1),
]
SKIES = [("kloofendal_48d_partly_cloudy_puresky", 0.52, (-0.2, 0.06, 0.05), (1, 1, 1)), ("kloppenheim_06_puresky", 0.62, (0.14, -0.04, 0.06), (1.2, 0.99, 0.84))]
LUMINANCE = np.array([0.2126, 0.7152, 0.0722], np.float32)


def fetch(url, path):
    if not path.exists():
        subprocess.run(["curl", "-sfL", "-A", "asset-pack-script", url, "-o", path], check=True)
    return path


def haven(folder, name):
    return json.loads(fetch(f"https://api.polyhaven.com/files/{name}", folder / f"{name}.json").read_text())


def maps(folder, name):
    if name[0].isupper():
        archive = zipfile.ZipFile(fetch(f"https://ambientcg.com/get?file={name}_2K-JPG.zip", folder / f"{name}.zip"))
        return [Image.open(io.BytesIO(archive.read(f"{name}_2K-JPG_{kind}.jpg"))) for kind in ("Color", "NormalGL", "Roughness")]
    files = haven(folder, name)
    return [Image.open(fetch(files[kind]["2k"]["png"]["url"], folder / f"{name}-{kind}.png")) for kind in ("Diffuse", "nor_gl", "Rough")]


def linear(image):
    a = np.asarray(image.convert("RGB"), np.float32) / 255
    return np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)


def grey(image):
    a = np.asarray(image, np.float32)
    return (a if a.ndim == 2 else a[..., 0]) / (65535 if a.max() > 255 else 255)


def narrowed(a, part):
    if part == 1:
        return a
    width, blend = a.shape[1] // part, a.shape[1] // 16
    share = np.linspace(0, 1, blend, dtype=np.float32)[None, :, None]
    kept = a[:, :width].copy()
    kept[:, :blend] = kept[:, :blend] * share + a[:, width:width + blend] * (1 - share)
    return kept


def resized(a, width, height):
    return np.dstack([Image.fromarray(a[..., k]).resize((width, height), Image.Resampling.BOX) for k in range(a.shape[2])])


def halved(a):
    height, width = max(a.shape[0] // 2, 1), max(a.shape[1] // 2, 1)
    a = a[:height * 2, :width * 2]
    return a.reshape(height, a.shape[0] // height, width, a.shape[1] // width, -1).mean((1, 3))


def levels(a):
    out = [a]
    while max(out[-1].shape[:2]) > 1:
        out.append(halved(out[-1]))
    return out


def scan(folder, name, part):
    colour, normal, rough = maps(folder, name)
    tone = linear(colour) @ LUMINANCE
    lean = np.asarray(normal.convert("RGB"), np.float32)[..., :2] * [1 / 127.5, -1 / 127.5] + [-1, 1]
    a = resized(narrowed(np.dstack([lean, tone, grey(rough)]).astype(np.float32), part), SIZE, SIZE)
    mean = a.mean((0, 1))
    a = (a - mean) / np.array([1, 1, mean[2], mean[3]], np.float32)
    reach = np.percentile(np.abs(a), 99.8, (0, 1))
    reach[:2] = reach[:2].max()
    print(name, "lean %.3f tone %.3f rough %.3f of %.3f" % (reach[0], reach[2], reach[3], mean[3]))
    return [np.round(np.clip(level, -1, 1) * 127).astype(np.int8).tobytes() for level in levels(a / np.maximum(reach, 1e-6))]


def radiance(path):
    data = path.read_bytes()
    start = data.index(b"\n\n") + 2
    end = data.index(b"\n", start)
    height, width = int(data[start:end].split()[1]), int(data[start:end].split()[3])
    a, at = np.zeros((height, width, 4), np.uint8), end + 1
    for row in range(height):
        at += 4
        for channel in range(4):
            x = 0
            while x < width:
                count = data[at]
                if count > 128:
                    a[row, x:x + count - 128, channel] = data[at + 1]
                    x, at = x + count - 128, at + 2
                else:
                    a[row, x:x + count, channel] = np.frombuffer(data, np.uint8, count, at + 1)
                    x, at = x + count, at + 1 + count
    return a[..., :3] * np.exp2(a[..., 3:].astype(np.float32) - 136)


def shared_exponent(a):
    top = np.maximum(a.max(-1), 2.0 ** -16)
    power = np.maximum(np.floor(np.log2(top)).astype(np.int32) + 1, -15)
    power += np.round(top * np.exp2(9.0 - power)) == 512
    parts = np.round(a * np.exp2(9.0 - power)[..., None]).astype(np.uint32)
    return parts[..., 0] | parts[..., 1] << 9 | parts[..., 2] << 18 | (power + 15).astype(np.uint32) << 27


def sky(folder, name, level, shift, tint):
    a = radiance(fetch(haven(folder, name)["hdri"]["4k"]["hdr"]["url"], folder / f"{name}.hdr"))
    height, width = a.shape[0] // 2, a.shape[1]
    a = a[:height]
    bright = a @ LUMINANCE
    sun = np.unravel_index(bright.argmax(), bright.shape)[1]
    a = a * (level / np.median(bright[height // 3:]))
    blue = np.maximum(a[..., 2] - a[..., 0], 0)[..., None]
    a = np.maximum(a + blue * np.array(shift, np.float32), 0) * np.array(tint, np.float32)
    bright = a @ LUMINANCE
    a = a / np.sqrt(1 + (bright / 5) ** 2)[..., None]
    out = np.zeros((SKY[1], SKY[0], 3), np.float32)
    for j in range(4):
        part = (np.arange(SKY[1]) + (j + 0.5) / 4) / SKY[1]
        rise = np.arcsin(part / (2 - part))
        y = np.clip((1 - rise / (np.pi / 2)) * height - 0.5, 0, height - 1.001)
        for i in range(4):
            x = (np.arange(SKY[0]) + (i + 0.5) / 4) / SKY[0] * width + sun
            left, top = np.floor(x).astype(int), np.floor(y).astype(int)
            p, q = (x - left)[None, :, None], (y - top)[:, None, None]
            corner = [a[top + v][:, (left + u) % width] for v in (0, 1) for u in (0, 1)]
            out += (corner[0] * (1 - p) + corner[1] * p) * (1 - q) + (corner[2] * (1 - p) + corner[3] * p) * q
    chain = levels(out / 16)
    print(name, "mean", chain[5].reshape(-1, 3).mean(0))
    return [shared_exponent(level).astype("<u4").tobytes() for level in chain]


def main(folder, target):
    folder.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor() as pool:
        scans = [pool.submit(scan, folder, *material) for material in MATERIALS]
        skies = [pool.submit(sky, folder, *each) for each in SKIES]
        scans, skies = [each.result() for each in scans], [each.result() for each in skies]
    header, body, start = struct.pack("<4sI", b"HPT1", 2), b"", 8 + 2 * 24
    for form, (width, height), layers in ((0, (SIZE, SIZE), scans), (1, SKY, skies)):
        data = b"".join(b"".join(layer) for layer in zip(*layers))
        header += struct.pack("<6I", form, width, height, len(layers), len(layers[0]), start + len(body))
        body += data
    target.write_bytes(header + body)
    print(target, len(header + body), hashlib.sha256(header + body).hexdigest())


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
