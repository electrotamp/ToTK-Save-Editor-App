#!/usr/bin/env python3
"""Checks that a release is safe to publish. Run it before every release.

    python scripts/release_check.py [--also FILE ...] [--source-only]

Reads every file git would publish, the built NRO (its romfs is stored
uncompressed, so bundled files are covered too), commits that are not public
yet, and any extra files such as draft notes or a log from the console. Looks
for personal details, private addresses, secrets, picture metadata, save files
and a version that doesn't match. Then runs code_check.py for unused code, work
notes and other leftovers.

Exit code 0 means nothing was found. Private words are taken from this
computer (account, computer and folder names, git identity) and from the
git-ignored file scripts/release_check_private.txt, one per line, so none of
them are written here. That file has to exist, even if it is empty. Known-good hits go in
scripts/release_check_allow.txt as: path<TAB>text on the line<TAB>reason
"""
import argparse
import os
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import code_check  # noqa: E402

NRO = ROOT / "build-switch" / "totk_save_editor.nro"
BOREALIS = ROOT / "lib" / "borealis"
BOREALIS_PATCH = ROOT / "scripts" / "borealis.patch"

RULES = [
    ("personal path", r"[A-Za-z]:[\\/]+Users[\\/]+[^\\/\s\"'<>|]+|/(?:c/Users|home|Users)/[A-Za-z][\w.-]+"),
    ("local project path", r"\b[D-Z]:[\\/]+[A-Za-z][\w .-]*[\\/]|(?<![\w/.])/[d-z]/[A-Za-z][\w.-]+/"),
    ("private address", r"(?<![\d.])(?:192\.168|10\.\d{1,3}|172\.(?:1[6-9]|2\d|3[01]))\.\d{1,3}\.\d{1,3}(?![\d.])"),
    ("email address", r"[A-Za-z0-9][A-Za-z0-9._%+-]*@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.(?<!noreply\.github\.)(?:com|net|org|io|dev|me|co|gg|edu|gov)\b"),
    ("console serial", r"\b(?:XA[WJEKC]|XK[WJE]|XT[WJE]|HA[WCE]|HE[WJ])\d{10,11}\b"),
    ("secret", r"-----BEGIN [A-Z ]*PRIVATE KEY-----|\bgh[pousr]_[A-Za-z0-9]{30,}|\bgithub_pat_\w{30,}|\bAKIA[0-9A-Z]{16}\b"
               r"|\bsk-[A-Za-z0-9_-]{24,}|(?i:\b(?:password|passwd|api[_-]?key|client[_-]?secret|access[_-]?token)\b\s*[:=]\s*[\"'][^\"'\s]{6,}[\"'])"),
    ("log line that may name a person or console", r"TOTK_LOG\(.*(?i:nickname|accountuid|\buid\b|serial)"),
]
FORBIDDEN_FILE = re.compile(
    r"(?i)(?:\.(?:sav|cai|log|keys|pem|pfx|p12|key|env|nsp|xci|nca|elf|nro|bak|zip|7z)$|(?:^|/)HANDOFF\.md$)")
TEXT_LIMIT = 200


def git(*args, cwd=ROOT):
    return subprocess.run(["git", *args], cwd=cwd, capture_output=True, check=True).stdout.decode("utf-8", "replace")


def private_words():
    words = {os.environ.get(k, "") for k in ("USERNAME", "USER", "COMPUTERNAME", "HOSTNAME")} | {Path.home().name}
    for key in ("user.email", "user.name"):
        try:
            value = git("config", key).strip()
        except subprocess.CalledProcessError:
            continue
        if not value.endswith("@users.noreply.github.com"):
            words |= {value, value.split("@")[0]}
    extra = ROOT / "scripts" / "release_check_private.txt"
    if not extra.exists():
        sys.exit(f"{extra} is missing. Create it with one private word per line.")
    words |= {line.strip() for line in extra.read_text(encoding="utf8").splitlines()}
    # The name the project is published under is public.
    remote = git("remote", "get-url", "origin")
    words = {w for w in words if len(w) >= 3 and w.lower() not in {"root", "user", "admin", "runner"}
             and f"/{w.lower()}/" not in remote.lower()}
    return sorted(words)


def rules():
    words = private_words()
    found = [(name, re.compile(pattern)) for name, pattern in RULES]
    if words:
        found.append(("private word", re.compile(r"(?i)(?<![A-Za-z0-9])(?:" + "|".join(map(re.escape, words)) + r")(?![A-Za-z0-9])")))
    return found


def allowed():
    path = ROOT / "scripts" / "release_check_allow.txt"
    rows = []
    for line in path.read_text(encoding="utf8").splitlines() if path.exists() else []:
        if line.strip() and not line.startswith("#"):
            name, text, reason = line.split("\t", 2)
            assert reason.strip(), f"no reason given: {line}"
            rows.append((name, text))
    return rows


