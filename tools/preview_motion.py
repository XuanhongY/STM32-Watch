"""Render plots and GIFs from the host Motion test executable's C samples."""
import argparse
import csv
from pathlib import Path
import subprocess

from PIL import Image, ImageDraw, ImageFont

NAMES = ("Linear", "EaseOutCubic", "EaseInOutCubic", "EaseOutBack")
COLORS = ("#5ec8fa", "#54e0ac", "#f6be70", "#ef91bc")
BG, PANEL, GRID, TEXT, MUTED = "#111823", "#1a2534", "#354458", "#f3f5fa", "#a7b6ca"


def load_samples(executable):
    data = subprocess.check_output([str(executable.resolve()), "--samples"], text=True)
    return {(int(row["curve"]), int(row["ms"])): int(row["millipixels"])
            for row in csv.DictReader(data.splitlines())}


def label(draw, xy, value, size=20, color=TEXT, anchor=None):
    draw.text(xy, value, fill=color, font=ImageFont.load_default(size=size), anchor=anchor)


def render_curves(values, output, duration):
    image = Image.new("RGB", (1000, 580), BG)
    draw = ImageDraw.Draw(image)
    label(draw, (48, 30), "PixelSoft Motion", 34)
    label(draw, (48, 77), "44 px travel / 220 ms / 2 px maximum overshoot", 20, MUTED)
    x0, y0 = 100, 470
    x = lambda ms: x0 + 805 * ms / duration
    y = lambda px: y0 - 7 * px
    for px in (0, 11, 22, 33, 44, 46):
        draw.line((x0, y(px), x(duration), y(px)), fill=GRID)
        label(draw, (87, y(px) - 7), f"{px} px", 14, MUTED, "ra")
    for ms in range(0, duration + 1, 44):
        draw.line((x(ms), y(0), x(ms), y(46)), fill=GRID)
        label(draw, (x(ms), y0 + 12), f"{ms} ms", 15, MUTED, "ma")
    for curve, (name, color) in enumerate(zip(NAMES, COLORS)):
        draw.line([(x(ms), y(values[curve, ms] / 1000)) for ms in range(duration + 1)],
                  fill=color, width=4)
        left = 100 + 205 * curve
        draw.rounded_rectangle((left, 528, left + 25, 536), radius=4, fill=color)
        label(draw, (left + 34, 519), name, 18)
    image.save(output)


def render_frame(values, fps, ms):
    frame = Image.new("RGB", (780, 450), BG)
    draw = ImageDraw.Draw(frame)
    label(draw, (36, 25), "PixelSoft Motion", 30)
    label(draw, (36, 64), f"{fps} FPS samples   /   {ms:3} ms of 220 ms", 18, MUTED)
    left, scale = 252, 9
    for curve, (name, color) in enumerate(zip(NAMES, COLORS)):
        top = 105 + 77 * curve
        draw.rounded_rectangle((35, top, 745, top + 64), radius=12, fill=PANEL)
        label(draw, (52, top + 9), name, 20)
        px = values[curve, ms] / 1000
        label(draw, (52, top + 35), f"{px:6.2f} px", 16, color)
        axis = top + 32
        draw.line((left, axis, left + 46 * scale, axis), fill=GRID, width=4)
        end = left + 44 * scale
        draw.line((end, axis - 16, end, axis + 16), fill=MUTED, width=2)
        center = left + round(px * scale)
        draw.rounded_rectangle((center - 14, axis - 13, center + 14, axis + 13),
                               radius=7, fill=color)
    label(draw, (252, 420), "0 px", 15, MUTED, "ma")
    label(draw, (648, 420), "44 px target", 15, MUTED, "ma")
    return frame


def render_gif(values, output, fps, duration):
    samples = sorted({min(duration, (frame * 1000 + fps // 2) // fps)
                      for frame in range((duration * fps + 999) // 1000 + 1)})
    frames = [render_frame(values, fps, ms) for ms in samples]
    # GIF stores delays in units of 10 ms. Sample points still use the requested cadence.
    delays = [max(10, (round(b / 10) - round(a / 10)) * 10)
              for a, b in zip(samples, samples[1:])] + [600]
    frames[0].save(output, save_all=True, append_images=frames[1:], duration=delays, loop=0)
    return samples


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    values = load_samples(args.executable)
    duration = 220
    render_curves(values, args.output / "motion-curves.png", duration)
    with (args.output / "motion-frames.csv").open("w", encoding="utf-8", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(("fps", "ms", *NAMES))
        for fps in (30, 40):
            samples = render_gif(values, args.output / f"motion-{fps}fps.gif", fps, duration)
            for ms in samples:
                writer.writerow((fps, ms, *(values[curve, ms] for curve in range(len(NAMES)))))


if __name__ == "__main__":
    main()
