"""Build locally. No installation, disk discovery, privilege or boot changes."""
import argparse
import hashlib
from io import BytesIO
import os
from pathlib import Path
import shutil
import struct
import subprocess
import urllib.request
from zipfile import ZipFile

import pack

HERE = Path(__file__).resolve().parent
BUILD = HERE / "build"
REV = "fb85278e13f06580885e6509937ef38079ca086e"
SHA = "bc59810ac3eff58186727e44d6f4f3cfd1de06b8e4e1bba77cf9ed66d7216ea7"
URL = "https://codeload.github.com/ncroxon/gnu-efi/zip/" + REV


def headers():
    cache = BUILD / "gnu-efi.zip"
    if cache.exists():
        data = cache.read_bytes()
    else:
        print("Fetching pinned GNU-EFI headers", REV, flush=True)
        with urllib.request.urlopen(URL, timeout=45) as response:
            data = response.read(4*1024*1024)
    if hashlib.sha256(data).hexdigest() != SHA:
        raise SystemExit("GNU-EFI archive hash mismatch. Check build/gnu-efi.zip.")
    if not cache.exists():
        cache.write_bytes(data)
    with ZipFile(BytesIO(data)) as z:
        for name in z.namelist():
            prefix = f"gnu-efi-{REV}/"
            if name.startswith((prefix+"inc/", prefix+"licenses/")) or name == prefix+"LICENSE":
                z.extract(name, BUILD)
    return Path("gnu-efi-"+REV) / "inc"


def verify(path, windows):
    b = path.read_bytes()
    pe = struct.unpack_from("<I", b, 60)[0]
    def word(offset):
        return struct.unpack_from("<H", b, pe+offset)[0]
    def dword(offset):
        return struct.unpack_from("<I", b, pe+offset)[0]
    if (b[pe:pe+4] != b"PE\0\0" or word(4) != 0x8664 or word(24) != 0x20b
            or word(92) != 10 or not dword(40) or not dword(180)):
        raise SystemExit("Not a relocatable x64 EFI application")
    rva, size = dword(144), dword(148)
    if rva or size:
        for i in range(word(6)):
            s = 24 + word(20) + i*40
            if dword(s+12) == rva and 20 <= size <= dword(s+16):
                offset = pe + s
                raw = struct.unpack_from("<I", b, offset+20)[0]
                if b[raw:raw+size] == bytes(size):
                    break
        else:
            raise SystemExit("Unexpected external imports")
    name = r"\EFI\Microsoft\Boot\bootmgfw.efi".encode("utf-16le")
    if (name in b) != windows or b.count((BUILD/"plate.bin").read_bytes()) != 1:
        raise SystemExit("Wrong variant or missing payload")
    print(hashlib.sha256(b).hexdigest(), path, len(b), "bytes")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--test", action="store_true", help="also run Windows host tests")
    parser.add_argument("--cc", default=os.getenv("CC") or
                        ("gcc" if os.name == "nt" else "x86_64-w64-mingw32-gcc"))
    args = parser.parse_args()
    if not shutil.which(args.cc) or "x86_64-w64-mingw32" not in subprocess.check_output(
            [args.cc,"-dumpmachine"], text=True):
        raise SystemExit("Install x86_64 MinGW-w64 GCC or specify --cc.")
    BUILD.mkdir(exist_ok=True)
    inc = headers()
    (BUILD/"plate.bin").write_bytes(pack.encode())
    common = [args.cc, "-std=gnu11", "-I"+str(inc), "-I"+str(inc/"x86_64"),
              "-O2", "-fshort-wchar", "-Wall", "-Wextra", "-Wno-unused-function",
              "-Wl,--no-insert-timestamp"]
    if args.test:
        if os.name != "nt":
            raise SystemExit("--test runs a Windows executable. Use Windows for this step.")
        subprocess.run(common + ["-static", "../test.c", "../art.S", "-o", "test.exe"],
                       cwd=BUILD, check=True)
        subprocess.run([str(BUILD/"test.exe")], cwd=BUILD, check=True)
    for windows, name in [(False,"usb/EFI/BOOT/BOOTX64.EFI"), (True,"windows/EFI/550W/550W.efi")]:
        target = BUILD / name
        target.parent.mkdir(parents=True, exist_ok=True)
        flags = ["-DWINDOWS_HANDOFF"] if windows else []
        subprocess.run(common + flags + ["-mno-red-zone", "-ffreestanding", "-nostdlib",
            "-fno-stack-protector", "-Wl,--subsystem,10,--entry,efi_main", "-s",
            "../main.c", "../art.S", "-o", name], cwd=BUILD, check=True)
        verify(target, windows)


if __name__ == "__main__":
    main()
