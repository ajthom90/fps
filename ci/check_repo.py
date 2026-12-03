#!/usr/bin/env python3
"""Cheap repository checks that need no engine. Run from the repo root:

    python3 ci/check_repo.py

Exits non-zero and prints one line per problem. CI runs this on every pull
request on a GitHub-hosted runner (.github/workflows/checks.yml).
"""

import json
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
UPROJECT = "Stormglass.uproject"

# Module layering (DESIGN.md §3.1): SGUI, SGAudio -> SGGameplay -> SGNet/SGOnline -> SGCore.
# A module may only depend on modules with a strictly lower rank, so SGNet and
# SGOnline can't depend on each other. Add new SG* modules here.
LAYERS = {
    "SGCore": 0,
    "SGNet": 1,
    "SGOnline": 1,
    "SGGameplay": 2,
    "SGAI": 3,
    "SGUI": 3,
    "SGAudio": 3,
}

# Tracked paths that must never be committed (build products, engine source).
FORBIDDEN_PREFIXES = (
    "Binaries/", "Intermediate/", "Saved/", "DerivedDataCache/", "Engine/",
)
FORBIDDEN_PATTERNS = (
    re.compile(r"^(Plugins|Platforms)/.*/(Binaries|Intermediate)/"),
)

# A non-LFS tracked file bigger than this is almost certainly a mistake.
MAX_PLAIN_BYTES = 2 * 1024 * 1024

LFS_POINTER_PREFIX = b"version https://git-lfs.github.com/spec/v1"

problems = []


def fail(msg):
    problems.append(msg)


def git(*args):
    return subprocess.run(
        ["git", *args], cwd=ROOT, check=True, capture_output=True
    ).stdout


def tracked_files():
    """Map each tracked path to its blob id in the index.

    Checks read blobs from the index, not the working tree, so results are the
    same on a CI checkout (LFS pointers) and on a workstation with real assets.
    """
    files = {}
    for entry in git("ls-files", "-s", "-z").split(b"\0"):
        if not entry:
            continue
        meta, path = entry.split(b"\t", 1)
        mode, oid, _stage = meta.split()
        if mode in (b"100644", b"100755"):
            files[path.decode("utf-8", "replace")] = oid.decode()
    return files


def read_blobs(oids):
    """Return {oid: bytes} for the given blob ids, in one git call."""
    oids = list(dict.fromkeys(oids))
    if not oids:
        return {}
    out = subprocess.run(
        ["git", "cat-file", "--batch"], cwd=ROOT, check=True, capture_output=True,
        input="".join(o + "\n" for o in oids).encode(),
    ).stdout
    blobs, pos = {}, 0
    for oid in oids:
        header_end = out.index(b"\n", pos)
        _oid, _type, size = out[pos:header_end].split()
        start = header_end + 1
        blobs[oid] = out[start:start + int(size)]
        pos = start + int(size) + 1
    return blobs


def blob_sizes(oids):
    oids = list(dict.fromkeys(oids))
    if not oids:
        return {}
    out = subprocess.run(
        ["git", "cat-file", "--batch-check"], cwd=ROOT, check=True, capture_output=True,
        input="".join(o + "\n" for o in oids).encode(),
    ).stdout.decode().splitlines()
    return {line.split()[0]: int(line.split()[2]) for line in out}


def check_paths(files):
    for path in files:
        if path.startswith(FORBIDDEN_PREFIXES) or any(p.search(path) for p in FORBIDDEN_PATTERNS):
            fail(f"{path}: build products and engine files must not be committed")


def check_lfs_and_sizes(files):
    # One git call for every file's 'filter' attribute.
    out = subprocess.run(
        ["git", "check-attr", "-z", "--stdin", "filter"],
        cwd=ROOT, check=True, capture_output=True,
        input="\0".join(files).encode() + b"\0",
    ).stdout.decode().split("\0")
    lfs = {out[i] for i in range(0, len(out) - 2, 3) if out[i + 2] == "lfs"}

    sizes = blob_sizes(files.values())
    pointers = read_blobs(files[p] for p in files if p in lfs)
    for path, oid in files.items():
        if path in lfs:
            # What's committed for an LFS-tracked file must be a pointer.
            if not pointers[oid].startswith(LFS_POINTER_PREFIX):
                fail(f"{path}: matches an LFS pattern in .gitattributes but was committed "
                         "without LFS (run `git lfs install`, then `git rm --cached` and re-add it)")
        elif sizes[oid] > MAX_PLAIN_BYTES:
            fail(f"{path}: {sizes[oid] // 1024} KB committed outside LFS; add its type to .gitattributes")


def check_text(files):
    conflict = re.compile(rb"^(<<<<<<< |>>>>>>> )", re.M)
    text = {p: o for p, o in files.items()
            if p.endswith((".cpp", ".h", ".cs", ".ini", ".uproject", ".uplugin",
                           ".json", ".md", ".py", ".sh", ".yml", ".yaml"))}
    blobs = read_blobs(text.values())
    for path, oid in text.items():
        data = blobs[oid]
        if b"\r\n" in data:
            fail(f"{path}: CRLF line endings (.gitattributes wants LF)")
        if conflict.search(data):
            fail(f"{path}: contains a merge conflict marker")


