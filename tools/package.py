"""Build public inputs in a fresh directory. Never invoke upload or open a port."""
import ast
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def run(cwd, *args):
    result = subprocess.run(args, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            encoding="utf8", errors="replace")
    if result.returncode:
        raise RuntimeError(result.stdout[-2500:])
    return result.stdout.strip()


def package(work):
    version = re.search(r'#define DIAL_VERSION "([0-9a-z.-]+)"', (ROOT/"src/version.h").read_text())[1]
    prefix = f"WLED-Dial-{version}-ESP32S3"
    output = ROOT/"release"/("v"+version)
    stage = work/"artifacts"
    stage.mkdir()
    public = ["platformio.ini", "include/config.example.h", "src/boot.png"]
    public += sorted("src/"+p.name for p in (ROOT/"src").iterdir()
                     if p.suffix in (".cpp", ".h", ".js") and ".local." not in p.name)
    hashes = []
    for name in public:
        src = ROOT/name
        if src.is_symlink() or src.resolve().parent != src.parent:
            raise ValueError("Unexpected source link")
        dest = work/name
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(src, dest)
        hashes.append(digest(dest.read_bytes())+"  "+name)
    seed = (work/"include/config.example.h").read_text()
    if len(re.findall(r'(?:wifi_ssid|wifi_password|wled_host)\[\]\s*=\s*"";',seed)) != 3:
        raise ValueError("Release seed must be empty")
    pio = [sys.executable, "-X", "utf8", "-m", "platformio"]
    build = run(work,*pio,"run","-e","room")
    dump = run(work,*pio,"run","-e","room","-t","envdump")
    extras = ast.literal_eval(re.search(r"'FLASH_EXTRA_IMAGES':\s*(\[.*?\])",dump,re.S)[1])
    offset = int(re.search(r"'ESP32_APP_OFFSET':\s*'(0x\w+)'",dump)[1],16)
    images = {int(addr,16):Path(path) for addr,path in extras}
    images[offset] = work/".pio/build/room/firmware.bin"
    if {p.name for p in images.values()} != {"bootloader.bin","partitions.bin","boot_app0.bin","firmware.bin"}:
        raise ValueError("Unexpected image set")
    parts = next(p for p in images.values() if p.name=="partitions.bin").read_bytes()
    layout = []
    for magic,typ,sub,addr,size,label,flags in struct.iter_unpack("<HBBII16sI",parts):
        if magic!=0x50aa:
            break
        layout.append((label.rstrip(b'\0').decode(),addr,size))
    app=images[offset].read_bytes()
    if not any(addr==offset and name=="app0" and size>=len(app) for name,addr,size in layout):
        raise ValueError("Invalid application partition")
    if app[32:36]!=bytes.fromhex("3254cdab") or version.encode() not in app or b"WLED-DIAL:CROWPANEL-128:S3:16M:OTA1" not in app:
        raise ValueError("Application compatibility check failed")
    for name in ("controllers.js","preset_import.js"):
        if (work/"src"/name).read_bytes() not in app:
            raise ValueError("Embedded script mismatch")
    logo = (work/"src/boot.png").read_bytes()
    if logo[16:29] != bytes.fromhex("000000f0 000000f0 08 02 00 00 00") or logo not in app:
        raise ValueError("Embedded logo mismatch")
    boot=images[0].read_bytes()
    if boot[:1]!=b"\xe9" or boot[12:14]!=b"\x09\x00" or boot[3]>>4!=4:
        raise ValueError("Expected a 16 MiB S3 bootloader")
    mode=["QIO","QOUT","DIO","DOUT"][boot[2]]
    freq={0:40,1:26,2:20,15:80}[boot[3]&15]
    factory=bytearray()
    for addr,path in sorted(images.items()):
        if addr<len(factory):
            raise ValueError("Overlapping images")
        factory.extend(b"\xff"*(addr-len(factory)))
        factory.extend(path.read_bytes())
    (stage/(prefix+".bin")).write_bytes(app)
    merged=stage/(prefix+"-Factory.bin")
    merged.write_bytes(factory)
    check=merged.read_bytes()
    for addr,path in images.items():
        if check[addr:addr+path.stat().st_size]!=path.read_bytes():
            raise ValueError("Factory image verification failed")
    info=[f"WLED Dial {version} / room / CrowPanel 1.28 ESP32-S3 / 8 MiB PSRAM",
          "Base commit "+run(ROOT,"git","rev-parse","HEAD"),
          "Working tree: "+("modified" if run(ROOT,"git","status","--short") else "clean"),
          "Firmware input SHA256 "+digest("\n".join(hashes).encode()),
          run(work,*pio,"--version"),f"Boot header {mode} {freq} MHz 16 MiB; factory base 0x0",
          f"Application {len(app)} bytes; factory {len(factory)} bytes"]
    info.append("PlatformIO esp32-s3-devkitc-1 with board overrides: default_16MB.csv / qio_opi")
    info.extend(line.strip().split(" > ")[0] for line in build.splitlines() if re.match(r"^(RAM:|Flash:| - .* @|\|-- .* @|PLATFORM:)",line))
    info.extend(f"{addr:#x} {path.name} {digest(path.read_bytes())}" for addr,path in sorted(images.items()))
    info.extend(f"{addr:#x} {name} {size} bytes" for name,addr,size in layout)
    info.extend(hashes)
    (stage/"BUILD_INFO.txt").write_text("\n".join(info)+"\n",encoding="utf8")
    for name in ("RELEASE_NOTES","INSTALL","KNOWN_ISSUES","HARDWARE_TESTS"):
        text=(ROOT/"docs"/(name+".md")).read_text(encoding="utf8")
        (stage/(name+".md")).write_text(text.replace("{version}",version),encoding="utf8")
    sums="".join(digest(p.read_bytes())+"  "+p.name+"\n" for p in sorted(stage.iterdir()))
    (stage/"SHA256SUMS.txt").write_bytes(sums.encode())
    if any(digest((ROOT/name).read_bytes())+"  "+name!=h for name,h in zip(public,hashes)):
        raise ValueError("Inputs changed during packaging")
    output.mkdir(parents=True,exist_ok=True)
    if any(not (stage/p.name).exists() for p in output.iterdir()):
        raise ValueError("Unexpected existing files in output directory")
    shutil.copytree(stage,output,dirs_exist_ok=True)
    for p in stage.iterdir():
        if p.read_bytes()!=(output/p.name).read_bytes():
            raise ValueError("Output verification failed")
    print("\n".join(info[:9]),sums,sep="\n")
    return output


if __name__=="__main__":
    parent=Path(os.environ["LOCALAPPDATA"])/"Temp/opencode" if os.name=="nt" else None
    if parent:
        parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=parent) as directory:
        package(Path(directory))
