"""Generate a 128x64 monochrome pixel robot in SH1106 page order."""
import argparse
from pathlib import Path

WIDTH, HEIGHT = 128, 64


def picture():
    data = bytearray(WIDTH * HEIGHT // 8)

    def box(x0, y0, x1, y1, filled=False):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if filled or x in (x0, x1) or y in (y0, y1):
                    data[y // 8 * WIDTH + x] |= 1 << (y % 8)

    box(1, 1, 126, 62)
    box(47, 15, 80, 34)   # head
    box(63, 8, 64, 14, True)
    box(61, 5, 66, 8, True)
    box(53, 21, 57, 25, True)
    box(70, 21, 74, 25, True)
    box(59, 29, 68, 30, True)
    box(53, 36, 74, 49)
    box(61, 40, 66, 45, True)
    box(43, 39, 51, 42)
    box(76, 39, 84, 42)
    box(53, 51, 59, 57, True)
    box(68, 51, 74, 57, True)
    for x, y in ((17, 12), (30, 39), (98, 20), (109, 45)):
        box(x - 2, y, x + 2, y, True)
        box(x, y - 2, x, y + 2, True)
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--header", type=Path)
    parser.add_argument("--raw", type=Path)
    args = parser.parse_args()
    if not args.header and not args.raw:
        parser.error("supply --header or --raw")
    data = picture()
    if args.header:
        rows = ["    " + ", ".join(f"0x{byte:02X}" for byte in data[i:i+16]) + ","
                for i in range(0, len(data), 16)]
        args.header.write_text("#include <stdint.h>\nstatic const uint8_t gallery_picture[1024] = {\n"
                               + "\n".join(rows) + "\n};\n", encoding="ascii")
    if args.raw:
        args.raw.write_bytes(data)
