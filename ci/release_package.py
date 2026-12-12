"""Build a verified, experimental CST distribution from staged Windows binaries."""
import argparse
import hashlib
import json
import re
import stat
import struct
import zipfile
from pathlib import Path

VERSION = "0.79.0"
REQUIRED = (
    "csce_playtest.py", "PLAYTEST_RU.md",
    "gamedata/textures/cst/menu_fill.dds",
    "bin/xrEngine.exe", "bin/xrGame.dll",
    "bin/csce_bridge.dll", "bin/csce_server.exe", "bin/csce_client.exe",
    "bin/csce_launcher.exe", "bin/csce_coop_menu.exe", "CSCE_README.txt",
    "CSCE_0.79.0_README.txt", "COOPERATIVE_STABILIZATION_0745.md", "ENGINE_LIFECYCLE_0747.md", "NATIVE_SEAMLESS_TRANSITION_0748.md", "SHARED_NPC_BEHAVIOR_0749.md", "NATIVE_NPC_ANIMATION_0750.md", "NATIVE_NPC_ANIMATION_TRANSITIONS_0751.md", "NATIVE_NPC_ACTIVITY_0752.md", "NATIVE_NPC_ATTACHMENTS_0753.md", "NATIVE_NPC_AUDIO_0754.md", "UNIFIED_NPC_AUTHORITY_0760.md", "UNIFIED_NPC_STATE_MACHINE_0761.md", "UNIFIED_NPC_LIFECYCLE_0762.md", "NATIVE_CLEAR_SKY_MENU_0763.md", "NATIVE_MULTIPLAYER_LOBBY_0764.md", "NATIVE_MENU_REPAIR_0765.md", "NPC_BEHAVIOR_STABILIZATION_0766.md", "NATIVE_PLAYER_EQUIPMENT_FIX_0767.md", "SHARED_QUEST_EXECUTION_0768.md", "NPC_WORLD_STABILIZATION_0770.md", "STABILIZATION_RELEASE_0780.md", "CRASH_SAVE_RELOAD_0781.md", "ENGINE_PERFORMANCE_0782.md", "NETWORK_INTERPOLATION_0783.md", "PLAYER_ANIMATION_0784.md", "PLAYER_LIFECYCLE_0785.md", "NPC_MOVEMENT_0786.md", "NPC_ANIMATION_0787.md", "ALIFE_PERFORMANCE_0788.md", "MULTIPLAYER_STABILITY_0789.md", "PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md", "ALPHA_TEST_GUIDE.md", "OPENXRAY_COMMIT.txt",
    "VERIFY_CSCE.ps1", "ALPHA_MILESTONE.md", "SHARED_WORLD_GUIDE.md", "ARCHITECTURE_032.md", "DEDICATED_WORLD_033.md", "csce_world_probe.py", "NATIVE_COOPERATIVE_034.md", "UNIFIED_ALIFE_035.md", "COOPERATIVE_CAMPAIGN_036.md", "SHARED_SAVES_037.md", "COOPERATIVE_MENU_038.md", "SERVER_BROWSER_039.md", "LARGE_SCALE_040.md", "csce_scale_benchmark.py", "SERVER_ADMIN_041.md", "csce_access_setup.py", "csce_admin_console.py", "ARCHITECTURE_STABILIZATION_042.md", "BUILD_STABILIZATION_0421.md", "NATIVE_REPLICATION_043.md", "WORLD_AUTHORITY_044.md", "NPC_LIFECYCLE_045.md", "CAMPAIGN_SYNCHRONIZATION_046.md", "CHARACTER_PERSISTENCE_047.md", "MULTIPLAYER_EXPANSION_048.md", "BETA_STABILIZATION_049.md", "COOPERATIVE_BETA_050.md", "NATIVE_MENU_UX_051.md", "NATIVE_SERVER_BROWSER_052.md", "COOPERATIVE_LOBBY_053.md", "NEXT_GENERATION_060.md", "SESSION_STABILIZATION_061.md", "SEAMLESS_SESSION_0610.md", "NATIVE_ACTOR_LIFECYCLE_062.md", "NATIVE_NPC_INTEGRATION_063.md", "SHARED_ALIFE_064.md", "WORLD_CONVERGENCE_0641.md", "NATIVE_ENTITY_REPLICATION_0642.md", "AI_AUTHORITY_0643.md", "SHARED_COMBAT_0644.md", "SHARED_SQUADS_0645.md", "SHARED_ENVIRONMENT_0646.md", "SHARED_OBJECTS_0647.md", "WORLD_PERSISTENCE_0648.md", "verify_beta_zip.py", "replication_lab_wire_test.py",
)
MANIFEST = "CSCE_MANIFEST.json"
PRIVATE_DIRS = {"cst_profiles", "cst_persistent", "cst_campaigns", "cst_world_probes", "cst_access.local", "appdata", "_appdata_", "savedgames", "logs", "screenshots"}
PRIVATE_SUFFIXES = {".sav", ".save", ".cst", ".log", ".dmp", ".tmp", ".pdb"}
NAME = f"CSCE-{VERSION}-Windows-x64.zip"


