"""Boot only the preview build from a disposable, read-only virtual USB stick."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--firmware", required=True, type=Path,
                        help="path to a combined x64 OVMF firmware image")
    parser.add_argument("--qemu", default="qemu-system-x86_64")
    parser.add_argument("--share", type=Path, help="QEMU firmware/ROM directory if required")
    args = parser.parse_args()
    exe = shutil.which(args.qemu)
    if not exe or not args.firmware.is_file():
        parser.error("Check --qemu and --firmware")
    relative = Path("EFI/BOOT/BOOTX64.EFI")
    source = Path(__file__).resolve().parent / "build" / "usb" / relative
    if not source.is_file():
        parser.error("Run build.py first")
    with tempfile.TemporaryDirectory(prefix="preview-", dir=source.parents[3]) as tmp:
        dest = Path(tmp) / "disk" / relative
        dest.parent.mkdir(parents=True)
        shutil.copyfile(source, dest)
        options = ["-L", str(args.share.resolve())] if args.share else []
        subprocess.run([str(Path(exe).resolve()), *options, "-machine", "q35",
                        "-cpu", "max", "-m", "1024", "-bios", str(args.firmware.resolve()),
                        "-drive", "file=fat:disk,format=raw,readonly=on,if=none,id=stick",
                        "-device", "qemu-xhci", "-device", "usb-storage,drive=stick",
                        "-net", "none", "-no-reboot"], cwd=tmp, check=True)


if __name__ == "__main__":
    main()
