#!/usr/bin/env python3
"""winiter.py [build dir]: the plugin's sources as Microsoft's STL takes one kind of thing (v496).

On the Mac, libc++'s std::array and std::string_view iterators are plain pointers; in Microsoft's STL, which the
Windows build compiles against (BUILD_WINDOWS.md), they are classes. So `const auto* x = std::ranges::find(arr, v)`
compiles here and fails there (the second Windows run, 46283113608, HARDWARE_FIRMWARE.md {#windows-iterators}).
libc++ makes them classes too with two of its own switches, so this checks every plugin/ source the CMake build
compiles, syntax only, by its own compile line in the build folder (default build/plugin, built first: a target's
build.make, make's variables from its flags.make) with those switches on.

Each run first compiles a planted line, `const auto*` on std::array's find, which must fail with the switches and
pass without them, and the same line with `const auto`, which must pass: a run that cannot see the fault fails.
A file's errors go to build/tools/winiter/; the run prints one line and fails as the check does.
"""
import concurrent.futures
import os
import re
import shlex
import subprocess
import sys
import tempfile
from collections.abc import Callable
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SWITCHES = ["-D_LIBCPP_ABI_USE_WRAP_ITER_IN_STD_ARRAY", "-D_LIBCPP_ABI_USE_WRAP_ITER_IN_STD_STRING_VIEW"]
PLANT = "#include <algorithm>\n#include <array>\nconstexpr std::array<int, 3> a {{ 1, 2, 3 }};\n" \
        "bool has(int v) {{ {} p = std::ranges::find(a, v); return p != a.end(); }}\n"
MAKE_VARS = ("CXX_DEFINES", "CXX_INCLUDES", "CXX_FLAGS")
OUTPUT_FLAGS = {"-MD": 0, "-MT": 1, "-MF": 1, "-o": 1, "-c": 1}   # each, and how many arguments it takes


def make_vars(target: Path) -> dict[str, str]:
    """A target's flags as flags.make holds them, still quoted for the shell."""
    text = (target / "flags.make").read_text()
    found = {name: re.search(rf"^{name} = (.*)$", text, re.M) for name in MAKE_VARS}
    return {name: m.group(1) if m else "" for name, m in found.items()}


def without_outputs(command: list[str]) -> list[str]:
    """A compile line with its dependency file, its object and its source taken out."""
    kept: list[str] = []
    skip = 0
    for arg in command:
        if skip:
            skip -= 1
        elif arg in OUTPUT_FLAGS:
            skip = OUTPUT_FLAGS[arg]
        else:
            kept.append(arg)
    return kept


def target_commands(target: Path) -> dict[str, list[str]]:
    """Each plugin/ source a target compiles, and its compile line from the target's build.make."""
    values = make_vars(target)
    source = re.compile(rf" -c ({re.escape(str(REPO))}/plugin/\S+\.cpp)$")
    commands: dict[str, list[str]] = {}
    for line in (target / "build.make").read_text().splitlines():
        m = source.search(line)
        if not (m and line.startswith("\t")):
            continue
        for name, value in values.items():
            line = line.replace(f"$({name})", value)
        if "$(" in line:
            sys.exit(f"winiter: a make variable this doesn't know in {target.name}'s line for {m.group(1)}")
        commands[m.group(1)] = without_outputs(shlex.split(line.strip()))
    return commands


def compiles(command: list[str], src: str, switches: list[str]) -> subprocess.CompletedProcess:
    return subprocess.run([*command, "-fsyntax-only", "-w", *switches, src], capture_output=True, text=True)


def planted(template: str, fault: str, right: str, seen: Callable[[Path, Path], bool]) -> bool:
    """A check's own plant: `template` written as plant.cpp with `fault` and as clean.cpp with `right`, in a folder of
    their own, and what `seen` says of the two (it must flag the plant and pass the clean). winincludes.py's too."""
    with tempfile.TemporaryDirectory() as d:
        plant, clean = Path(d, "plant.cpp"), Path(d, "clean.cpp")
        plant.write_text(template.format(fault))
        clean.write_text(template.format(right))
        return seen(plant, clean)


def planted_seen(command: list[str]) -> bool:
    """The planted line fails with the switches and passes without; the clean line passes with them."""
    return planted(PLANT, "const auto*", "const auto",
                   lambda plant, clean: compiles(command, str(plant), SWITCHES).returncode != 0
                   and compiles(command, str(plant), []).returncode == 0
                   and compiles(command, str(clean), SWITCHES).returncode == 0)


def build_sources(build: Path) -> tuple[dict[str, list[str]], set[str]]:
    """Every plugin/ source the build in `build` compiles, with its compile line (the first target's that compiles it),
    and the targets those lines came from. winincludes.py takes its files from here too."""
    listed = [Path(p) for p in (build / "CMakeFiles/TargetDirectories.txt").read_text().split()]
    targets = [t for t in listed if (t / "build.make").exists() and (t / "flags.make").exists()]
    jobs: dict[str, list[str]] = {}
    used = set()
    for t in targets:
        for src, command in target_commands(t).items():
            if src not in jobs:
                jobs[src] = command
                used.add(t.name)
    return jobs, used


def main() -> int:
    build = Path(sys.argv[1]) if len(sys.argv) > 1 else REPO / "build/plugin"
    jobs, used = build_sources(build)
    if not jobs:
        print(f"winiter: FAILED, no plugin/ sources in {build}'s targets")
        return 1
    if not planted_seen(next(iter(jobs.values()))):
        print("winiter: FAILED, the planted const auto* on std::array's find isn't refused with the switches on")
        return 1
    out = REPO / "build/tools/winiter"
    out.mkdir(parents=True, exist_ok=True)
    for old in out.glob("*.txt"):
        old.unlink()
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, (os.cpu_count() or 2) // 2)) as pool:
        runs = dict(zip(jobs, pool.map(lambda s: compiles(jobs[s], s, SWITCHES), jobs)))
    failed = sorted(s for s, r in runs.items() if r.returncode != 0)
    for src in failed:
        (out / (Path(src).name + ".txt")).write_text(runs[src].stdout + runs[src].stderr)
    if failed:
        print(f"winiter: FAILED, {len(failed)} of {len(jobs)} sources as Microsoft's STL takes std::array's and "
              f"std::string_view's iterators (their errors in {out}):")
        for src in failed:
            errors = [l for l in runs[src].stderr.splitlines() if "error:" in l]
            print(f"  {Path(src).relative_to(REPO)}: {errors[0] if errors else 'no error line'}")
        return 1
    print(f"windows iterators: {len(jobs)} of {len(jobs)} sources from {len(used)} targets as Microsoft's STL takes "
          f"them (std::array's and std::string_view's), the planted line refused")
    return 0


if __name__ == "__main__":
    sys.exit(main())