def sha256(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def require_pe64(path):
    with path.open("rb") as f:
        header = f.read(64)
        if len(header) != 64 or header[:2] != b"MZ":
            raise ValueError(f"Not a PE binary: {path.name}")
        offset = struct.unpack_from("<I", header, 60)[0]
        if offset < 64 or offset > 1024 * 1024:
            raise ValueError(f"Invalid PE offset: {path.name}")
        f.seek(offset)
        pe = f.read(26)
        if (len(pe) != 26 or pe[:4] != b"PE\0\0"
                or struct.unpack_from("<H", pe, 4)[0] != 0x8664
                or struct.unpack_from("<H", pe, 24)[0] != 0x20b):
            raise ValueError(f"Expected x64 PE32+: {path.name}")


def inventory(root):
    files = {}
    seen = set()
    for path in sorted(root.rglob("*")):
        name = path.relative_to(root).as_posix()
        parts = path.relative_to(root).parts
        if path.is_symlink() or getattr(path, "is_junction", lambda: False)():
            raise ValueError(f"Link not allowed: {name}")
        if (any(p.lower() in PRIVATE_DIRS for p in parts)
                or path.suffix.lower() in PRIVATE_SUFFIXES):
            raise ValueError(f"User data or debug residue in package: {name}")
        if parts[0].lower() in {"patches", "fsgame.ltx"}:
            raise ValueError(f"Original game filesystem/resource replacement forbidden: {name}")
        if path.is_dir():
            continue
        if not path.is_file() or name.casefold() in seen:
            raise ValueError(f"Invalid or duplicate file: {name}")
        seen.add(name.casefold())
        if name == MANIFEST:
            continue
        if name.casefold() in {"csce_launcher.exe", "csce_gui.exe", "bin/csce_gui.exe", "cst_launcher.exe", "cst_gui.exe", "bin/cst_gui.exe", "bin/cst_launcher.exe", "bin/cst_server.exe", "bin/cst_client.exe", "bin/cst_bridge.dll", "bin/cst_coop_menu.exe"} or (name.upper().startswith("CST_") and name.lower().endswith(".cmd")):
            raise ValueError(f"Legacy launcher: {name}")
        size = path.stat().st_size
        if not size:
            raise ValueError(f"Empty packaged file: {name}")
        if path.suffix.lower() in {".exe", ".dll"} and name in REQUIRED:
            require_pe64(path)
        files[name] = {"size": size, "sha256": sha256(path)}
    missing = set(REQUIRED) - files.keys()
    if missing:
        raise ValueError(f"Missing package files: {sorted(missing)}")
    return files


def commit_id(value):
    value = value.strip().lower()
    if not re.fullmatch(r"[a-f0-9]{40}", value):
        raise ValueError("Expected full Git commit SHA")
    return value


def create(root, dest, source_commit):
    root, dest = root.resolve(), dest.resolve()
    if dest == root or root in dest.parents:
        raise ValueError("Output directory must be outside staging")
    source_commit = commit_id(source_commit)
    files = inventory(root)
    upstream = commit_id((root / "OPENXRAY_COMMIT.txt").read_text(encoding="utf-8-sig"))
    manifest = {
        "version": VERSION, "channel": "experimental",
        "milestone": "cooperative_beta_candidate",
        "source_commit": source_commit, "openxray_commit": upstream,
        "gameplay_validated": False, "files": files,
    }
    encoded = (json.dumps(manifest, indent=2, sort_keys=True) + "\n").encode()
    dest.mkdir(parents=True, exist_ok=True)
    target = dest / NAME
    if target.exists():
        raise FileExistsError(target)
    tmp = dest / (NAME + ".partial")
    try:
        with zipfile.ZipFile(tmp, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
            for name in sorted(files):
                info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = (stat.S_IFREG | 0o644) << 16
                with (root / name).open("rb") as src, z.open(info, "w") as out:
                    while chunk := src.read(1024 * 1024):
                        out.write(chunk)
            info = zipfile.ZipInfo(MANIFEST, (1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, encoded)
        with zipfile.ZipFile(tmp) as z:
            if len(z.namelist()) != len(files) + 1 or set(z.namelist()) != set(files) | {MANIFEST}:
                raise ValueError("ZIP file list mismatch")
            if z.read(MANIFEST) != encoded:
                raise ValueError("ZIP manifest mismatch")
            for name, row in files.items():
                with z.open(name) as f:
                    if z.getinfo(name).file_size != row["size"] or hashlib.file_digest(f, "sha256").hexdigest() != row["sha256"]:
                        raise ValueError(f"ZIP verification failed: {name}")
        from verify_beta_zip import verify
        verify(tmp)
        tmp.rename(target)
    except BaseException:
        tmp.unlink(missing_ok=True)
        raise
    (dest / (NAME + ".sha256")).write_text(f"{sha256(target)}  {NAME}\n", encoding="ascii")
    print(f"Verified package: {target.name}; {len(files)} payload files")
    return target


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("stage", type=Path)
    p.add_argument("dest", type=Path)
    p.add_argument("source_commit")
    a = p.parse_args()
    create(a.stage, a.dest, a.source_commit)
