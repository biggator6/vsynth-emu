#!/usr/bin/env python3
"""winincludes.py [build dir]: each std:: name the plugin's files use, against the standard headers they include
themselves (v497).

The Mac's libc++ headers bring in more of the library than they must, and Microsoft's bring in other parts: a name
used without its own header compiles here and can fail there (the third Windows run, 46287306031: std::bit_cast with
no <bit>, HARDWARE_FIRMWARE.md {#windows-includes}). So for every plugin/ file the CMake build reaches (its sources,
from winiter.py's reader of the build folder, and the project headers they include), this takes the standard headers
the file reaches through its own includes and the project's headers, and JUCE's juce_StandardHeader.h list for a
JUCE header, never through a standard header's own includes; and each std:: name the file uses that a Windows build
reads (comments and strings out, XT_*_MAIN blocks and Mac or Linux branches out). A name's header is libc++'s own
word: the module map in Xcode's SDK names, for each internal header (__bit/bit_cast.h), the public header that owns
it (<bit>); C's names, the names several headers declare, and the rest are the tables below.

Each run first scans a planted file that uses std::bit_cast with <cstring> alone, which must be flagged, and the same
with <bit>, which must not. A name no table knows fails the run, so the tables grow rather than pass it.
"""
from __future__ import annotations

import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

import winiter

REPO = winiter.REPO
CONTAINERS = {"array", "deque", "forward_list", "list", "map", "set", "span", "string", "string_view",
              "unordered_map", "unordered_set", "vector", "regex"}
IOS = {"ios", "iostream", "istream", "ostream", "fstream", "sstream", "iomanip"}
# chrono's names through the headers whose own functions take its durations (sleep_for, wait_for, try_lock_for):
# every library includes its chrono core there, Microsoft's (__msvc_chrono.hpp) as libc++'s
CHRONO = {"chrono", "thread", "mutex", "future", "condition_variable", "shared_mutex"}
C_NAMES = {
    "cmath": "sqrt sin cos tan asin acos atan atan2 sinh cosh tanh exp exp2 expm1 log log2 log10 log1p pow fabs "
             "floor ceil round lround llround lrint llrint rint nearbyint trunc fmod remainder copysign hypot "
             "cbrt fma fmin fmax isnan isinf isfinite isnormal signbit frexp ldexp modf scalbn ilogb logb "
             "nextafter fpclassify erf erfc tgamma lgamma sqrtf floorf ceilf powf expf logf sinf cosf tanf "
             "fabsf fmodf roundf truncf lrintf exp2f log2f log10f atan2f nanf",
    "cstring": "memcpy memmove memset memcmp memchr strlen strcmp strncmp strcpy strncpy strcat strchr strrchr "
               "strstr strerror strtok strspn strcspn",
    "cstdio": "FILE fopen fclose fread fwrite fseek ftell fflush fprintf printf snprintf sprintf fputs fgets "
              "puts putchar fgetc fputc remove rename perror vsnprintf fscanf sscanf tmpfile rewind feof ferror "
              "setvbuf",
    "cstdlib": "getenv malloc calloc realloc free exit abort atexit strtol strtoul strtoll strtoull strtod "
               "strtof atoi atol atof qsort bsearch rand srand system div labs llabs _Exit",
    "cstdint": "int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t intptr_t uintptr_t intmax_t "
               "uintmax_t",
    "ctime": "time clock time_t clock_t difftime mktime localtime gmtime strftime",
    "cctype": "isdigit isalpha isspace toupper tolower isalnum isupper islower isxdigit isprint ispunct",
    "cfenv": "fegetround fesetround feclearexcept fetestexcept",
}
NAMED = {"make_unique": "memory", "make_shared": "memory", "async": "future", "future_status": "future",
         "launch": "future", "back_inserter": "iterator", "from_chars": "charconv", "to_chars": "charconv",
         "ifstream": "fstream", "ofstream": "fstream", "fstream": "fstream", "mt19937": "random",
         "nullopt": "optional", "numeric_limits": "limits", "tie": "tuple", "make_tuple": "tuple",
         "to_array": "array", "to_string": "string", "try_to_lock": "mutex", "is_invocable_v": "type_traits",
         "scoped_lock": "mutex",    # v710: scoped_lock's and setvbuf's names, which verify.sh --full met unknown
         "greater": "functional", "negate": "functional"}   # v722, v742
