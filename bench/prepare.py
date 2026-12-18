"""Prepare two local 5568 x 3712 photographs as planar Y + interleaved CbCr."""
from argparse import ArgumentParser
from pathlib import Path
import zlib

import numpy as np
from PIL import Image


def encode(path):
    with Image.open(path) as image:
        if image.size != (5568, 3712):
            raise ValueError(f"{path.name}: expected 5568 x 3712; no scaling or auto rotation")
        image.draft("YCbCr", image.size)
        pixels = np.asarray(image.convert("YCbCr"))
    left = pixels[:, ::2, 1:].astype("uint16")
    right = pixels[:, 1::2, 1:]
    c = ((left + right + 1) // 2).astype("uint8")
    return pixels[:, :, 0].tobytes() + c.tobytes()


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("photos", nargs=2, type=Path)
    parser.add_argument("directory", type=Path, help="new local folder")
    args = parser.parse_args()
    pair = [encode(p) for p in args.photos]
    if pair[0] == pair[1]:
        parser.error("Choose different scenes")
    args.directory.mkdir(exist_ok=False)
    for i, data in enumerate(pair):
        path = args.directory / f"F6S{i}.BIN"
        path.write_bytes(data)
        print(path.name, len(data), f"CRC32={zlib.crc32(data):08X}")


if __name__ == "__main__":
    main()
