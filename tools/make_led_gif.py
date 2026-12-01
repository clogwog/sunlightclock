#!/usr/bin/env python3
"""Turn 32x32 sunlightclock frames into the round-LED day-cycle GIF."""

import math
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
PREVIEW = ROOT / "sunlightclock_preview"


def led_preview(src, pitch=8):
    led_r = pitch * 0.42
    pw, ph = src.size
    margin = int(pitch * 0.7)
    out_w = pw * pitch + margin * 2
    out_h = ph * pitch + margin * 2
    pad = int(pitch * 1.2)
    buf = Image.new("RGB", (out_w + pad * 2, out_h + pad * 2), (0, 0, 0))
    draw = ImageDraw.Draw(buf)
    pixels = src.load()
    for y in range(ph):
        for x in range(pw):
            r, g, b = pixels[x, y]
            luma = 0.299 * r + 0.587 * g + 0.114 * b
            cx = pad + margin + x * pitch + pitch / 2
            cy = pad + margin + y * pitch + pitch / 2
            well = (6, 6, 8)
            draw.ellipse([cx - led_r, cy - led_r, cx + led_r, cy + led_r], fill=well)
            if luma < 3:
                continue
            rr = led_r * 0.92
            draw.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=(r, g, b))
            hr = max(1.1, led_r * 0.32)
            hx = cx - led_r * 0.28
            hy = cy - led_r * 0.32
            hi = (min(255, r + 90), min(255, g + 90), min(255, b + 90))
            draw.ellipse([hx - hr, hy - hr, hx + hr, hy + hr], fill=hi)
    bloom = buf.filter(ImageFilter.GaussianBlur(radius=max(1.2, pitch * 0.22)))
    bp = bloom.load()
    dp = buf.load()
    bw, bh = buf.size
    for y in range(bh):
        for x in range(bw):
            a = bp[x, y]
            b = dp[x, y]
            k = 0.45
            dp[x, y] = (
                min(255, int(b[0] + a[0] * k * (1 - b[0] / 255))),
                min(255, int(b[1] + a[1] * k * (1 - b[1] / 255))),
                min(255, int(b[2] + a[2] * k * (1 - b[2] / 255))),
            )
    return buf.crop((pad, pad, pad + out_w, pad + out_h))


def main():
    date = "2026-11-24"
    raw_dir = Path("/tmp/sunclock-day")
    raw_dir.mkdir(parents=True, exist_ok=True)
    subprocess.check_call(
        [
            str(PREVIEW),
            "--gif",
            date,
            "--outdir",
            str(raw_dir),
            "--step-min",
            "6",
            "--frame-ms",
            "70",
            "--hold",
            "22:40",
            "--hold-sec",
            "4",
            "--hold-fps",
            "12",
            "--scale",
            "1",
        ]
    )
    timing = (raw_dir / "timing.txt").read_text().strip().splitlines()
    names = []
    durations = []
    for line in timing:
        name, ms = line.split()
        names.append(name)
        durations.append(int(ms))
    pitch = 6
    led_rgb = []
    for name in names:
        src = Image.open(raw_dir / name).convert("RGB")
        led_rgb.append(led_preview(src, pitch=pitch))
    # One palette for the whole clip so the file stays small and colours don't shimmer.
    sample = Image.new("RGB", (led_rgb[0].width, led_rgb[0].height * 8))
    for i, idx in enumerate(range(0, len(led_rgb), max(1, len(led_rgb) // 8))):
        sample.paste(led_rgb[idx], (0, i * led_rgb[0].height))
    palette = sample.quantize(colors=48, method=Image.Quantize.MEDIANCUT)
    led_frames = [im.quantize(palette=palette, dither=Image.Dither.NONE) for im in led_rgb]
    out = ROOT / "docs" / "day-cycle.gif"
    out.parent.mkdir(parents=True, exist_ok=True)
    led_frames[0].save(
        out,
        save_all=True,
        append_images=led_frames[1:],
        duration=durations,
        loop=0,
        optimize=True,
        disposal=2,
    )
    print(
        f"wrote {out} {out.stat().st_size / 1024:.0f} KB "
        f"{led_frames[0].size} frames {len(led_frames)}"
    )


if __name__ == "__main__":
    main()