# The names the standard declares in several headers, and the ones the module map names otherwise
RANGE_ACCESS = "size ssize begin end cbegin cend rbegin rend crbegin crend data empty"
SEVERAL = {n: {"iterator"} | CONTAINERS for n in RANGE_ACCESS.split()}
SEVERAL.update({n: IOS for n in "ios ios_base streamoff streamsize".split()})
SEVERAL.update({n: {"ratio", "chrono"} for n in "milli micro nano".split()})
SEVERAL.update({n: {h} for n, h in NAMED.items()})
SEVERAL.update({n: {h} for h, names in C_NAMES.items() for n in names.split()})
SEVERAL.update({
    "swap": {"utility", "algorithm"} | CONTAINERS | {"optional", "variant", "tuple", "memory", "functional"},
    "move": {"utility", "algorithm"}, "abs": {"cstdlib", "cmath"},
    "size_t": {"cstddef", "cstdio", "cstdlib", "cstring", "ctime", "cwchar"},
    "hash": {"functional", "string", "string_view", "optional", "variant", "memory", "thread", "bitset",
             "typeindex", "vector", "system_error"},
    "get": {"tuple", "utility", "array", "variant", "ranges"}, "tuple_size": {"tuple", "utility", "array", "ranges"},
    "initializer_list": {"initializer_list"} | CONTAINERS, "pair": {"utility", "map", "unordered_map"},
    "make_pair": {"utility", "map", "unordered_map"}, "erase_if": CONTAINERS,
})
NAMESPACES = {"chrono": CHRONO, "numbers": {"numbers"}, "filesystem": {"filesystem"}, "this_thread": {"thread"},
              "placeholders": {"functional"}, "views": {"ranges"}, "execution": {"execution"}}
CORE_PUBLIC = {"utility_core": "utility", "math": "cmath"}   # std_core's modules, by the public header that owns them
NOT_WINDOWS = re.compile(r"\b\w+_MAIN\b|JUCE_MAC|JUCE_IOS|JUCE_LINUX|JUCE_ANDROID|__APPLE__|__linux__")
WINDOWS = re.compile(r"\b_WIN32\b|JUCE_WINDOWS|_MSC_VER")
PLANT = "#include <{}>\nunsigned bits(float x) {{ return std::bit_cast<unsigned>(x); }}\n"


def module_owners() -> tuple[dict[str, set[str]], set[str]]:
    """Each libc++ internal header's stem -> the public headers that own it, from the SDK's module map; and the
    public headers."""
    sdk = subprocess.run(["xcrun", "--show-sdk-path"], capture_output=True, text=True, check=True).stdout.strip()
    text = Path(sdk, "usr/include/c++/v1/module.modulemap").read_text()
    owners: dict[str, set[str]] = defaultdict(set)
    stack: list[str] = []
    for line in text.splitlines():
        s = line.split("//")[0].strip()
        m = re.match(r"module (\w+)", s)
        if m and "{" in s:
            stack.append(m.group(1))
        h = re.search(r'header "([^"]+)"', s)
        if h and len(stack) >= 2 and stack[0] in ("std", "std_core") and stack[1] != "fwd":
            owners[Path(h.group(1)).stem].add(CORE_PUBLIC.get(stack[1], stack[1]))
        for _ in range(s.count("}")):
            stack.pop()
    publics = set(re.findall(r'header "(\w+)"', text)) | {o for s in owners.values() for o in s}
    return owners, publics


def windows_lines(text: str) -> str:
    """The lines a Windows build reads: XT_*_MAIN blocks and Mac or Linux branches out, a Windows branch in, both
    branches of any other condition in."""
    keep, stack = [], []   # each open #if: (this branch read, the other branch read)
    for line in text.splitlines():
        d = re.match(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)", line)
        if not d:
            if all(on for on, _ in stack):
                keep.append(line)
            continue
        kind, cond = d.group(1), d.group(2)
        if kind in ("ifdef", "ifndef", "if"):
            negated = kind == "ifndef" or "!" in cond
            value = negated if NOT_WINDOWS.search(cond) else (not negated) if WINDOWS.search(cond) else None
            stack.append((value is not False, value is not True))
        elif kind == "else" and stack:
            stack[-1] = (stack[-1][1], stack[-1][1])
        elif kind == "endif" and stack:
            stack.pop()
    return "\n".join(keep)


