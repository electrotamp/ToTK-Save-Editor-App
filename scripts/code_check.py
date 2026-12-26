#!/usr/bin/env python3
"""Finds leftovers that don't belong in a release. release_check.py runs it.

    python scripts/code_check.py

Looks for unused code and files, work notes in comments, developer leftovers,
references to files that don't exist, and formatting that differs from
.clang-format. It can't judge whether the code is clear, so read the changes
too; see "Reading the changes" in docs/RELEASING.md.
"""
import glob
import os
import re
import shutil
import subprocess
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build-switch"
CODE = (".cpp", ".hpp", ".c", ".h")
SCRIPTS = (".py", ".sh")
SWITCHES = {"TOTK_NXLINK_DEBUG", "TOTK_BUILD_ID", "__cplusplus"}

NOTES = [
    ("date", r"\b20\d\d-\d\d-\d\d\b"),
    ("unfinished work", r"\b(?:TODO|FIXME|HACK|XXX|WIP|TEMP|TEMPORARY)\b"),
    ("work note", r"(?i)project memory|hand-?off|confirmed (?:on|by|live|\d)|verified (?:on|by|live|\d)|explicit request"
                  r"|as requested|the user (?:asked|wants|said)|per (?:the )?user\b|git history|this session|previous(?:ly)? session"
                  r"|root cause|crash hunt|diagnostic only|real hardware|reverse-engineered"),
    ("history", r"(?i)\bold build\b|\blegacy fork\b|\bpre-atlas\b|\bno longer\b|\bused to (?:be|have|use|call|return)\b|\bthe old\b.*\b(?:code|activity|version of)"),
    ("dash used as punctuation", "[\u2013\u2014]"),
    ("decorative line", r"[-=*#~_]{8,}"),
]
COMMENT_LINES = 10
REPO_PATH = re.compile(r"(?<![\w./-])((?:scripts|docs|resources|source|include)/[\w./-]+\.[A-Za-z]\w*)")
TOP_LEVEL = {".clang-format", ".gitattributes", ".gitignore", ".gitmodules", "ATTRIBUTION.md", "CHANGELOG.md", "CMakeLists.txt",
             "LICENSE", "README.md", "docs", "include", "lib", "resources", "scripts", "source"}


def tracked():
    out = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
                         cwd=ROOT, capture_output=True, check=True).stdout.decode()
    return sorted(name for name in set(out.split("\0")) - {""} if (ROOT / name).is_file())


def comments(name, text):
    """(line number, text) of every comment, with neighbouring lines kept apart."""
    if name.endswith(SCRIPTS) or name == "CMakeLists.txt":
        return [(n, line.strip()[1:]) for n, line in enumerate(text.splitlines(), 1) if re.match(r"\s*#(?!!)", line)]
    token = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])\'|//[^\n]*|/\*.*?\*/', re.S)
    found = []
    for match in token.finditer(text):
        if match.group()[0] == "/":
            first = text.count("\n", 0, match.start()) + 1
            found += [(first + i, line) for i, line in enumerate(match.group().splitlines())]
    return found


def without_comments(text):
    return re.sub(r'("(?:\\.|[^"\\\n])*")|//[^\n]*|/\*.*?\*/', lambda m: m.group(1) or " ", text, flags=re.S)


def check_comments(name, text):
    problems, run, last = [], 0, -1
    for number, line in comments(name, text):
        for kind, pattern in NOTES:
            if re.search(pattern, line):
                problems.append(f"{name}:{number}: {kind} in a comment: {line.strip()[:120]}")
        if name.endswith(CODE) and re.search(r"(?:\)|=.*);\s*$|[{}]\s*$|^/+\s*(?:return\b.*;|#\s*(?:include|if|define)\b)", line):
            problems.append(f"{name}:{number}: commented-out code: {line.strip()[:120]}")
        run = run + 1 if number == last + 1 else 1
        last = number
        if run == COMMENT_LINES + 1:
            problems.append(f"{name}:{number}: comment longer than {COMMENT_LINES} lines")
    return problems


def check_unused(files, code):
    problems = []
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf8")
    everything = "\n".join(code.values())
    for name in code:
        if name.startswith("source/") and name.endswith((".cpp", ".c")) and name not in cmake:
            problems.append(f"{name}: not part of the build")
        if name.endswith((".hpp", ".h")):
            include = name.split("/", 1)[1]
            own = re.sub(r"\.h(pp)?$", "", include)
            users = [n for n, text in code.items() if f'#include "{include}"' in text]
            if not [n for n in users if not re.search(rf"/{re.escape(own)}\.(?:cpp|c)$", n)]:
                problems.append(f"{name}: only its own source file includes it")
    for name in files:
        if name.startswith("resources/data/") and Path(name).name not in everything:
            problems.append(f"{name}: the app never opens it")
        if name.split("/")[0] not in TOP_LEVEL:
            problems.append(f"{name}: unexpected file")
    return problems


