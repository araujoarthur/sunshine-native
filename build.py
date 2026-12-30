"""Build the standalone phone plugin with MinGW-w64. No game files required."""
from pathlib import Path
from hashlib import sha256
import argparse
import re
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "out"
SRC = ROOT / "src"
PLUGIN = OUT / "sunshine-native.asi"
SDK_HASH = "5d39c098cec55a1017579a3ecc2df8a7e002b5020e9d76d16404c36ca572b183"

def run(*cmd):
    subprocess.run(cmd, cwd=OUT, check=True)

def build(sdk):
    if sha256((sdk/"vise.h").read_bytes().replace(b"\r\n", b"\n")).hexdigest() != SDK_HASH:
        raise ValueError("Expected the original VISE v1.2.0 sdk/include/vise.h")
    OUT.mkdir(exist_ok=True)
    flags = ["g++", "-std=c++17", "-Os", "-Wall", "-Wextra", "-Werror", "-I", sdk]
    run("dlltool","--input-def", SRC/"vicehook.def","--output-lib","vicehook.a")
    run(*flags, "-fno-exceptions", "-fno-rtti", "-fno-stack-protector", "-fno-builtin",
        "-fno-tree-loop-distribute-patterns", "-nostdlib", "-shared", "-s",
        "-Wl,--entry,DllMain,--no-insert-timestamp,--out-implib,sunshine.a",
        SRC/"phone.cpp", "vicehook.a", "-o", PLUGIN)
    info = subprocess.check_output(["objdump","-p",PLUGIN], text=True)
    assert "pei-x86-64" in info and re.findall(r'DLL Name: (\S+)',info)==["ViceHook.dll"]
    for symbol in ["vise_plugin_init","vise_plugin_shutdown",*(SRC/"vicehook.def").read_text().split()[3:]]:
        assert re.search(r"\b"+symbol+r"\b", info), symbol
    print(PLUGIN.name, PLUGIN.stat().st_size, sha256(PLUGIN.read_bytes()).hexdigest(), flush=True)
    return flags

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--sdk", type=Path, default=ROOT/"local/sdk/include")
    p.add_argument("--test", action="store_true")
    p.add_argument("--package", action="store_true")
    args = p.parse_args()
    flags = build(args.sdk.resolve())
    if args.test:
        run(*flags, "-shared", "-Wl,--export-all-symbols,--out-implib,mock.a",
            ROOT/"tests/mock.cpp", "-o", "ViceHook.dll")
        run(*flags, ROOT/"tests/test.cpp", "sunshine.a","mock.a","-o","check.exe")
        run(OUT/"check.exe")
    if args.package:
        dest = ROOT / "dist/Sunshine-Native-RGVI-0.30.0.zip"
        dest.parent.mkdir(exist_ok=True)
        with zipfile.ZipFile(dest, "w") as z:
            for path,source in [("GTAVI-MODS/SunshineNative/plugins/"+PLUGIN.name,PLUGIN),("README.md",ROOT/"README.md")]:
                z.writestr(zipfile.ZipInfo(path),source.read_bytes(),compress_type=zipfile.ZIP_DEFLATED)
        with zipfile.ZipFile(dest) as z:
            assert z.testzip() is None and len(z.namelist())==2
        print(dest)

if __name__=="__main__":
    main()
