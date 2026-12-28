"""Export frames from the native C renderer as PNG without image dependencies."""

import argparse
from pathlib import Path
import struct
import subprocess
import zlib

WIDTH, HEIGHT = 128, 64
SAMPLES = ("primitives", "round-corners", "inverted-text", "selected-list", "page-indicator")


def decode(raw: bytes) -> list[bytes]:
    if len(raw) != WIDTH * HEIGHT // 8:
        raise ValueError(f"Expected 1024 SH1106 bytes, received {len(raw)}")
    return [
        bytes(255 if raw[(y // 8) * WIDTH + x] & (1 << (y % 8)) else 0 for x in range(WIDTH))
        for y in range(HEIGHT)
    ]


def scale_rows(rows: list[bytes], scale: int) -> list[bytes]:
    return [
        scaled
        for row in rows
        for scaled in [b"".join(bytes([pixel]) * scale for pixel in row)]
        for _ in range(scale)
    ]


def write_png(path: Path, rows: list[bytes]) -> None:
    def chunk(kind: bytes, payload: bytes) -> bytes:
        return (struct.pack(">I", len(payload)) + kind + payload
                + struct.pack(">I", zlib.crc32(kind + payload)))

    header = struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 0, 0, 0, 0)
    scanlines = b"".join(b"\0" + row for row in rows)
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
           + chunk(b"IDAT", zlib.compress(scanlines)) + chunk(b"IEND", b""))
    path.write_bytes(png)


def contact_sheet(frames: list[list[bytes]]) -> list[bytes]:
    columns, gap = 2, 5
    blank = bytes(WIDTH)
    edge = bytes([100]) * (WIDTH + 2)
    entries = [[edge, *(b"d" + row + b"d" for row in frame), edge] for frame in frames]
    if len(entries) % columns:
        entries.append([blank + b"\0\0"] * (HEIGHT + 2))
    rows: list[bytes] = []
    for i in range(0, len(entries), columns):
        if rows:
            rows.extend([bytes(len(rows[0]))] * gap)
        rows.extend(bytes(gap).join(group) for group in zip(*entries[i:i + columns]))
    return rows


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path, help="Path to the host render_preview executable")
    parser.add_argument("output", type=Path, help="Output directory for raw frames and PNGs")
    parser.add_argument("--scale", type=int, default=6)
    args = parser.parse_args()
    if not 2 <= args.scale <= 12:
        parser.error("--scale must be in 2..12")

    args.output.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(args.renderer.resolve()), str(args.output.resolve())], check=True)
    frames = []
    for name in SAMPLES:
        rows = decode((args.output / f"{name}.bin").read_bytes())
        frames.append(rows)
        write_png(args.output / f"{name}.png", rows)
        write_png(args.output / f"{name}@{args.scale}x.png", scale_rows(rows, args.scale))
    write_png(args.output / "overview.png", scale_rows(contact_sheet(frames), min(4, args.scale)))
    print(args.output.resolve())


if __name__ == "__main__":
    main()
