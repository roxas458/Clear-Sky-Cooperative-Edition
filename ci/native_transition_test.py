"""Verify the native worker's real Windows process/profile transition."""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

worker, fixture = [pathlib.Path(x).resolve() for x in sys.argv[1:]]
original = b"; unchanged original\r\n$app_data_root$ = true| false| $fs_root$| original_data\\\r\n$logs$ = true| false| $app_data_root$| logs\\\r\n$game_saves$ = true| false| $app_data_root$| savedgames\\\r\n$screenshots$ = true| false| $app_data_root$| screenshots\\\r\n"
for mode, expected, returned in (("return", 0, True), ("quit", 0, False), ("crash", 25, False)):
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        bin_dir = root / "bin"
        bin_dir.mkdir()
        shutil.copy2(worker, bin_dir / "csce_launcher.exe")
        shutil.copy2(fixture, bin_dir / "xrEngine.exe")
        (bin_dir / "csce_bridge.dll").touch()
        (root / "fsgame.ltx").write_bytes(original)
        env = {k:v for k,v in os.environ.items() if not k.upper().startswith("CST_")}
        env["CST_NATIVE_TRANSITION"] = "1"
        env["TRANSITION_TEST_MODE"] = mode
        result = subprocess.run([str(bin_dir / "csce_launcher.exe"), "host", "127.0.0.1",
                                 "--isolated-lan", "--name", "Host"],
                                cwd=root, env=env, timeout=20,
                                creationflags=subprocess.CREATE_NO_WINDOW)
        assert result.returncode == expected, (mode, result.returncode)
        assert (root / "coop.marker").read_text() == "isolated"
        assert (root / "solo.marker").exists() == returned, mode
        assert (root / "fsgame.ltx").read_bytes() == original
        if returned:
            assert (root / "solo.marker").read_text() == "original"
print("PASS native transition: explicit return, ordinary quit, failed engine and unchanged original profile")


# Staged worker must reserve its target profile without launching the engine.
# Test real named-event ordering with a disposable engine fixture.
import ctypes
from ctypes import wintypes
import time

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
k32.CreateEventW.argtypes = [ctypes.c_void_p, wintypes.BOOL, wintypes.BOOL, wintypes.LPCWSTR]
k32.CreateEventW.restype = wintypes.HANDLE
k32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
k32.WaitForSingleObject.restype = wintypes.DWORD
k32.SetEvent.argtypes = [wintypes.HANDLE]
k32.SetEvent.restype = wintypes.BOOL
k32.CloseHandle.argtypes = [wintypes.HANDLE]
k32.CloseHandle.restype = wintypes.BOOL

