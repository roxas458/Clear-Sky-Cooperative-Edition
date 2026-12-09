"""Restore checked-in native engine files and validate the active CSCE source tree."""
import argparse
import ast
import hashlib
import json
from pathlib import Path, PurePosixPath
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent.parent
UPSTREAM = ROOT / "upstream"
NATIVE = ROOT / "engine/openxray"
DOC = ROOT / "docs/migration"
PIN = "e973013044fd9afcfa4eb214a811988d14b71a0d"
BASE = "f7e53f690f4fa085dd1e113a08d8abecb8d53ce2"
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

def active_name(name):
    mapping = json.loads((DOC / "csce-path-map.json").read_text(encoding="utf-8"))
    return mapping.get(name, name)

def engine_name(name):
    return active_name("upstream/" + name).removeprefix("upstream/")

def restore():
    data = read_snapshot()
    engine_head()
    for name in data["engine_files"]:
        require_file(NATIVE / rel(engine_name(name)))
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
    # The import manifest is historical provenance, not a mutable build list.
    # These two legacy generator inputs are intentionally retired from main.
    retired = {"ci/beta_audit.py", "ci/cst_lobby_api.inc"}
    for name in data["required_files"]:
        if name not in retired:
            require_file(ROOT / rel(active_name(name)))
    for folder in DIRS:
        if not any(files_in(ROOT / folder)):
            raise RuntimeError("Empty source directory: " + folder)
    for name in FILES:
        require_file(ROOT / name)
    for name in data["engine_files"]:
        require_file(NATIVE / rel(engine_name(name)))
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

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("restore", "validate"))
    args = parser.parse_args()
    {"restore": restore, "validate": validate}[args.action]()
