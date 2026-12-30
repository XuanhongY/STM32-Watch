"""Compare a freshly C-rendered PixelSoft V1 frame against its reviewed fixture."""

import argparse
from pathlib import Path
import subprocess
import sys

from export_oled_preview import WIDTH, HEIGHT, decode, write_png


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path)
    parser.add_argument("fixture", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--motion", action="store_true")
    args = parser.parse_args()

    args.output.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(args.renderer.resolve()), str(args.output.resolve()),
                    "--motion-golden" if args.motion else "--golden-frame", args.fixture.stem], check=True)
    expected = decode(args.fixture.read_bytes())
    actual = decode((args.output / (args.fixture.stem + ".bin")).read_bytes())
    diff = [bytes(a ^ e for a, e in zip(row_a, row_e)) for row_a, row_e in zip(actual, expected)]
    changed = sum(row.count(255) for row in diff)
    if not changed:
        return 0
    first_y = next(y for y in range(HEIGHT) if any(diff[y]))
    first_x = next(x for x in range(WIDTH) if diff[first_y][x])
    for name, rows in (("actual", actual), ("expected", expected), ("diff", diff)):
        write_png(args.output / (name + ".png"), rows)
    print(f"{args.fixture.name}: first difference ({first_x}, {first_y}), "
          f"{changed} differing pixel(s). PNGs: {args.output.resolve()}", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
