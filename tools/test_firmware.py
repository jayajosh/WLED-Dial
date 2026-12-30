"""Build and run the portable firmware tests with Zig's C/C++ toolchain."""

import argparse
import configparser
from pathlib import Path
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", default="zig", help="path to Zig 0.14.1")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    out = root / ".pio" / "host"
    out.mkdir(parents=True, exist_ok=True)
    deps = Path(".pio/libdeps/crowpanel")
    lvgl = deps / "lvgl"
    if not (root / lvgl / "lvgl.h").exists():
        parser.error("run PlatformIO for crowpanel first to install the pinned libraries")

    def run(*command):
        subprocess.run([args.zig, *command], cwd=root, check=True)

    def test(name, *sources):
        binary = out / (name + (".exe" if sys.platform == "win32" else ""))
        run("c++", "-std=c++11", "-Wall", "-Wextra", "-Werror", "-Isrc",
            "src/dial.cpp", *sources, "-o", binary)
        subprocess.run([binary], check=True)

    test("controls", f"-I{deps}/ArduinoJson/src", "src/wled.cpp",
         "tests/controls.cpp", "tests/wled.cpp")
    test("config", f"-I{deps}/ArduinoJson/src", "src/config.cpp", "tests/config.cpp")
    room = [f"-I{deps}/ArduinoJson/src", "src/room.cpp", "src/wled.cpp", "src/lighting.cpp", "src/library.cpp"]
    test("room", *room, "tests/room.cpp")
    test("navigation", *room, "tests/navigation.cpp")
    test("groups", *room, "tests/groups.cpp")
    test("lighting", *room, "tests/lighting.cpp")
    test("library", f"-I{deps}/ArduinoJson/src", "src/library.cpp", "tests/library.cpp")

    config = configparser.ConfigParser()
    config.read(root / "platformio.ini")
    flags = [f for f in config["env:crowpanel"]["build_flags"].split() if f.startswith("-DLV_")]
    flags.append(f"-I{lvgl}")
    # Keep the hundreds of LVGL source paths off the Windows command line.
    rsp = out / "lvgl.rsp"
    sources = sorted((root / lvgl / "src").rglob("*.c"))
    rsp.write_text("\n".join(p.relative_to(root).as_posix() for p in sources))
    library = out / ("lvgl.lib" if sys.platform == "win32" else "liblvgl.a")
    run("build-lib", "--name", "lvgl", "-lc", "-O", "ReleaseFast", *flags,
        f"@{rsp}", f"-femit-bin={library}")
    test("display", f"-I{deps}/ArduinoJson/src", *flags, "src/ui.cpp", "tests/display.cpp", library)


if __name__ == "__main__":
    main()