def image_metadata(data):
    """Names of metadata blocks that can hold a name, place, date or prompt."""
    if data.startswith(b"\x89PNG"):
        at, found = 8, []
        while at + 8 <= len(data):
            size, kind = struct.unpack(">I4s", data[at:at + 8])
            if kind in (b"tEXt", b"zTXt", b"iTXt", b"eXIf", b"caBX"):
                key = data[at + 8:at + 8 + min(size, 60)].split(b"\0")[0].decode("latin1")
                if key != "Software":
                    found.append(f"{kind.decode()} {key}")
            at += 12 + size
        return found
    if data.startswith(b"\xff\xd8"):
        return [n for n, mark in (("Exif", b"Exif\0\0"), ("XMP", b"http://ns.adobe.com/xap"), ("Photoshop", b"Photoshop 3.0"))
                if mark in data[:200000]]
    return []


def main():
    options = argparse.ArgumentParser()
    options.add_argument("--also", nargs="*", default=[], type=Path)
    options.add_argument("--source-only", action="store_true", help="skip the built NRO")
    options = options.parse_args()
    checks, allow, problems, used = rules(), allowed(), [], set()

    def scan(name, text):
        for number, line in enumerate(text.splitlines(), 1):
            for kind, pattern in checks:
                for hit in pattern.finditer(line):
                    row = next((r for r in allow if r[0] == name and r[1] in line), None)
                    if row:
                        used.add(row)
                        continue
                    start = max(0, hit.start() - 50)
                    problems.append(f"{name}:{number}: {kind}: {line[start:start + TEXT_LIMIT].strip()}")

    files = sorted(set(git("ls-files", "-z", "--cached", "--others", "--exclude-standard").split("\0")) - {""})
    count = 0
    for name in files:
        path = ROOT / name
        if not path.is_file():
            continue
        count += 1
        if FORBIDDEN_FILE.search(name) and not any(r[0] == name for r in allow):
            problems.append(f"{name}: this kind of file must not be published")
        used |= {r for r in allow if r[0] == name and FORBIDDEN_FILE.search(name)}
        data = path.read_bytes()
        for block in image_metadata(data):
            if any(r[0] == name for r in allow):
                used |= {r for r in allow if r[0] == name}
            else:
                problems.append(f"{name}: picture metadata: {block}")
        if b"\0" not in data[:8000] and name != "scripts/release_check_allow.txt":
            scan(name, data.decode("utf8", "replace"))
        scan("(file name)", name)

    for path in options.also:
        scan(str(path), path.read_text(encoding="utf8"))

    # Commits that would become public with the next push.
    scan("(commit)", git("log", "HEAD", "--not", "--remotes=origin", "--format=%an <%ae>%n%cn <%ce>%n%B"))

    version = re.search(r"project\(\w+ VERSION ([\d.]+)\)", (ROOT / "CMakeLists.txt").read_text(encoding="utf8")).group(1)
    if not re.search(rf"^## v{re.escape(version)}\s*$", (ROOT / "CHANGELOG.md").read_text(encoding="utf8"), re.M):
        problems.append(f"CHANGELOG.md: no section for v{version}")

    if BOREALIS_PATCH.exists() and (BOREALIS / ".git").exists():
        wanted = BOREALIS_PATCH.read_text(encoding="utf8").replace("\r\n", "\n")
        if git("diff", "--", "library", cwd=BOREALIS).replace("\r\n", "\n") != wanted:
            problems.append("scripts/borealis.patch: does not match the changes in lib/borealis")

    if not options.source_only:
        if not NRO.exists():
            problems.append(f"{NRO.name}: not built")
        else:
            data = NRO.read_bytes()
            newest = max((ROOT / n for n in files if n.startswith(("source/", "include/", "resources/")) and (ROOT / n).is_file()),
                         key=lambda p: p.stat().st_mtime)
            if newest.stat().st_mtime > NRO.stat().st_mtime:
                problems.append(f"{NRO.name}: older than {newest.relative_to(ROOT).as_posix()}, so build it again")
            if version.encode() + b"\0" not in data:
                problems.append(f"{NRO.name}: does not contain version {version}")
            text = "\n".join(m.group().decode("ascii") for m in re.finditer(rb"[\x20-\x7e]{6,}", data))
            scan("(nro)", text)

    problems += code_check.run(built=not options.source_only)

    for row in allow:
        if row not in used and not (options.source_only and row[0] == "(nro)"):
            problems.append(f"scripts/release_check_allow.txt: no longer needed: {row[0]} / {row[1]}")

    unique = list(dict.fromkeys(problems))
    for line in unique:
        print(line)
    print(f"\nv{version}: {count} files{'' if options.source_only else ', the NRO'}"
          f"{f', {len(options.also)} extra file(s)' if options.also else ''} checked, {len(unique)} problem(s)")
    return 1 if unique else 0


if __name__ == "__main__":
    sys.exit(main())
