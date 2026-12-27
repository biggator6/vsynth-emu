#!/usr/bin/env python3
"""releasecheck.py <zip>... --version V --rev REV [--firmware DIR] [--update DIR] | --selftest | --notes FILE...  (v656)

A release's zips read in memory, nothing in them run or unpacked to disk: what each holds; no member named or sized
as a firmware file, a wave or a patch; none of 400 windows of 48 varied bytes from each of rom.2, rom.4 and the disk
image in any member; none of the firmware's own strings, each first found in a firmware file (rom.0 to rom.4 and the
disk image unpacked, in DIR, and the update's packed V-SynthXT.rom, in the update's folder), so the search can fail;
the Mac binaries' architectures and minimum macOS, the Windows ones' machine; each binary's build id, which must be V
(v716: a release's build is named by its version, not git's vNN sha); the bundles' versions (Info.plist, the AU's
version, moduleinfo.json) against V; the documents byte for byte REV's, README.md its
RELEASE_NOTES.md. One line each; exit 1 on any miss. --selftest plants a window, a string and a binary with git's
build id in a zip made in memory and must see all three, and must pass a binary with the version's. Written for 0.1.1 from how 0.1.0's zips were read by hand (HARDWARE_FIRMWARE.md
{#release-prepared}). --notes (v698, {#notes-firmware-check}): the given files, the release notes, read for the
firmware as each zip's README.md is, before any zip is made, each string planted first; verify.sh runs it.
"""
from __future__ import annotations   # the venv's Python is 3.9

import io
import json
import plistlib
import random
import re
import struct
import subprocess
import sys
import zipfile
from pathlib import Path
from typing import IO

import numpy as np

IMAGES = ("V-SynthXT.rom.2.bin", "V-SynthXT.rom.4.bin", "V-SynthXTDiskImage.bin.0.bin")   # the plugin reads these
OTHER_IMAGES = ("V-SynthXT.rom.0.bin", "V-SynthXT.rom.1.bin", "V-SynthXT.rom.3.bin")   # names, sizes and strings
PACKED = ("V-SynthXT.rom",)   # the update as Roland ships it: its section names (VAPP1, VAPP2) are only here
UPDATE = Path("firmware/extracted/VSYNTHXTv202/Update Files")
STRINGS = (b"Encodeing Error", b"SAMPLE Encode", b"V-Synth XT Version %s", b"V-Synth XT Ver.2.02", b"VAPP1",
           b"VAPP2", b"SYRB1   \0MI004   ")   # both model IDs, rom.0's: the plugin says "MI004" itself (v743)
DOCS = {"README.md": "RELEASE_NOTES.md", "LICENSE": "LICENSE", "NOTICE.md": "NOTICE.md",
        "PLUGIN_TRUST.md": "PLUGIN_TRUST.md"}
FIRMWARE_NAMES = re.compile(r"\.(bin|rom|w00|wav|aif|aiff|p02|vpw|svd|prj)$", re.IGNORECASE)
BUILD_ID = re.compile(rb"V-Synth Emu build ([^\x00-\x1f]*)")
WINDOW = 48
WINDOWS_PER_IMAGE = 400
VARIED = 24                      # distinct byte values a window needs: no padding, no runs
CPU = {0x01000007: "x86_64", 0x0100000C: "arm64"}
LC_BUILD_VERSION = 0x32
LC_VERSION_MIN_MACOSX = 0x24


def windows_of(image: bytes, seed: int) -> set[bytes]:
    rng = random.Random(seed)
    found: set[bytes] = set()
    while len(found) < WINDOWS_PER_IMAGE:
        at = rng.randrange(0, len(image) - WINDOW)
        w = image[at:at + WINDOW]
        if len(set(w)) >= VARIED:
            found.add(w)
    return found


def windows_in(data: bytes, windows: set[bytes], keys: np.ndarray) -> int:
    """How many of the windows are in data: each 8-byte alignment's words against the windows' first words"""
    hits = set()
    for k in range(8):
        n = (len(data) - k) // 8
        if n <= 0:
            continue
        words = np.frombuffer(data, dtype="<u8", count=n, offset=k)
        for i in np.nonzero(np.isin(words, keys))[0]:
            at = k + 8 * int(i)
            if data[at:at + WINDOW] in windows:
                hits.add(data[at:at + WINDOW])
    return len(hits)


