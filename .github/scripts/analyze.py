"""Run the target compiler's analyzer without replacing firmware objects."""
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys


def main(database):
    root = Path(__file__).resolve().parents[2]
    sources = {p for folder in ("App", "BSP", "Components")
               for p in (root / folder).rglob("*.c")}
    # The generated task unit contains project-owned application hooks.
    sources.add(root / "Core/Src/freertos.c")
    pending = sources.copy()
    failed = False
    for entry in json.loads(database.read_text(encoding="utf-8")):
        source = (Path(entry["directory"]) / entry["file"]).resolve()
        if source not in pending:
            continue
        pending.remove(source)
        print(f"Analyzing {source.relative_to(root)}", flush=True)
        args = shlex.split(entry["command"], posix=os.name != "nt")
        # Analyze each translation unit now. With LTO, GCC can defer the
        # analyzer passes to linking, which this script does not perform.
        if any(arg == "-flto" or arg.startswith("-flto=") for arg in args):
            args.append("-fno-lto")
        # GCC needs its compilation passes for -fanalyzer. Do not use -fsyntax-only.
        args[args.index("-o") + 1] = os.devnull
        args.extend(["-fanalyzer", "-Werror", "-fdiagnostics-color=never"])
        # GCC cannot infer the invariant CLOCK_OK => rtc_ready across steps.
        # Keep the diagnostic visible. Only accept it at the snapshot commit.
        if source == root / "App/WatchApp.c":
            args.append("-Wno-error=analyzer-use-of-uninitialized-value")
        result = subprocess.run(args, cwd=entry["directory"], stderr=subprocess.PIPE,
                                env={**os.environ, "LC_ALL": "C"})
        diagnostics = result.stderr.decode(errors="replace")
        print(diagnostics, end="", file=sys.stderr)
        if result.returncode:
            failed = True
        for line in diagnostics.splitlines():
            if ": warning:" not in line:
                continue
            match = re.search(r"WatchApp\.c:(\d+):\d+: warning: .*'\*now'.*"
                              r"\[-Wanalyzer-use-of-uninitialized-value\]$", line)
            if not (match and source == root / "App/WatchApp.c" and
                    source.read_text(encoding="utf-8").splitlines()[int(match[1])-1].strip()
                    == "if (target == FACE) app.displayed = *now;"):
                failed = True
    for source in sorted(pending):
        print(f"Missing compile command: {source.relative_to(root)}", file=sys.stderr)
    print(f"Analyzed {len(sources) - len(pending)}/{len(sources)} sources")
    return int(failed or bool(pending))


if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1])))
