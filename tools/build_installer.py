"""Build a self-contained Web Serial installer from an isolated room package."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from package import ROOT, digest, package, run


def stage(source, dest, libraries):
    version = re.search(r'DIAL_VERSION "([^"]+)"', (ROOT/"src/version.h").read_text())[1]
    prefix = f"WLED-Dial-{version}-ESP32S3"
    info = (source/"BUILD_INFO.txt").read_text(encoding="utf8")
    sums = (source/"SHA256SUMS.txt").read_text().splitlines()
    factory = (source/(prefix+"-Factory.bin")).read_bytes()
    app = (source/(prefix+".bin")).read_bytes()
    for name, data in [(prefix+"-Factory.bin",factory),(prefix+".bin",app)]:
        if digest(data)+"  "+name not in sums:
            raise ValueError("Bad package checksum: "+name)
    if not info.startswith(f"WLED Dial {version} / room / CrowPanel") or "Working tree:" not in info:
        raise ValueError("Incorrect firmware build")
    # Only the tested 16 MiB, two-slot layout is supported. Validate the
    # offsets from PlatformIO before shipping the contiguous USB image.
    offsets = {name:int(addr,16) for addr,name in re.findall(r"^(0x\w+) (\w+\.bin) ",info,re.M)}
    required = {"0x9000 nvs 20480 bytes", "0xe000 otadata 8192 bytes",
                "0x10000 app0 6553600 bytes", "0x650000 app1 6553600 bytes",
                "0xc90000 spiffs 3538944 bytes"}
    if offsets != {"bootloader.bin":0, "partitions.bin":0x8000, "boot_app0.bin":0xe000,
                   "firmware.bin":0x10000} or not required.issubset(info.splitlines()):
        raise ValueError("Unsupported partition layout")
    if factory[0x10000:] != app or b"WLED-DIAL:CROWPANEL-128:S3:16M:OTA1" not in app[:131072]:
        raise ValueError("Unsupported application")
    for name, data in [("firmware.bin", app),("partitions.bin",factory[0x8000:0x8c00]),
                       ("boot_app0.bin",factory[0xe000:0x10000])]:
        if f"{name} {digest(data)}" not in info:
            raise ValueError("Unexpected image slice: "+name)
    dest.mkdir(parents=True,exist_ok=True)
    manifest = {"version":version, "bytes":len(factory), "sha256":digest(factory),
                "applicationSha256":digest(app), "offsets":offsets}
    if "Working tree: clean" in info.splitlines():
        manifest["commit"]=re.search(r"^Base commit ([0-9a-f]{40})$",info,re.M)[1]
    if os.environ.get("GITHUB_ACTIONS")=="true" and manifest.get("commit")!=os.environ["GITHUB_SHA"]:
        raise ValueError("Installer must be built from the clean workflow revision")
    (dest/"factory.bin").write_bytes(factory)
    (dest/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n", encoding="utf8")
    (dest/"application.bin").write_bytes(app)
    shutil.copyfile(source/"INSTALL.md", dest/"installation.txt")
    # Bundle the loader and its chip stubs locally; no runtime CDN or telemetry.
    run(ROOT,"node","-e", """
      require('esbuild').buildSync({entryPoints:['esptool-js'], bundle:true,
        platform:'browser',format:'esm',minify:true,outfile:process.argv[1]});
    """,str(dest/"serial.mjs"))
    notices=[
        "WLED Dial firmware dependencies\n"
        "Source and build instructions: https://github.com/jayajosh/WLED-Dial\n"
        "Arduino-ESP32 2.0.17: https://github.com/espressif/arduino-esp32/tree/2.0.17\n"
        "Arduino core licence: https://github.com/espressif/arduino-esp32/blob/2.0.17/LICENSE.md\n"
        "ESP-IDF: https://github.com/espressif/esp-idf/tree/release/v4.4"
    ]
    for dep, name in (("LovyanGFX","license.txt"), ("lvgl","LICENCE.txt"),
                      ("ArduinoJson","LICENSE.txt"), ("Adafruit NeoPixel","COPYING")):
        notices.append(dep+"\n"+(libraries/dep/name).read_text(encoding="utf8"))
    notices.append("Web Serial dependencies bundled and minified for WLED Dial.")
    for dep in ("esptool-js","esp-flasher-stub","pako","atob-lite"):
        folder=ROOT/"node_modules"/dep
        meta=json.loads((folder/"package.json").read_text(encoding="utf8"))
        notices.append(f"{dep} {meta['version']} · {meta['license']}")
        licences=sorted(folder.glob("LICENSE*"))
        if not licences:
            raise ValueError("No licence for "+dep)
        notices.extend(p.read_text(encoding="utf8") for p in licences)
        if dep=="pako":
            # The zlib port's additional notice lives in its source headers.
            header=(folder/"lib/zlib/deflate.js").read_text(encoding="utf8").split("\n\n")[1]
            if "Jean-loup Gailly" not in header or "This notice may not be removed" not in header:
                raise ValueError("Missing pako zlib notice")
            notices.append(header)
    (dest/"notices.txt").write_text("\n\n".join(notices),encoding="utf8")
    print("Installer built:",version,manifest["sha256"])


def main():
    parent=Path(os.environ["LOCALAPPDATA"])/"Temp/opencode" if os.name=="nt" else None
    if parent:
        parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=parent) as directory:
        work=Path(directory)
        public=package(work)
        subprocess.run([sys.executable, "-X", "utf8", "tools/audit.py"], cwd=ROOT, check=True)
        stage(public,work/"dist",work/".pio/libdeps/room")
        dest=ROOT/"site/install/dist"
        if dest.exists():
            shutil.rmtree(dest)
        shutil.copytree(work/"dist",dest)
        subprocess.run(["node", "tools/check_installer.mjs"], cwd=ROOT, check=True)


if __name__=="__main__":
    main()