class Finder:
    """A file read for the firmware, a zip's member or the notes before any zip is made (v698, out of read_zip as it
    stood): a firmware file's name or size, any of the images' windows, any of the strings"""

    def __init__(self, images: dict[str, bytes], sizes: set[int]) -> None:
        self.windows = {img: windows_of(data, seed) for seed, (img, data) in enumerate(images.items())}
        self.keys = {img: np.array([np.frombuffer(w[:8], dtype="<u8")[0] for w in ws])
                     for img, ws in self.windows.items()}
        self.sizes = sizes

    def misses(self, name: str, short: str, data: bytes) -> list[str]:
        out = []
        if FIRMWARE_NAMES.search(name) or len(data) in self.sizes:
            out.append(f"{short} named or sized as firmware ({len(data)} bytes)")
        for img, ws in self.windows.items():
            if (n := windows_in(data, ws, self.keys[img])) > 0:
                out.append(f"{short} holds {n} of {img}'s windows")
        for s in STRINGS:
            if s in data:
                out.append(f"{short} holds the firmware's string {s!r}")
        return out


def mac_slices(data: bytes) -> list[str]:
    """Each slice of a universal Mach-O: its architecture and minimum macOS"""
    if struct.unpack_from(">I", data)[0] != 0xCAFEBABE:
        return ["not a universal binary"]
    out = []
    for n in range(struct.unpack_from(">I", data, 4)[0]):
        cpu, _, offset, _, _ = struct.unpack_from(">IiIII", data, 8 + 20 * n)
        ncmds = struct.unpack_from("<I", data, offset + 16)[0]
        at, minos = offset + 32, "?"
        for _ in range(ncmds):
            cmd, size = struct.unpack_from("<II", data, at)
            if cmd in (LC_BUILD_VERSION, LC_VERSION_MIN_MACOSX):
                v = struct.unpack_from("<I", data, at + (12 if cmd == LC_BUILD_VERSION else 8))[0]
                minos = f"{v >> 16}.{(v >> 8) & 0xFF}"
            at += size
        out.append(f"{CPU.get(cpu, hex(cpu))} minos {minos}")
    return out


def pe_kind(data: bytes) -> str:
    if data[:2] != b"MZ":
        return "not a PE file"
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        return "not a PE file"
    machine, = struct.unpack_from("<H", data, pe + 4)
    chars, = struct.unpack_from("<H", data, pe + 22)
    magic, = struct.unpack_from("<H", data, pe + 24)
    kind = "PE32+" if magic == 0x20B else "PE32"
    arch = "x86-64" if machine == 0x8664 else hex(machine)
    return f"{kind} {arch}{' DLL' if chars & 0x2000 else ''}"


def version_code(v: str) -> int:
    major, minor, patch = (int(x) for x in v.split("."))
    return (major << 16) | (minor << 8) | patch


def versions_of(name: str, data: bytes) -> list[str]:
    """The versions a bundle's Info.plist or moduleinfo.json gives"""
    if name.endswith("Info.plist"):
        p = plistlib.loads(data)
        out = [p.get("CFBundleShortVersionString", "?"), p.get("CFBundleVersion", "?")]
        out += [f"AU {c.get('version', '?')}" for c in p.get("AudioComponents", [])]
        return [str(v) for v in out]
    if name.endswith("moduleinfo.json"):
        return [str(json.loads(data).get("Version", "?"))]
    return []


def build_ids(data: bytes) -> set[str]:
    """Every build id a binary holds: a universal one holds one a slice"""
    return {b.decode(errors="replace") for b in BUILD_ID.findall(data)}


def binary_line(name: str, data: bytes) -> str | None:
    """A bundle's binary: what it's built for and its build id"""
    if "/Contents/MacOS/" in name:
        kind = ", ".join(mac_slices(data))
    elif "/Contents/x86_64-win/" in name:
        kind = pe_kind(data)
    else:
        return None
    return f"{kind}; build {', '.join(sorted(build_ids(data))) or 'none'}"


def read_zip(name: str, source: Path | IO[bytes], version: str, rev: str | None, finder: Finder,
             misses: list[str]) -> None:
    want = {version, str(version_code(version)), f"AU {version_code(version)}"}

    def miss(line: str) -> None:
        misses.append(f"{name}: {line}")
        print(f"MISS {name}: {line}")

    with zipfile.ZipFile(source) as z:
        members = [m for m in z.infolist() if not m.is_dir()]
        print(f"{name}: {len(members)} files")
        for m in members:
            data = z.read(m)
            short = m.filename.split("/", 1)[-1]
            for found in finder.misses(m.filename, short, data):
                miss(found)
            if line := binary_line(m.filename, data):
                print(f"  {short}: {line}")
                if build_ids(data) != {version}:   # v716: the release's version, as its header shows
                    miss(f"{short}'s build id is {', '.join(sorted(build_ids(data))) or 'none'}, not {version}")
            if vs := versions_of(m.filename, data):
                print(f"  {short}: version {', '.join(vs)}")
                for v in vs:
                    if v not in want:
                        miss(f"{short} says version {v}, not {version}")
            top = m.filename.split("/")[-1] if m.filename.count("/") <= 1 else None
            if top in DOCS and rev is not None:
                ours = subprocess.run(["git", "show", f"{rev}:{DOCS[top]}"], capture_output=True, check=True).stdout
                print(f"  {top}: {'as' if ours == data else 'NOT as'} {rev}'s {DOCS[top]}")
                if ours != data:
                    miss(f"{top} differs from {rev}'s {DOCS[top]}")