def code_only(text: str) -> str:
    """Comments and string and character literals out."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    text = re.sub(r'R"(\w*)\(.*?\)\1"', '""', text, flags=re.S)
    text = re.sub(r'"(?:\\.|[^"\\\n])*"', '""', text)
    return re.sub(r"'(?:\\.|[^'\\\n])'", "''", text)


def owners_of(name: str, owners: dict[str, set[str]], publics: set[str]) -> set[str]:
    """The standard headers that declare std::<name>; none when no table knows it."""
    parts = name.split("::")
    if parts[0] == "ranges":
        return (owners.get("ranges_" + parts[1], set()) if len(parts) > 1 else set()) | {"ranges"}
    if parts[0] in NAMESPACES:
        return NAMESPACES[parts[0]]
    n = parts[0]
    if n in SEVERAL:
        return SEVERAL[n]
    if n.startswith("memory_order"):
        return {"atomic"}
    if re.search(r"_[tv]$", n) and n[:-2] in owners:
        n = n[:-2]
    return set(owners.get(n, set())) | ({n} if n in publics else set())


def resolve(inc: str, here: Path) -> Path | None:
    for base in (here.parent, REPO / "plugin/Source", REPO / "plugin/Tests", REPO / "build/plugin/generated"):
        p = (base / inc).resolve()
        if p.exists():
            return p
    return None


def read_files(roots: set[Path], juce_std: set[str]) -> dict[Path, tuple[set[str], list[Path], set[str]]]:
    """Each file the roots reach: the standard headers it includes, the project headers it includes, its std:: names."""
    info: dict[Path, tuple[set[str], list[Path], set[str]]] = {}
    todo = list(roots)
    while todo:
        f = todo.pop()
        if f in info:
            continue
        text = windows_lines(f.read_text(errors="replace"))
        std, local = set(), []
        for kind, inc in re.findall(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', text, re.M):
            p = resolve(inc, f) if kind == '"' else None
            if inc.startswith("juce_") or inc == "JuceHeader.h" or (p is not None and "JUCE" in p.parts):
                std |= juce_std
            elif p is None:
                std.add(inc)
            else:
                local.append(p)
                todo.append(p)
        info[f] = (std, local, set(re.findall(r"\bstd::((?:\w+::)*\w+)", code_only(text))))
    return info


def reached(f: Path, info, seen: set[Path]) -> set[str]:
    """The standard headers f reaches through its own includes and the project headers'."""
    if f in seen:
        return set()
    seen.add(f)
    std, local, _ = info[f]
    out = set(std)
    for p in local:
        out |= reached(p, info, seen)
    return out


def check(roots: set[Path]):
    """(files read, {file: [(name, its headers)]} for the names whose header the file doesn't reach,
    {name no table knows: files})"""
    owners, publics = module_owners()
    juce_std = set(re.findall(r"^#include <(\w+)>",
                              (REPO / "JUCE/modules/juce_core/system/juce_StandardHeader.h").read_text(), re.M))
    info = read_files(roots, juce_std)
    missing, unknown = defaultdict(list), defaultdict(set)
    for f, (_, _, names) in info.items():
        headers = reached(f, info, set())
        for n in sorted(names):
            o = owners_of(n, owners, publics)
            if not o:
                unknown[n].add(f)
            elif not o & headers:
                missing[f].append((n, sorted(o)))
    return info, missing, unknown


def include_plant_flagged() -> bool:
    """bit_cast with <cstring> alone is flagged, with <bit> it isn't."""
    def flags_the_plant(plant: Path, clean: Path) -> bool:
        _, missing, unknown = check({plant, clean})
        return plant in missing and clean not in missing and not unknown
    return winiter.planted(PLANT, "cstring", "bit", flags_the_plant)


def shown_path(f: Path) -> str:
    """A file as the report shows it: from the checkout when it's in it."""
    return str(f.relative_to(REPO)) if f.is_relative_to(REPO) else str(f)


def main() -> int:
    build = Path(sys.argv[1]) if len(sys.argv) > 1 else REPO / "build/plugin"
    jobs, _ = winiter.build_sources(build)
    if not jobs:
        print(f"winincludes: FAILED, no plugin/ sources in {build}'s targets")
        return 1
    if not include_plant_flagged():
        print("winincludes: FAILED, the planted std::bit_cast without <bit> isn't flagged")
        return 1
    info, missing, unknown = check({Path(s) for s in jobs})
    for n, files in sorted(unknown.items()):
        print(f"winincludes: no table knows std::{n} (in {', '.join(sorted(shown_path(f) for f in files))})")
    for f in sorted(missing, key=shown_path):
        uses = ", ".join(f"std::{n} without <{'>|<'.join(o)}>" for n, o in missing[f])
        print(f"winincludes: {shown_path(f)}: {uses}")
    if missing or unknown:
        print(f"winincludes: FAILED, {len(missing)} of {len(info)} files use a std:: name without its header, "
              f"{len(unknown)} names no table knows")
        return 1
    print(f"windows includes: {len(info)} of {len(info)} files ({len(jobs)} sources) include each std:: name's own "
          f"header, the planted bit_cast without <bit> flagged")
    return 0


if __name__ == "__main__":
    sys.exit(main())
