"""Check a local owner package against the workspace without reading private inputs."""
from pathlib import Path
import hashlib
import re
import subprocess

root=Path(__file__).resolve().parents[1]
version=re.search(r'DIAL_VERSION "([^"]+)"',(root/"src/version.h").read_text())[1]
out=root/"release"/("v"+version)
prefix="WLED-Dial-"+version+"-ESP32S3"
files={prefix+".bin",prefix+"-Factory.bin","BUILD_INFO.txt","INSTALL.md","KNOWN_ISSUES.md",
       "RELEASE_NOTES.md","HARDWARE_TESTS.md"}


def verify(condition, message):
    if not condition:
        raise ValueError(message)


verify({p.name for p in out.iterdir()}==files|{"SHA256SUMS.txt"},"Unexpected package contents")
sums=(out/"SHA256SUMS.txt").read_text().splitlines()
verify(len(sums)==7,"Missing hashes")
for name in files:
    data=(out/name).read_bytes()
    verify(hashlib.sha256(data).hexdigest()+"  "+name in sums,"Hash mismatch: "+name)
    if name.endswith(".md"):
        source=(root/"docs"/name).read_text(encoding="utf8").replace("{version}",version)
        verify((out/name).read_text(encoding="utf8")==source,"Guide mismatch: "+name)
    verify(not any(token in data for token in [b"STATUS.md",b"RELEASE_CHECKLIST.md",b"config.local.h",b"\\Users\\",b":\\Projects\\"]),"Private path in "+name)

info=(out/"BUILD_INFO.txt").read_text()
for name in ["platformio.ini","include/config.example.h","src/boot.png"]+[
        p.relative_to(root).as_posix() for p in (root/"src").iterdir()
        if p.suffix in (".cpp",".h",".js") and ".local." not in p.name]:
    verify(hashlib.sha256((root/name).read_bytes()).hexdigest()+"  "+name in info,"Stale source: "+name)
offset=int(re.search(r"(0x[0-9a-f]+) firmware.bin",info)[1],16)
app=(out/(prefix+".bin")).read_bytes()
factory=(out/(prefix+"-Factory.bin")).read_bytes()
verify(app==factory[offset:] and app[32:36]==bytes.fromhex("3254cdab") and factory[32:36]!=app[32:36],"Image mismatch")
verify(len(re.findall(r"^\d+\. ",(out/"HARDWARE_TESTS.md").read_text(encoding="utf8"),re.M))==30,"Hardware checklist")
for asset in re.findall(r'src="(\./[^"]+)"',(root/"site/index.html").read_text(encoding="utf8")):
    verify((root/"site"/asset).is_file(),"Missing website asset")
for path in [root/"README.md",*root.glob("docs/*.md")]:
    for link in re.findall(r'\]\(([^)#]+\.md)(?:#[^)]*)?\)',path.read_text(encoding="utf8")):
        if "://" not in link:
            verify((path.parent/link).is_file(),"Missing link: "+link)
subprocess.run(["git","-c","core.safecrlf=false","diff","--check"],cwd=root,check=True)
print("PASS: package, hashes, firmware inputs, factory application, documents, assets and tracked whitespace")
