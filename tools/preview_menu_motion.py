"""Export 30 and 40 FPS GIFs from the firmware's native menu renderer."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from PIL import Image, ImageDraw, ImageFont

from export_oled_preview import HEIGHT, WIDTH, decode


def render_gif(renderer, output, fps):
    with TemporaryDirectory(prefix="watch-menu-") as work:
        subprocess.run([str(renderer), work, "--menu-motion", str(fps)], check=True)
        frames = sorted(Path(work).glob("*.bin"))
        timestamps = [int(path.stem) for path in frames]
        delays = [(round(end / 10) - round(start / 10)) * 10
                  for start, end in zip(timestamps, timestamps[1:])] + [500]
        font = ImageFont.load_default(size=18)
        images = []
        for path, ms in zip(frames, timestamps):
            pixels = Image.frombytes("L", (WIDTH, HEIGHT), b"".join(decode(path.read_bytes())))
            screen = pixels.resize((WIDTH * 4, HEIGHT * 4), Image.Resampling.NEAREST)
            frame = Image.new("RGB", (544, 322), "#182130")
            frame.paste(screen.convert("RGB"), (16, 46))
            draw = ImageDraw.Draw(frame)
            draw.text((16, 12), "PixelSoft Motion", font=font, fill="#edf2fc")
            draw.text((528, 12), f"{fps} FPS  /  {ms:04d} ms", font=font, anchor="ra", fill="#b2c1d9")
            images.append(frame)
        images[0].save(output / f"pixelsoft-menu-{fps}fps.gif", save_all=True,
                       append_images=images[1:], loop=0, duration=delays)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    for fps in (30, 40):
        render_gif(args.renderer.resolve(), args.output, fps)


if __name__ == "__main__":
    main()
