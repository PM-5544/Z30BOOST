import pathlib
import struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SRC_DIR = pathlib.Path(r"E:\Z30")
OUT_ART = pathlib.Path(r"C:\Users\Lenovo\.gemini\antigravity\brain\30324a7b-ad5e-4c3a-a8f2-641913d373dd\jf42_optical_timestamps.png")
OUT_WS = pathlib.Path(r"D:\FILES\Z30\raw2jpeg-study\c20_vh89\jf42_optical_timestamps.png")

files = sorted(SRC_DIR.glob("JF_*.JPG"))
assert len(files) == 42, f"Expected 42 files, got {len(files)}"

c3b = (SRC_DIR / "C3B015.BIN").read_bytes()
base = 124 + 26 * 80 + 432
ticks = struct.unpack_from("<96I", c3b, base + 1880 + 32)
e0 = ticks[0]

# Tile layout: 6 cols x 7 rows = 42 frames
COLS, ROWS = 6, 7
TW, TH = 640, 380
PAD = 8
HDR_H = 70
CW = COLS * TW + (COLS + 1) * PAD
CH = HDR_H + ROWS * TH + (ROWS + 1) * PAD

sheet = Image.new("RGB", (CW, CH), (20, 22, 26))
draw = ImageDraw.Draw(sheet)

try:
    font_hdr = ImageFont.truetype(r"C:\Windows\Fonts\consolab.ttf", 28)
    font_lbl = ImageFont.truetype(r"C:\Windows\Fonts\consolab.ttf", 20)
except Exception:
    font_hdr = ImageFont.load_default()
    font_lbl = ImageFont.load_default()

span_ms = ((ticks[41] - e0) & 0xFFFFFFFF) / 48000.0
fps = 41 * 48_000_000.0 / ((ticks[41] - e0) & 0xFFFFFFFF)
draw.text(
    (PAD + 8, 18),
    f"Nikon Z30 C20 (vh89, batch=15)  |  42/42 Full-Size 5568x3712 JPEGs  |  TG Span: {span_ms:.3f} ms  |  {fps:.4f} fps",
    fill=(235, 240, 245),
    font=font_hdr,
)

for idx, fp in enumerate(files):
    im = Image.open(fp)
    w, h = im.size
    # Downsample slightly for fast white-card top edge detection
    small = np.asarray(im.resize((160, 107)), dtype=np.float32).mean(axis=2)
    row_mean = small[:, 20:110].mean(axis=1)
    # Find transition from dark header bar (< 95) into bright white clock panel (> 165)
    y_white_px = None
    for ry in range(5, len(row_mean) - 5):
        if row_mean[ry] > 165 and row_mean[ry - 2] < 130:
            y_white_px = int((ry / len(row_mean)) * h)
            break
    if y_white_px is None:
        # Fallback if dark bar scrolled off top (like JF_0000 where white starts near y=0)
        y_white_px = int(0.06 * h)

    # Crop tightly around ":XX.XXX" + "FRAME XXXXXX" (plus binary strip)
    x0 = int(0.00 * w)
    x1 = int(0.73 * w)
    y0 = max(0, y_white_px + int(0.11 * h))
    y1 = min(h, y0 + int(0.45 * h))
    # Keep within bounds if near bottom
    if y1 - y0 < int(0.40 * h):
        y0 = max(0, y1 - int(0.45 * h))

    crop = im.crop((x0, y0, x1, y1)).resize((TW, TH - 28), Image.Resampling.LANCZOS)

    c = idx % COLS
    r = idx // COLS
    px = PAD + c * (TW + PAD)
    py = HDR_H + PAD + r * (TH + PAD)

    # Label bar above image crop
    tg_ms = ((ticks[idx] - e0) & 0xFFFFFFFF) / 48000.0
    dt_ms = ((ticks[idx] - ticks[idx - 1]) & 0xFFFFFFFF) / 48000.0 if idx > 0 else 0.0
    draw.rectangle((px, py, px + TW, py + 28), fill=(36, 40, 48))
    label = f"#{idx:02d}  {fp.name}  TG:+{tg_ms:7.2f}ms" + (f" (dt:{dt_ms:.2f})" if idx > 0 else " (anchor)")
    draw.text((px + 8, py + 4), label, fill=(130, 225, 165) if idx % 2 == 0 else (150, 200, 255), font=font_lbl)
    sheet.paste(crop, (px, py + 28))

sheet.save(OUT_ART, optimize=True)
OUT_WS.parent.mkdir(parents=True, exist_ok=True)
sheet.save(OUT_WS, optimize=True)
print(f"Saved {OUT_ART} ({sheet.size[0]}x{sheet.size[1]}, {OUT_ART.stat().st_size/1e6:.2f} MB)")
print(f"Saved {OUT_WS}")
