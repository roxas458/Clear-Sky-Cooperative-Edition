"""Materialize audited CST sources once; future builds use real source files.
The original legacy branch, pinned OpenXRay checkout and build stay intact.
"""
import argparse
import ast
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent.parent
UPSTREAM = ROOT / "upstream"
NATIVE = ROOT / "engine/openxray"
DOC = ROOT / "docs/migration"
PIN = "e973013044fd9afcfa4eb214a811988d14b71a0d"
BASE = "f7e53f690f4fa085dd1e113a08d8abecb8d53ce2"
BRANCH = "cst/native-source"
DIRS = ("src", "engine", "tests", "tools", "ci-runtime", "windows")
FILES = ("CMakeLists.txt", "alpha_config.json")
SNAPSHOT = DOC / "native-source-manifest.json"

def git(*args, cwd=ROOT):
    return subprocess.check_output(["git", *args], cwd=cwd)

def names(*args, cwd=ROOT):
    return [p.decode("utf-8") for p in git(*args, cwd=cwd).split(b"\0") if p]

def rel(name):
    p = PurePosixPath(name)
    if not name or p.is_absolute() or "\\" in name or ":" in name or any(
        part in (".", "..", ".git") for part in p.parts
    ):
        raise RuntimeError("Unsafe source path: " + name)
    return p

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def files_in(folder):
    if not folder.is_dir():
        raise RuntimeError("Missing source directory: " + str(folder))
    for p in sorted(folder.rglob("*")):
        if p.is_symlink():
            raise RuntimeError("Unexpected symlink: " + str(p))
        if p.is_file() and "__pycache__" not in p.parts and p.suffix not in (".pyc", ".pyo"):
            rel(p.relative_to(folder).as_posix())
            yield p

def engine_head():
    if git("rev-parse", "HEAD", cwd=UPSTREAM).decode().strip() != PIN:
        raise RuntimeError("Expected pinned OpenXRay checkout")

def require_file(p):
    if not p.is_file() or p.is_symlink():
        raise RuntimeError("Missing/nonregular source: " + str(p))
    return p

def read_snapshot():
    data = json.loads(require_file(SNAPSHOT).read_text(encoding="utf-8"))
    if data["openxray_commit"] != PIN or data["legacy_base"] != BASE:
        raise RuntimeError("Unexpected migration provenance")
    return data

def restore():
    data = read_snapshot()
    engine_head()
    for name in data["engine_files"]:
        require_file(NATIVE / rel(name))
    for path in files_in(NATIVE):
        dest = UPSTREAM / rel(path.relative_to(NATIVE).as_posix())
        dest.parent.mkdir(parents=True, exist_ok=True)
        if dest.is_symlink():
            raise RuntimeError("Refuse to replace symlink: " + str(dest))
        shutil.copyfile(path, dest)
    print("PASS restored directly tracked native engine files")

def validate():
    data = read_snapshot()
    engine_head()
    for name in data["required_files"]:
        require_file(ROOT / rel(name))
    for folder in DIRS:
        if not any(files_in(ROOT / folder)):
            raise RuntimeError("Empty source directory: " + folder)
    for name in FILES:
        require_file(ROOT / name)
    for name in data["engine_files"]:
        require_file(NATIVE / rel(name))
    for path in files_in(NATIVE):
        dest = UPSTREAM / rel(path.relative_to(NATIVE).as_posix())
        if digest(path) != digest(require_file(dest)):
            raise RuntimeError("Native source differs from checkout: " + str(path))
    for folder in (ROOT / "src", ROOT / "tests", ROOT / "tools", ROOT / "ci"):
        for path in files_in(folder):
            if path.suffix == ".py":
                ast.parse(path.read_text(encoding="utf-8-sig"), filename=str(path))
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    if "VERSION 0.79.0" not in cmake:
        raise RuntimeError("Unexpected distribution version during migration")
    print("PASS native source layout, engine copies, Python syntax and required files")

