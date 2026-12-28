"""Build the normal Debug image before an ST-Link launch."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def find_tool(name, bundle):
    if shutil.which(name):
        return
    if os.name == "nt" and "LOCALAPPDATA" in os.environ:
        base = Path(os.environ["LOCALAPPDATA"]) / "stm32cube" / "bundles" / bundle
        tools = base.glob(f"*/bin/{name}.exe")
        tool = max(tools, default=None,
                   key=lambda p: tuple(map(int, re.findall(r"\d+", p.parents[1].name))))
        if tool:
            os.environ["PATH"] = str(tool.parent) + os.pathsep + os.environ["PATH"]
            return
    sys.exit(f"Missing {name}. Install it or add its bin directory to PATH.")


def main():
    find_tool("cmake", "cmake")
    find_tool("ninja", "ninja")
    find_tool("arm-none-eabi-gcc", "gnu-tools-for-stm32")
    for args in (["--preset", "Debug", "-DWATCH_GALLERY_DEMO=OFF"],
                 ["--build", "--preset", "Debug"]):
        status = subprocess.run(["cmake", *args], cwd=ROOT).returncode
        if status:
            return status
    if not (ROOT / "build/Debug/Watch.elf").is_file():
        sys.exit("Missing build/Debug/Watch.elf")
    return 0


if __name__ == "__main__":
    sys.exit(main())
