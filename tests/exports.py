"""Check the packaged outputs against the compiled game and local licenses."""
import argparse
import base64
from pathlib import Path
import re
import subprocess
import zipfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("out", nargs="?", default="exports")
mode = parser.add_mutually_exclusive_group()
mode.add_argument("--3ds-only", dest="only_3ds", action="store_true", help="check CIA, 3DSX and SD archive alone")
mode.add_argument("--web-only", action="store_true", help="check the three HTML files without requiring native packages")
mode.add_argument("--no-android", action="store_true", help="validate the web and 3DS release only")
args = parser.parse_args()
out = root / args.out
build = root / "build"
version = re.search(r'Release\[\]="([0-9.]+)"', (root / "src/app.hpp").read_text(encoding="utf-8"))[1]
manifest = (root / "platform/android/AndroidManifest.xml").read_text(encoding="utf-8")
assert f'android:versionName="{version}"' in manifest
if re.fullmatch(r'\d+\.\d+\.\d+', out.name):
    assert out.name == version
build_number = int(re.search(r'android:versionCode="(\d+)"', manifest)[1])
recipe = (root / "platform/3ds/build.mk").read_text(encoding="utf-8")
settings = (root / "platform/3ds/harbor.rsf").read_text(encoding="utf-8")
major, minor, micro = map(int, version.split("."))
assert major < 64 and minor < 64 and micro < 16
packed = (major << 10) | (minor << 4) | micro
assert int(re.search(r'-ver (\d+)', recipe)[1]) == packed
assert int(re.search(r'RemasterVersion: (\d+)', settings)[1]) == build_number - 1
print("PASS title, Android, CIA build settings agree on", version, build_number)


def verify_3ds():
    assert (out / "MistHarbor.3dsx").read_bytes()[:4] == b"3DSX"
    with zipfile.ZipFile(out / "MistHarbor-3DS.zip") as sd:
        rom = "3ds/MistHarbor/MistHarbor.3dsx"
        assert sd.namelist() == [rom] and sd.read(rom) == (out / "MistHarbor.3dsx").read_bytes()
    info = subprocess.check_output(["ctrtool", str(out / "MistHarbor.cia")], text=True)
    assert "000400000d674200" in info.lower() and "CTR-P-MHBG" in info
    for field in ("TicketVersion", "TitleVersion"):
        assert re.search(rf'{field}:\s+{re.escape(version)}\s+\({packed}\)', info), (
            f"{field} mismatch, expected {version} ({packed}). See tools/prepare_makerom.py")
    print("PASS SD archive with only the 3DSX, CIA identifier, product code and versions", version, packed)


if args.only_3ds:
    verify_3ds()
    raise SystemExit(0)

web = (out / "MistHarbor.html").read_text(encoding="utf-8")
payload = re.search("const payload='([A-Za-z0-9/=+]+)'", web)[1]
assert base64.b64decode(payload, validate=True) == (build / "game.wasm").read_bytes()
icon = re.search("data:image/png;base64,([A-Za-z0-9/=+]+)", web)[1]
assert base64.b64decode(icon, validate=True) == (root / "platform/web/icon.png").read_bytes()
assert "__LICENSES__" not in web and "SIL OPEN FONT LICENSE" in web.upper()
review = (out / "MistHarbor-Design.html").read_text(encoding="utf-8")
images = re.findall(r'data:image/webp;base64,([A-Za-z0-9+/=]+)', review)
assert len(images) == len(set(images)) == 5
for data in images:
    art = base64.b64decode(data, validate=True)
    assert art[:4] == b'RIFF' and art[8:12] == b'WEBP' and len(art) == int.from_bytes(art[4:8], 'little') + 8
assert review.count('data-answer="') == 4
assert "localStorage" not in review and "../assets/" not in review
assert 'href="MistHarbor.html"' in review and "../exports/" not in review
assert version in review
print("PASS embedded WebAssembly and font notices, self-contained discussion page")

reader = (out / "MistHarbor-Logbook.html").read_text(encoding="utf-8")
assert 'href="MistHarbor-Logbook.html"' in review and version in reader
payloads = re.findall(r"bytes\('([A-Za-z0-9+/=]+)'\)",reader)
assert len(payloads)==2
assert [base64.b64decode(s,validate=True) for s in payloads]==[(build/p).read_bytes() for p in ['example.csv','records.wasm']]
assert all(s not in reader for s in ('localStorage','fetch(','XMLHttpRequest','sessionStorage','__DEMO__','__ENGINE__'))
print("PASS standalone local report engine, synthetic demonstration data and handbook link")

web_zip = out / "MistHarbor-Web.zip"
if web_zip.is_file():
    with zipfile.ZipFile(web_zip) as archive:
        assert sorted(archive.namelist()) == ["MistHarbor-Design.html", "MistHarbor-Logbook.html", "MistHarbor.html"]
        for name in archive.namelist():
            assert archive.read(name) == (out / name).read_bytes(), name
    print("PASS web archive contains exactly the verified game, report viewer and manual")

if args.web_only:
    raise SystemExit(0)

if not args.no_android:
    with zipfile.ZipFile(out / "MistHarbor.apk") as apk:
        assert apk.testzip() is None
        assert not any("\\" in name for name in apk.namelist())
        for abi in ("arm64-v8a", "armeabi-v7a", "x86_64"):
            member = f"lib/{abi}/libmistharbor.so"
            assert apk.read(member) == (build / "android" / member).read_bytes(), member
        for text in (root / "licenses").rglob("*.txt"):
            member = "assets/" + text.relative_to(root / "licenses").as_posix()
            assert apk.read(member) == text.read_bytes(), member
        assert apk.read("classes.dex") == (build / "android/dex/classes.dex").read_bytes()
    print("PASS APK classes, all three native libraries, entries and exact license contents")

verify_3ds()
