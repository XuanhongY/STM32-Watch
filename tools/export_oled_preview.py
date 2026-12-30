"""Export frames from the native C renderer as PNG without image dependencies."""

import argparse
from pathlib import Path
import struct
import subprocess
import zlib

WIDTH, HEIGHT = 128, 64
SAMPLES = ("primitives", "round-corners", "inverted-text", "selected-list", "page-indicator")
ICON_SAMPLES = ("icons-main", "icons-main-inverted", "icons-side", "icons-side-inverted", "decorations")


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


def contact_sheet(frames: list[list[bytes]], columns: int = 2) -> list[bytes]:
    gap = 5
    blank = bytes(WIDTH)
    edge = bytes([100]) * (WIDTH + 2)
    entries = [[edge, *(b"d" + row + b"d" for row in frame), edge] for frame in frames]
    while len(entries) % columns:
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
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--ui2b", action="store_true", help="Export the three PixelSoft menu variants")
    mode.add_argument("--brightness", action="store_true", help="Export five PixelSoft brightness frames")
    mode.add_argument("--screen-off", action="store_true", help="Export four Screen Off frames")
    mode.add_argument("--date-time", action="store_true", help="Export seven Date & Time frames")
    mode.add_argument("--about", action="store_true", help="Export the About menu and details")
    mode.add_argument("--product-menu", action="store_true", help="Export the carousel, Pet, Settings and About")
    mode.add_argument("--reset", action="store_true", help="Export reset dialog states")
    args = parser.parse_args()
    if not 2 <= args.scale <= 12:
        parser.error("--scale must be in 2..12")

    args.output.mkdir(parents=True, exist_ok=True)
    command = [str(args.renderer.resolve()), str(args.output.resolve())]
    if args.ui2b:
        command.append("--ui2b")
    if args.brightness:
        command.append("--brightness")
    if args.screen_off:
        command.append("--screen-off")
    if args.date_time:
        command.append("--date-time")
    if args.about:
        command.append("--about")
    if args.product_menu:
        command.append("--product-menu")
    if args.reset:
        command.append("--reset")
    subprocess.run(command, check=True)

    def export_frame(name: str) -> list[bytes]:
        frame = decode((args.output / f"{name}.bin").read_bytes())
        write_png(args.output / f"{name}.png", frame)
        write_png(args.output / f"{name}@{args.scale}x.png", scale_rows(frame, args.scale))
        return frame

    if args.reset:
        frames = [export_frame(name) for name in ("cancel", "reset", "resetting", "done", "failed")]
        write_png(args.output / "reset-overview.png", scale_rows(contact_sheet(frames, 2), args.scale))
        return

    if args.product_menu:
        menu = [path.stem for path in sorted(args.output.glob("menu-b-*.bin"))]
        if len(menu) != 6:
            raise ValueError("Expected six carousel frames")
        for name, names, columns in (
            ("carousel", menu, 3),
            ("settings-about", ("settings-top", "settings-about", "about-list",
                                "device-version", "memory", "storage", "heap", "stack"), 3),
        ):
            frames = [export_frame(frame) for frame in names]
            write_png(args.output / f"{name}-overview.png", scale_rows(contact_sheet(frames, columns), args.scale))
        export_frame("pet-icons")
        candidates = args.output / "golden-candidates"
        candidates.mkdir(exist_ok=True)
        for index in (0, 3, 4, 5):
            name = menu[index]
            raw = (args.output / f"{name}.bin").read_bytes()
            (candidates / f"{name}.sh1106").write_bytes(raw)
            write_png(candidates / f"{name}.png", decode(raw))
        print(args.output.resolve())
        return

    if args.about:
        names = ("about-list", "device-version", "memory", "heap", "stack", "storage")
        frames = [export_frame(name) for name in names]
        write_png(args.output / "about-overview.png", scale_rows(contact_sheet(frames, 3), args.scale))
        print(args.output.resolve())
        return

    if args.date_time:
        names = ("year", "month", "day", "hour", "minute", "second", "confirm")
        frames = [export_frame(name) for name in names]
        write_png(args.output / "date-time-overview.png",
                  scale_rows(contact_sheet(frames, 3), args.scale))
        print(args.output.resolve())
        return

    if args.screen_off:
        names = ("screen-off-005", "screen-off-030", "screen-off-120", "screen-off-never")
        frames = [export_frame(name) for name in names]
        write_png(args.output / "screen-off-overview.png",
                  scale_rows(contact_sheet(frames, 2), args.scale))
        print(args.output.resolve())
        return

    if args.brightness:
        frames = [export_frame(f"brightness-{level:03d}") for level in (5, 25, 50, 75, 100)]
        write_png(args.output / "brightness-overview.png",
                  scale_rows(contact_sheet(frames, 2), args.scale))
        print(args.output.resolve())
        return

    if args.ui2b:
        variants = [sorted(args.output.glob(f"menu-{letter}-*.bin")) for letter in "abc"]
        if any(len(variant) != 6 for variant in variants):
            raise ValueError("Expected six frames for each layout")
        frames = []
        index = [
            "# PixelSoft 视觉评审", "",
            "- [三列六行总览](layout-overview.png)",
            "- [Gallery 三方案大图](compare-gallery.png)",
            "- [Games 三方案大图](compare-games.png)",
            "- [图标与装饰总览](icon-overview.png)", "",
            "| 菜单 | A · Soft Classic | B · PixelSoft Playful | C · Focus |",
            "|---|---|---|---|",
        ]

        def links(stem: str) -> str:
            return f"[原图]({stem}.png) · [{args.scale}×]({stem}@{args.scale}x.png)"

        for match in zip(*variants):
            labels = {p.stem.split("-", 2)[2] for p in match}
            if len(labels) != 1:
                raise ValueError(f"Layout frame names disagree: {match}")
            row = [export_frame(p.stem) for p in match]
            frames.extend(row)
            label = match[0].stem.split("-", 3)[3]
            index.append(f"| {label} | " + " | ".join(links(p.stem) for p in match) + " |")
            if label.lower() in ("gallery", "games"):
                write_png(args.output / f"compare-{label.lower()}.png",
                          scale_rows(contact_sheet(row, 3), args.scale))
        write_png(args.output / "layout-overview.png", scale_rows(contact_sheet(frames, 3), 3))
        icons = [export_frame(name) for name in ICON_SAMPLES]
        write_png(args.output / "icon-overview.png", scale_rows(contact_sheet(icons), 4))
        index.extend(["", "## 图标与装饰原图", ""])
        index.extend(f"- {name} · {links(name)}" for name in ICON_SAMPLES)
        (args.output / "preview-index.md").write_text("\n".join(index) + "\n", encoding="utf-8")
        print(args.output.resolve())
        return

    frames = []
    for name in SAMPLES:
        frames.append(export_frame(name))
    write_png(args.output / "overview.png", scale_rows(contact_sheet(frames), min(4, args.scale)))
    print(args.output.resolve())


if __name__ == "__main__":
    main()