for decision in ("release", "cancel", "transfer", "corrupt", "new", "conflict"):
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        bin_dir = root / "bin"
        bin_dir.mkdir()
        shutil.copy2(worker, bin_dir / "csce_launcher.exe")
        shutil.copy2(fixture, bin_dir / "xrEngine.exe")
        (bin_dir / "csce_bridge.dll").touch()
        (root / "fsgame.ltx").write_bytes(original)
        name = f"Local\\CST.Stage.{os.getpid()}.{time.monotonic_ns()}"
        handles = []
        process = None
        try:
            for suffix in ("ready", "start", "cancel"):
                event = k32.CreateEventW(None, True, False, name + "." + suffix)
                assert event and ctypes.get_last_error() != 183
                handles.append(event)
            env = {k:v for k,v in os.environ.items() if not k.upper().startswith("CST_")}
            env.update(CST_NATIVE_TRANSITION="1", CST_NATIVE_STAGE=name,
                       CST_HANDOFF_TICKET="a" * 64, CST_BOOT_PLAN="BOOT1 fixture 0 0 0", TRANSITION_TEST_STAGE="1",
                       TRANSITION_TEST_MODE="quit")
            if decision in ("new", "conflict"):
                env.update(CST_BOOT_NEW="1", TRANSITION_TEST_NEW="1")
            if decision in ("transfer", "corrupt", "conflict"):
                import struct
                data = struct.pack("<III", 0xffffffff, 7, 128) + b"fixture" * 10000
                checksum = 14695981039346656037
                for byte in data:
                    checksum = ((checksum ^ byte) * 1099511628211) & 0xffffffffffffffff
                spool = root / "transfer.tmp"
                spool.write_bytes(data if decision != "corrupt" else data[:-1] + b"X")
                env.update(CST_BOOT_PLAN=f"BOOT1 fixture 1 {len(data)} {checksum}",
                           CST_BOOT_SPOOL=str(spool), TRANSITION_TEST_TRANSFER="1")
                saves = root / "cst_profiles" / "lan_host" / "savedgames"
                saves.mkdir(parents=True)
                (saves / "keep.sav").write_bytes(b"existing")
            args = [str(bin_dir / "csce_launcher.exe"), "host", "127.0.0.1",
                    "--isolated-lan", "--name", "Host"]
            process = subprocess.Popen(args, cwd=root, env=env, stderr=subprocess.PIPE,
                                       creationflags=subprocess.CREATE_NO_WINDOW)
            if decision in ("corrupt", "conflict"):
                assert process.wait(timeout=10) != 0
                assert not (root / "coop.marker").exists()
                assert not list(saves.glob("cst_team_*.sav"))
                assert (saves / "keep.sav").read_bytes() == b"existing"
                continue
            assert k32.WaitForSingleObject(handles[0], 5000) == 0, "worker not prepared"
            if decision == "transfer":
                imports = list(saves.glob("cst_team_*.sav"))
                assert len(imports) == 1 and imports[0].read_bytes() == data
                assert (saves / "keep.sav").read_bytes() == b"existing"
            assert process.poll() is None
            assert not (root / "coop.marker").exists(), "engine started before release"
            assert (root / "cst_lan_host.ltx").is_file()
            # A second worker may not acquire the reserved profile.
            other_env = {k:v for k,v in env.items() if not k.upper().startswith("CST_")}
            other = subprocess.run(args + ["--prepare"], cwd=root, env=other_env,
                                   timeout=5, creationflags=subprocess.CREATE_NO_WINDOW)
            assert other.returncode != 0, "reservation did not hold profile lock"
            release = decision in ("release", "transfer", "new")
            assert k32.SetEvent(handles[1 if release else 2])
            assert process.wait(timeout=10) == (0 if release else 1)
            if not release:
                assert b"Native transition failed: wait result 0" in process.stderr.read(), "Cancellation must be distinguished from timeout"
            assert (root / "coop.marker").exists() == release
            assert not (root / "solo.marker").exists()
            assert (root / "fsgame.ltx").read_bytes() == original
        finally:
            if process is not None and process.poll() is None:
                if len(handles) == 3:
                    k32.SetEvent(handles[2])
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=5)
            for event in handles:
                k32.CloseHandle(event)
print("PASS staged native transition: reservation, explicit release, cancellation and lock isolation")


# Refuse a custom save alias before writing a generated profile or launching
# the disposable engine. The original LTX and normal save remain unchanged.
with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    bin_dir = root / "bin"
    bin_dir.mkdir()
    shutil.copy2(worker, bin_dir / "csce_launcher.exe")
    shutil.copy2(fixture, bin_dir / "xrEngine.exe")
    (bin_dir / "csce_bridge.dll").touch()
    unsafe = original.replace(b"$game_saves$ = true| false| $app_data_root$| savedgames",
                              b"$game_saves$ = true| false| $fs_root$| original_data\\savedgames")
    assert unsafe != original
    (root / "fsgame.ltx").write_bytes(unsafe)
    normal_save = root / "original_data" / "savedgames" / "keep.sav"
    normal_save.parent.mkdir(parents=True)
    normal_save.write_bytes(b"fixture")
    env = {k:v for k,v in os.environ.items() if not k.upper().startswith("CST_")}
    env.update(CST_NATIVE_TRANSITION="1", CST_NATIVE_STAGE=f"Local\\CST.Stage.{os.getpid()}.{time.monotonic_ns()}")
    result = subprocess.run([str(bin_dir / "csce_launcher.exe"), "host", "127.0.0.1",
                             "--isolated-lan", "--name", "Host"],
                            cwd=root, env=env, timeout=5,
                            creationflags=subprocess.CREATE_NO_WINDOW,
                            capture_output=True)
    assert result.returncode != 0
    assert b"Unsafe staged profile layout" in result.stderr, result.stderr
    assert not (root / "cst_lan_host.ltx").exists()
    assert not (root / "cst_profiles" / "lan_host").exists()
    assert not (root / "coop.marker").exists()
    assert (root / "fsgame.ltx").read_bytes() == unsafe
    assert normal_save.read_bytes() == b"fixture"
print("PASS unsafe staged alias refused before profile creation")