def selftest(images: dict[str, bytes]) -> int:
    """A zip made in memory with one window of the first image, one of the strings and a binary named by git (v716):
    all three must be seen, and a binary named by the version passed"""
    planted = sorted(windows_of(next(iter(images.values())), 0))[0]
    buf = io.BytesIO()
    binary = b"MZ" + b"\0" * 62 + b"V-Synth Emu build %s\0"
    with zipfile.ZipFile(buf, "w") as z:
        z.writestr("x/a.txt", b"\x01" * 1001 + planted + b"\x02" * 999)
        z.writestr("x/b.txt", b"..." + STRINGS[0] + b"...")
        z.writestr("x/Git.vst3/Contents/x86_64-win/Git.vst3", binary % b"v716 9e37697")
        z.writestr("x/Release.vst3/Contents/x86_64-win/Release.vst3", binary % b"0.0.1")
    misses: list[str] = []
    read_zip("selftest.zip", io.BytesIO(buf.getvalue()), "0.0.1", None, Finder(images, set()), misses)
    window = any("windows" in m for m in misses)
    string = any("string" in m for m in misses)
    builds = [m for m in misses if "build id" in m]
    build = len(builds) == 1 and "Git.vst3" in builds[0]
    ids = "seen, and the version's passed" if build else "NOT seen alone"
    print(f"selftest: the planted window {'seen' if window else 'NOT seen'}, "
          f"the string {'seen' if string else 'NOT seen'}, git's build id {ids}")
    return 0 if window and string and build else 1


def read_notes(paths: list[Path], finder: Finder) -> int:
    """--notes (v698): the release notes read as each zip's README.md will be, before any zip is made, so a firmware
    string in them is caught as the release is prepared (0.1.5's first draft had one, seen only in its zips). Each
    string planted in a text first, and each must be seen: the run can fail."""
    unseen = [s for s in STRINGS if not finder.misses("planted.md", "planted.md", b"... " + s + b" ...")]
    if unseen or not paths:
        print(f"release notes: {'no file given' if not paths else f'the planted {unseen!r} NOT seen'}")
        return 1
    misses = [m for p in paths for m in finder.misses(p.name, p.name, p.read_bytes())]
    for m in misses:
        print(f"MISS {m}")
    print(f"release notes: {', '.join(p.name for p in paths)}, {len(misses)} misses; the {len(STRINGS)} strings "
          f"(each planted first and seen), {WINDOWS_PER_IMAGE} windows of {WINDOW} bytes from each of "
          f"{len(finder.windows)} images")
    return 1 if misses else 0


def main() -> int:
    args = sys.argv[1:]
    firmware = Path(args[args.index("--firmware") + 1]) if "--firmware" in args else Path("firmware/unpacked")
    update = Path(args[args.index("--update") + 1]) if "--update" in args else UPDATE
    every = {}
    for path in [firmware / n for n in IMAGES + OTHER_IMAGES] + [update / n for n in PACKED]:
        with open(path, "rb") as f:
            every[path.name] = f.read()
    images = {n: every[n] for n in IMAGES}
    sizes = {len(d) for d in every.values()}
    for s in STRINGS:   # each must be there to be looked for
        if not any(s in d for d in every.values()):
            print(f"releasecheck: {s!r} is in none of the firmware files, so its search can't fail")
            return 1
    if "--selftest" in args:
        return selftest(images)
    finder = Finder(images, sizes)
    if "--notes" in args:
        return read_notes([Path(a) for a in args[args.index("--notes") + 1:] if not a.startswith("--")], finder)
    version = args[args.index("--version") + 1]
    rev = args[args.index("--rev") + 1]
    zips = [Path(a) for a in args if a.endswith(".zip")]
    if not zips:
        print("releasecheck: no zip given")
        return 1
    misses: list[str] = []
    for z in zips:
        read_zip(z.name, z, version, rev, finder, misses)
    print(f"releasecheck: {len(zips)} zips, {len(misses)} misses; {WINDOWS_PER_IMAGE} windows of {WINDOW} bytes "
          f"from each of {len(images)} images, {len(STRINGS)} strings, the names and sizes of {len(every)}")
    return 1 if misses else 0


if __name__ == "__main__":
    sys.exit(main())