def check_functions(code):
    """Functions the linker dropped and that nothing but their own declaration names."""
    cache, elf = BUILD / "CMakeCache.txt", BUILD / "totk_save_editor.elf"
    objects = BUILD / "CMakeFiles" / "totk_save_editor.dir" / "source"
    found = re.search(r"^CMAKE_NM:\w+=(.+)$", cache.read_text(encoding="utf8"), re.M) if cache.exists() else None
    if not found or not elf.exists():
        return ["code_check: needs a finished build to look for unused functions"]

    def symbols(*paths):
        out = subprocess.run([found.group(1).strip(), "-C", "--defined-only", *map(str, paths)], capture_output=True, text=True, check=True).stdout
        return {m.group(1) for m in re.finditer(r"^[0-9a-f]+ [TW] (.+)$", out, re.M)}

    words = Counter(re.findall(r"[A-Za-z_]\w*", "\n".join(re.sub(r'"(?:\\.|[^"\\\n])*"', '""', t) for t in code.values())))
    problems = []
    for symbol in sorted(symbols(*objects.rglob("*.o"), *objects.rglob("*.obj")) - symbols(elf)):
        match = re.match(r"totk::(?:[\w]+::)*(\w+)\(", symbol)
        if match and words[match.group(1)] <= 2:
            problems.append(f"unused function: {symbol[:120]}")
    return problems


def check_format(code):
    found = [os.environ.get("CLANG_FORMAT"), shutil.which("clang-format")]
    found += glob.glob(os.path.join(os.environ.get("LOCALAPPDATA", ""), "Microsoft/WinGet/Packages/*LLVM*/*/bin/clang-format.exe"))
    tool = next((path for path in found if path), None)
    if not tool:
        return ["code_check: clang-format was not found; install it or set CLANG_FORMAT"]
    out = subprocess.run([tool, "--dry-run", *code], cwd=ROOT, capture_output=True, text=True).stderr
    return [f"{name}: formatting differs from .clang-format"
            for name in sorted({m.group(1).replace("\\", "/") for m in re.finditer(r"^(\S+?):\d+:\d+: warning", out, re.M)})]


def run(built=True):
    files = tracked()
    texts = {n: (ROOT / n).read_text(encoding="utf8") for n in files
             if n.endswith(CODE + SCRIPTS + (".md",)) or n == "CMakeLists.txt"}
    raw = {n: t for n, t in texts.items() if n.endswith(CODE)}
    code = {n: without_comments(t) for n, t in raw.items()}

    problems = check_unused(files, code)
    for name, text in texts.items():
        if name.endswith(".md"):
            if name != "CHANGELOG.md":
                problems += [f"{name}:{n}: dash used as punctuation" for n, line in enumerate(text.splitlines(), 1)
                             if re.search("[\u2013\u2014]", line)]
        elif name != "scripts/code_check.py":
            problems += check_comments(name, text)
        for number, line in enumerate(text.splitlines(), 1):
            for path in REPO_PATH.findall(line):
                if not (ROOT / path).exists() and not path.startswith("scripts/release_check_private"):
                    problems.append(f"{name}:{number}: mentions a file that doesn't exist: {path}")
    for name, text in raw.items():
        for number, line in enumerate(text.splitlines(), 1):
            switch = re.match(r"\s*#\s*(?:if|ifdef|ifndef|elif)\s+(.*)", line)
            unknown = set(re.findall(r"[A-Za-z0-9_]\w*", switch.group(1).split("//")[0])) - SWITCHES - {"defined"} if switch else ()
            if unknown:
                problems.append(f"{name}:{number}: build switch that nobody sets: {line.strip()}")
            if re.search("\"[^\"]*[\u2013\u2014]", line):
                problems.append(f"{name}:{number}: dash used as punctuation: {line.strip()[:120]}")
    if built:
        problems += check_functions(code)
    problems += check_format(raw)
    return problems


if __name__ == "__main__":
    result = run()
    print("\n".join(result + [f"\n{len(result)} problem(s)"]))
    sys.exit(1 if result else 0)
