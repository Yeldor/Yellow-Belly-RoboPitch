"""Build the public download zip for songtools.music.

    python Tools/make_download.py [release_dir] [out_dir]

release_dir defaults to the newest releases/0.vN; out_dir defaults to dist/.
The zip holds the RoboPitch.vst3 bundle plus an install note, and the script prints
its size and SHA-256 for the download page.
"""
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def newest_release() -> Path:
    rels = [p for p in (ROOT / "releases").iterdir() if re.fullmatch(r"0\.v\d+", p.name)]
    return max(rels, key=lambda p: int(p.name.split("v")[1]))


def bundle_in(release: Path) -> Path:
    return next(release.glob("*RoboPitch.vst3"))


def version_of(release: Path) -> str:
    info = bundle_in(release) / "Contents" / "Resources" / "moduleinfo.json"
    if info.exists():
        try:
            data = json.loads(info.read_text(encoding="utf-8"))
            v = data.get("Version") or data.get("Factory Info", {}).get("Version")
            if v:
                return str(v)
        except ValueError:
            pass
    cm = (release / "source" / "CMakeLists.txt").read_text(encoding="utf-8")
    return re.search(r"project\(RoboPitch VERSION ([\d.]+)", cm).group(1)


INSTALL = """RoboPitch {ver} - free step pitch-automation effect (VST3, Windows 64-bit)
https://songtools.music/robopitch/

INSTALL
1. Close your DAW.
2. Copy the whole "{bundle}" folder from this zip into
       C:\\Program Files\\Common Files\\VST3
   (Windows asks for administrator permission for that folder.)
3. Open your DAW and rescan plugins.
   FL Studio: Options > Manage plugins > Find more plugins.
   Other hosts have a rescan button in their plugin settings.
4. Load RoboPitch as an effect on a vocal, synth or any track.

UPDATING
Close the DAW first (it keeps a loaded plugin locked), then replace the old
folder with this one. Saved projects and presets carry over.

WHERE THINGS ARE SAVED
User presets:  Documents\\RoboPitch\\Presets
Theme choice:  %APPDATA%\\RoboPitch\\RoboPitch.settings

REQUIREMENTS
Windows 10 or 11, 64-bit, any VST3 host. No other installs needed.
There is no macOS build.

Free to use. No support is offered: install at your own risk.
Terms: https://songtools.music/legal.html
"""


def main() -> None:
    release = Path(sys.argv[1]) if len(sys.argv) > 1 else newest_release()
    out_dir = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "dist"
    bundle = bundle_in(release)
    if not (bundle / "Contents" / "x86_64-win" / bundle.name).exists():
        raise SystemExit(f"no VST3 bundle in {release}")
    ver = version_of(release)
    out_dir.mkdir(parents=True, exist_ok=True)
    out = out_dir / f"RoboPitch-{ver}-win64-vst3.zip"
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in sorted(bundle.rglob("*")):
            if f.is_file():
                z.write(f, Path(bundle.name) / f.relative_to(bundle))
        z.writestr("INSTALL.txt", INSTALL.format(ver=ver, bundle=bundle.name).replace("\n", "\r\n"))
    digest = hashlib.sha256(out.read_bytes()).hexdigest()
    print(f"{out}\nversion {ver}\nsize {out.stat().st_size} bytes\nsha256 {digest}")


if __name__ == "__main__":
    main()