def pinned_engine_id():
    with open(os.path.join(ROOT, "docs", "ENGINE.md"), encoding="utf-8") as fh:
        m = re.search(r"^\|\s*Engine ID\s*\|\s*`(\{[0-9A-Fa-f-]{36}\})`", fh.read(), re.M)
    if not m:
        fail("docs/ENGINE.md: can't find the `Engine ID` row in the pin table")
        return None
    return m.group(1)


def strip_comments(text):
    return re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.S)


def strings_in(text):
    return re.findall(r'"([A-Za-z0-9_]+)"', text)


def check_project():
    try:
        with open(os.path.join(ROOT, UPROJECT), encoding="utf-8") as fh:
            proj = json.load(fh)
    except (OSError, ValueError) as e:
        fail(f"{UPROJECT}: not valid JSON ({e})")
        return

    want = pinned_engine_id()
    got = proj.get("EngineAssociation")
    if want and got != want:
        fail(f"{UPROJECT}: EngineAssociation is {got!r}, but docs/ENGINE.md pins {want!r}. "
             "Linux tooling rewrites this field; don't commit that change.")

    modules = {m["Name"]: m.get("Type", "") for m in proj.get("Modules", [])}
    client_only = {n for n, t in modules.items() if t in ("ClientOnly", "ClientOnlyNoCommandlet")}

    src = os.path.join(ROOT, "Source")
    on_disk = {d for d in os.listdir(src)
               if os.path.isfile(os.path.join(src, d, f"{d}.Build.cs"))}
    for name in sorted(on_disk - modules.keys()):
        fail(f"Source/{name}: module has a Build.cs but isn't listed in {UPROJECT}")
    for name in sorted(modules.keys() - on_disk):
        fail(f"{UPROJECT}: module {name} has no Source/{name}/{name}.Build.cs")

    # Layering between our own modules.
    for name in sorted(on_disk):
        if name not in LAYERS:
            fail(f"Source/{name}: new module; add it to LAYERS in ci/check_repo.py")
            continue
        with open(os.path.join(src, name, f"{name}.Build.cs"), encoding="utf-8") as fh:
            text = strip_comments(fh.read())
        for dep in sorted(set(strings_in(text)) & on_disk - {name}):
            if dep in LAYERS and LAYERS[dep] >= LAYERS[name]:
                fail(f"Source/{name}/{name}.Build.cs: depends on {dep}, which is not below it "
                     "(layering is SGUI -> SGGameplay -> SGNet/SGOnline -> SGCore)")

    # Targets: every module they name exists; Server never includes client-only modules.
    for fname in sorted(os.listdir(src)):
        if not fname.endswith(".Target.cs"):
            continue
        with open(os.path.join(src, fname), encoding="utf-8") as fh:
            text = strip_comments(fh.read())
        named = set()
        for args in re.findall(r"ExtraModuleNames\.Add(?:Range)?\((.*?)\);", text, re.S):
            named |= set(strings_in(args))
        for dep in sorted(named - modules.keys()):
            fail(f"Source/{fname}: names module {dep}, which isn't in {UPROJECT}")
        if "TargetType.Server" in text:
            for dep in sorted(named & client_only):
                fail(f"Source/{fname}: server target includes client-only module {dep}")


def check_markdown_links(files):
    link = re.compile(r"\]\(([^)\s]+)\)")
    for path in files:
        if not path.endswith(".md"):
            continue
        with open(os.path.join(ROOT, path), encoding="utf-8") as fh:
            text = re.sub(r"```.*?```", "", fh.read(), flags=re.S)
            text = re.sub(r"`[^`\n]*`", "", text)
        for target in link.findall(text):
            if re.match(r"^[a-z][a-z0-9+.-]*:", target, re.I) or target.startswith("#"):
                continue
            rel = target.split("#", 1)[0]
            if not rel:
                continue
            if rel.startswith("/"):
                resolved = os.path.join(ROOT, rel.lstrip("/"))
            else:
                resolved = os.path.normpath(os.path.join(ROOT, os.path.dirname(path), rel))
            if not os.path.exists(resolved):
                fail(f"{path}: broken link to {target}")


def check_shore_map():
    """Tidewall's shore map (a texture painted from the blockout) must be the one for the blockout
    as committed: Tools/tidewall/blockout.py puts an id in the JSON, Tools/art/make_textures.py writes
    the id of what it painted beside the texture."""
    blockout = os.path.join(ROOT, "Content", "Data", "Blockout", "Tidewall.json")
    stamp = os.path.join(ROOT, "Art", "Textures", "T_SG_TidewallShore.id")
    if not os.path.exists(blockout):
        return
    with open(blockout, encoding="utf-8") as fh:
        want = json.load(fh).get("shoreMap", {}).get("id")
    if not want:
        return
    have = open(stamp, encoding="utf-8").read().strip() if os.path.exists(stamp) else None
    if have != want:
        fail(f"Art/Textures/T_SG_TidewallShore.png is for another blockout (id {have}, Tidewall.json has {want}): "
             "run Tools/art/make_textures.py TidewallShore, then Tools/Editor/make_materials.py")


def main():
    files = tracked_files()
    check_paths(files)
    check_lfs_and_sizes(files)
    check_text(files)
    check_project()
    check_markdown_links(files)
    check_shore_map()
    if problems:
        for p in problems:
            # GitHub turns ::error:: lines into annotations; plain text elsewhere.
            print(f"::error::{p}" if os.environ.get("GITHUB_ACTIONS") else p)
        print(f"\n{len(problems)} problem(s) found.", file=sys.stderr)
        return 1
    print("Repo checks passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
