"""Export 30 and 40 FPS GIFs from the firmware's native menu renderer."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from PIL import Image, ImageDraw, ImageFont

from export_oled_preview import HEIGHT, WIDTH, decode


def render_gif(renderer, output, fps, use_list, scene=None):
    with TemporaryDirectory(prefix="watch-menu-") as work:
        mode = "--list-motion" if use_list else "--menu-motion"
        name = "list" if use_list else "menu"
        if scene:
            option = "--micro" if scene in ("brightness", "starlight") else "--page-slide"
            subprocess.run([str(renderer), work, option, scene], check=True)
            name = scene
        else:
            subprocess.run([str(renderer), work, mode, str(fps)], check=True)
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
            title = (f"PixelSoft  /  {scene}" if scene else
                     "PixelSoft List Motion" if use_list else "PixelSoft Motion")
            draw.text((16, 12), title, font=font, fill="#edf2fc")
            draw.text((528, 12), f"{fps} FPS  /  {ms:04d} ms", font=font, anchor="ra", fill="#b2c1d9")
            images.append(frame)
        images[0].save(output / f"pixelsoft-{name}-{fps}fps.gif", save_all=True,
                       append_images=images[1:], loop=0, duration=delays)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path)
    parser.add_argument("output", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--list", action="store_true", help="Preview the Settings list")
    mode.add_argument("--slides", action="store_true", help="Preview the three page-slide routes")
    mode.add_argument("--micro", action="store_true", help="Preview Brightness and starlight")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    if args.micro:
        for scene in ("brightness", "starlight"):
            render_gif(args.renderer.resolve(), args.output, 30, False, scene)
    elif args.slides:
        for scene in ("face-menu", "menu-settings", "settings-brightness"):
            render_gif(args.renderer.resolve(), args.output, 30, False, scene)
    else:
        for fps in (30, 40):
            render_gif(args.renderer.resolve(), args.output, fps, args.list)


if __name__ == "__main__":
    main()