def publish():
    if os.environ.get("GITHUB_REF") != "refs/heads/" + BRANCH:
        raise RuntimeError("Publication allowed only on migration branch")
    head = git("rev-parse", "HEAD").decode().strip()
    if head != os.environ.get("GITHUB_SHA"):
        raise RuntimeError("Unexpected checkout")
    git("merge-base", "--is-ancestor", BASE, head)
    if SNAPSHOT.exists() or NATIVE.exists():
        raise RuntimeError("Native sources already materialized")
    engine_head()
    src_report = ROOT / "source-diagnostics/source-manifest.json"
    audit_report = ROOT / "source-diagnostics/beta-audit.json"
    manifest = json.loads(require_file(src_report).read_text(encoding="utf-8"))
    audit = json.loads(require_file(audit_report).read_text(encoding="utf-8"))
    if manifest["source_commit"] != head or manifest["openxray_commit"] != PIN or not audit["generated_source_audit_passed"] or audit["source_commit"] != head:
        raise RuntimeError("Missing successful legacy audit for this exact commit")
    if len(manifest["overlays"]) != 77:
        raise RuntimeError("Unexpected legacy overlay count")
    for name, expected in manifest["generated_files"].items():
        if digest(require_file(ROOT / rel(name))) != expected:
            raise RuntimeError("Source changed since audit: " + name)
    if names("diff", "--no-renames", "--name-only", "--diff-filter=D", "-z", "HEAD", cwd=UPSTREAM):
        raise RuntimeError("Upstream deletion requires an explicit migration review")
    modified = set(names("diff", "--no-renames", "--name-only", "-z", "HEAD", cwd=UPSTREAM))
    modified.update(names("ls-files", "--others", "--exclude-standard", "-z", cwd=UPSTREAM))
    tracked = set(names("ls-files", "-z", cwd=UPSTREAM))
    for name in manifest["generated_files"]:
        if name.startswith("upstream/"):
            path = name[len("upstream/"):]
            if path not in tracked:
                modified.add(path)
    if not modified or "src/xrGame/cst_engine_hook.hpp" not in modified:
        raise RuntimeError("Missing patched engine sources")
    # A submodule or ignored dependency must not be copied as a directory.
    for name in sorted(modified):
        source = require_file(UPSTREAM / rel(name))
        dest = NATIVE / rel(name)
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, dest)
        if digest(source) != digest(dest):
            raise RuntimeError("Engine source copy mismatch: " + name)
    DOC.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src_report, DOC / "legacy-source-manifest.json")
    shutil.copyfile(audit_report, DOC / "legacy-beta-audit.json")
    shutil.copyfile(require_file(UPSTREAM / "License.txt"), DOC / "OpenXRay-License.txt")
    source_paths = [p for folder in DIRS for p in files_in(ROOT / folder)]
    source_paths.extend(require_file(ROOT / name) for name in FILES)
    source_paths.extend(p for p in files_in(DOC) if p != SNAPSHOT)
    data = {
        "milestone": "0.79.6",
        "distribution_version": "0.79.0",
        "legacy_base": BASE,
        "generator_commit": head,
        "openxray_commit": PIN,
        "required_files": sorted(manifest["generated_files"]),
        "engine_files": sorted(modified),
        "imported_sha256": {p.relative_to(ROOT).as_posix(): digest(p) for p in source_paths},
        "compiled": False,
        "gameplay_validated": False,
    }
    SNAPSHOT.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    validate()
    readme = ROOT / "README.md"
    content = readme.read_text(encoding="utf-8")
    old = "Migration prepared; source snapshot not yet published."
    if content.count(old) != 1:
        raise RuntimeError("README migration status anchor missing")
    readme.write_text(content.replace(old, "Native C++ source snapshot imported; Windows and gameplay validation pending."), encoding="utf-8")
    source_paths.extend((SNAPSHOT, readme))
    staged = sorted({p.relative_to(ROOT).as_posix() for p in source_paths})
    # Explicit file allowlist. Never stage upstream/.git, user data, builds,
    # credentials, or the extracted archive tree. Use NUL-separated paths.
    payload = b"".join(s.encode("utf-8") + b"\0" for s in staged)
    subprocess.run(["git", "-c", "core.autocrlf=false", "add", "-f",
                    "--pathspec-from-file=-", "--pathspec-file-nul"],
                   cwd=ROOT, input=payload, check=True)
    for name, expected in data["imported_sha256"].items():
        if hashlib.sha256(git("show", ":" + name)).hexdigest() != expected:
            raise RuntimeError("Staged source bytes differ: " + name)
    actual = set(names("diff", "--cached", "--name-only", "-z"))
    if not actual.issubset(set(staged)):
        raise RuntimeError("Unexpected staged files")
    git("config", "user.name", "github-actions[bot]")
    git("config", "user.email", "41898282+github-actions[bot]@users.noreply.github.com")
    subprocess.run(["git", "commit", "-m", "CST 0.79.6: materialize audited native C++ sources"], cwd=ROOT, check=True)
    # No force push: a concurrent branch update must be reconciled manually.
    subprocess.run(["git", "push", "origin", "HEAD:refs/heads/" + BRANCH], cwd=ROOT, check=True)
    print(f"PASS published {len(source_paths)} source/document files, {len(modified)} engine replacements")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("publish", "restore", "validate"))
    args = parser.parse_args()
    {"publish": publish, "restore": restore, "validate": validate}[args.action]()
