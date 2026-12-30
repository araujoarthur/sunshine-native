"""Build a private test ZIP from the two official release archives. No source rewriting."""
import argparse
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
RG = "ac7758ce14e548d063cb506a6e582af103421248f61e7390759091b677e3141f"
VISE = "52838d2a19b1d103f64c2664189b682c08ffa82b38c23d4b4d8aa0f9e6d97ee6"
PREFIX = "VISE-Runner-Bundle-1.2.0-windows-x64/"
BASE = "GTAVI-MODS/RealGaragesVI/"
LIBS = ("game_ui", "game_ui_native", "ui_kit_draw", "ui_kit_font",
        "prompt_helpers", "list_menu_helpers")

def checked(path, digest):
    if sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unexpected archive {path}. Supply the original release ZIP.")
    return ZipFile(path)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("garages", type=Path)
    parser.add_argument("runner", type=Path)
    args = parser.parse_args()
    with checked(args.garages, RG) as rg, checked(args.runner, VISE) as runner:
        entries = {}
        for name in rg.namelist():
            if name.endswith("/"):
                continue
            if name.startswith("scripts/"):
                entries[BASE+name] = rg.read(name)
            if name == "LICENSE" or name.startswith("third_party/"):
                entries["licenses/RealGaragesVI/"+name] = rg.read(name)
        for lib in LIBS:
            name = "scripts/lib/"+lib+".luau"
            entries["GTAVI-MODS/VISE/"+name] = runner.read(PREFIX+name)
        entries["GTAVI-MODS/VISE/plugins/vise-luau.asi"] = runner.read(PREFIX+"plugins/vise-luau.asi")
        for name in runner.namelist():
            if name.startswith(PREFIX+"licenses/") and not name.endswith("/"):
                entries["licenses/VISE/"+Path(name).name] = runner.read(name)
        entries["GTAVI-MODS/SunshineNative/plugins/sunshine-native.asi"] = (ROOT/"out/sunshine-native.asi").read_bytes()
        entries["README.md"] = (ROOT/"README.md").read_bytes()
        output = ROOT/"dist/RealGaragesVI-0.30.0-native-test.zip"
        output.parent.mkdir(exist_ok=True)
        with ZipFile(output,"w") as z:
            for name,body in sorted(entries.items()):
                z.writestr(ZipInfo(name),body,compress_type=ZIP_DEFLATED)
        with ZipFile(output) as z:
            assert z.testzip() is None
            originals = [p for p in rg.namelist() if p.startswith("scripts/") and not p.endswith("/")]
            assert sum(n.endswith(".luau") for n in originals) == 101
            assert all(z.read(BASE+n)==rg.read(n) for n in originals)
            assert not any(n.endswith(".dll") for n in z.namelist())
            assert sum(n.endswith(".asi") for n in z.namelist()) == 2
            print("PASS original 0.30.0 scripts tree, byte-for-byte match across", len(originals), "files")
            print(output)

if __name__ == "__main__":
    main()
