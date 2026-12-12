"""Synthetic PE fixtures exercise package gates; not a game binary test."""
import json
import struct
import tempfile
import zipfile
from pathlib import Path
from release_package import VERSION, REQUIRED, MANIFEST, create, inventory, sha256
from verify_beta_zip import verify, safe_name

def pe(machine=0x8664):
    b = bytearray(256)
    b[:2] = b"MZ"
    struct.pack_into("<I", b, 60, 128)
    b[128:132] = b"PE\0\0"
    struct.pack_into("<H", b, 132, machine)
    struct.pack_into("<H", b, 152, 0x20b)
    return b

def rejects(fn):
    try:
        fn()
    except (ValueError, FileExistsError):
        return
    raise AssertionError("invalid input accepted")

with tempfile.TemporaryDirectory() as td:
    root = Path(td) / "stage"
    out = Path(td) / "out"
    root.mkdir()
    for name in REQUIRED:
        p = root / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(pe() if p.suffix in {".exe", ".dll"} else b"fixture")
    (root / "OPENXRAY_COMMIT.txt").write_text("a" * 40)
    exe = root / "bin/xrGame.dll"
    exe.write_bytes(pe(0x14c))
    rejects(lambda: inventory(root))
    exe.write_bytes(pe())
    private = root / "cst_profiles"
    private.mkdir()
    rejects(lambda: inventory(root))
    private.rmdir()
    campaign = root / "cst_campaigns"
    campaign.mkdir()
    rejects(lambda: inventory(root))
    campaign.rmdir()
    credentials = root / "cst_access.local"
    credentials.write_text("synthetic credential fixture")
    rejects(lambda: inventory(root))
    credentials.unlink()
    for forbidden in ("fsgame.ltx", "patches/xpatch_openxray_plus.db", "CST_LAUNCHER.exe", "bin/csce_gui.exe", "csce_gui.exe"):
        bad = root / forbidden
        bad.parent.mkdir(parents=True, exist_ok=True)
        bad.write_bytes(b"fixture")
        rejects(lambda: inventory(root))
        bad.unlink()
        if bad.parent != root and not any(bad.parent.iterdir()): bad.parent.rmdir()
    save = root / "test.sav"
    save.write_bytes(b"fixture")
    rejects(lambda: inventory(root))
    save.unlink()
    rejects(lambda: create(root, root / "nested", "b" * 40))
    rejects(lambda: create(root, out, "not-a-commit"))
    # A missing stabilization guide is a packaging failure, not a warning.
    guide = root / "PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md"
    content = guide.read_bytes()
    guide.unlink()
    rejects(lambda: inventory(root))
    guide.write_bytes(content)
    for name in ("csce_playtest.py", "PLAYTEST_RU.md", "VERIFY_CSCE.ps1"):
        tool = root / name
        tool.unlink()
        rejects(lambda: inventory(root))
        tool.write_bytes(b"fixture")
    path = create(root, out, "b" * 40)
    with zipfile.ZipFile(path) as z:
        manifest = json.loads(z.read(MANIFEST))
        assert VERSION == "0.79.0" and manifest["version"] == VERSION
        assert path.name == "CSCE-0.79.0-Windows-x64.zip"
        assert "NPC_WORLD_STABILIZATION_0770.md" in manifest["files"]
        assert "STABILIZATION_RELEASE_0780.md" in manifest["files"]
        for doc in ("CRASH_SAVE_RELOAD_0781.md", "ENGINE_PERFORMANCE_0782.md", "NETWORK_INTERPOLATION_0783.md", "PLAYER_ANIMATION_0784.md", "PLAYER_LIFECYCLE_0785.md", "NPC_MOVEMENT_0786.md", "NPC_ANIMATION_0787.md", "ALIFE_PERFORMANCE_0788.md", "MULTIPLAYER_STABILITY_0789.md", "PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md",):
            assert doc in manifest["files"]
        assert manifest["channel"] == "experimental"
        assert not manifest["gameplay_validated"]
        assert manifest["source_commit"] == "b" * 40
        assert manifest["openxray_commit"] == "a" * 40
        assert manifest["files"]["bin/xrGame.dll"]["sha256"] == sha256(exe)
    assert (out / (path.name + ".sha256")).read_text().split()[0] == sha256(path)
    assert verify(path,sha256(path))["external_hash_checked"]
    rejects(lambda: verify(path,"0"*64))
    assert safe_name("bin/csce_launcher.exe") and safe_name("bin/xrEngine.exe")
    assert not safe_name("CST_LAUNCHER.exe") and not safe_name("bin/CST_GUI.EXE")
    assert not safe_name("../evil") and not safe_name("cst_campaigns/test") and not safe_name(".")
    tampered=Path(td)/"tampered.zip"
    with zipfile.ZipFile(path) as src,zipfile.ZipFile(tampered,"w") as dst:
        for name in src.namelist():
            dst.writestr(name,b"tampered" if name=="bin/xrGame.dll" else src.read(name))
    rejects(lambda: verify(tampered))
    rejects(lambda: create(root, out, "b" * 40))
    second = create(root, Path(td) / "second", "b" * 40)
    assert path.read_bytes() == second.read_bytes()
    exe.unlink()
    rejects(lambda: inventory(root))
print("PASS: PE architecture, missing files, private data, exact manifest, ZIP and reproducibility")
