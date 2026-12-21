"""Expose the dynamically linked runtime from the original Windows bundles.

Use Python 3.12 and PyInstaller 6.22.3 on Windows x64. Does not run the program,
edit an installed client, access a profile, contact the network or sign anything.
"""
import argparse
import hashlib
from importlib.metadata import version
from pathlib import Path
import struct
import sys
from PyInstaller.archive.readers import CArchiveReader
from PyInstaller.archive.writers import CArchiveWriter

EXPECTED = {
    "ab17c88f9e376522526be89222599f620a8b74162b936f453af88574d41b4641",
    "4a865e76131782f86c64ff44d9253940a91d6ec9ff9128463843bbdfcf681acf",
    "031d5786f062adfe33c5646dfb73f581d406f188938b73f355738f5d3138abe5",
    "b787a32cacb032d3e5c1b91903429819fe507482f6b0313b6aa3aabcc49e09b2",
    "9dc835c64a5e218b103e1cb366289892033d5e3bf344833e39959459da3e45f1",
}


def unpack(exe: Path, out: Path):
    if sys.platform != "win32" or version("PyInstaller") != "6.22.3":
        raise SystemExit("Use Windows and PyInstaller 6.22.3.")
    binary = exe.read_bytes()
    if hashlib.sha256(binary).hexdigest() not in EXPECTED:
        raise SystemExit("Use the original Codex Watch Desktop 1.1.0, 1.1.1, 1.1.2, 1.1.3 or 1.1.4 EXE.")
    src = CArchiveReader(exe)
    if src.options != ["pyi-contents-directory _internal"]:
        raise SystemExit("Unexpected bundle layout.")
    if src._end_offset != len(binary):
        raise SystemExit("Unexpected archive size.")
    magic, _, _, _, pyver, lib = struct.unpack(src._COOKIE_FORMAT, binary[-src._COOKIE_LENGTH:])
    out.mkdir(exist_ok=False)
    libraries = out / "_internal"
    libraries.mkdir()
    launcher = out / "CodexWatch-linked.exe"
    # Keep the original Python code as compiled objects in the launcher.
    # Put runtime binaries on disk, including PySide, Shiboken and Qt's DLLs.
    index = [(0, 0, 0, 0, "o", option) for option in src.options]
    with launcher.open("xb") as f:
        f.write(binary[:src._start_offset])
        start = f.tell()
        for name, (offset, compressed, size, flag, kind) in src.toc.items():
            if kind == "b":
                path = libraries / name
                if not path.resolve().is_relative_to(libraries.resolve()):
                    raise SystemExit("Unexpected library path.")
                path.parent.mkdir(parents=True, exist_ok=True)
                with path.open("xb") as item:
                    item.write(src.extract(name))
            else:
                if kind not in {"s", "m", "z"}:
                    raise SystemExit("Unknown archive member.")
                pos = src._start_offset + offset
                index.append((f.tell()-start, compressed, size, flag, kind, name))
                f.write(binary[pos:pos+compressed])
        toc_offset = f.tell()-start
        toc = CArchiveWriter._serialize_toc(index)
        f.write(toc)
        length = f.tell()-start + src._COOKIE_LENGTH
        f.write(struct.pack(src._COOKIE_FORMAT, magic, length, toc_offset, len(toc), pyver, lib))
    for name in ("PySide6/Qt6Core.dll", "PySide6/Qt6Widgets.dll", "PySide6/Qt6Gui.dll"):
        if not (libraries/name).is_file():
            raise SystemExit("Incomplete Qt runtime.")
    print("Linked client:", launcher)
    print("Replace compatible library files under:", libraries)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe",type=Path)
    parser.add_argument("new_directory",type=Path)
    args=parser.parse_args()
    unpack(args.exe, args.new_directory)
