"""Verify the native worker's real Windows process/profile transition."""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

worker, fixture = [pathlib.Path(x).resolve() for x in sys.argv[1:]]
original = b"; unchanged original\r\n$app_data_root$ = true| false| $fs_root$| original_data\\\r\n$logs$ = true| false| $app_data_root$| logs\\\r\n"
for mode, expected, returned in (("return", 0, True), ("quit", 0, False), ("crash", 25, False)):
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        bin_dir = root / "bin"
        bin_dir.mkdir()
        shutil.copy2(worker, bin_dir / "cst_launcher.exe")
        shutil.copy2(fixture, bin_dir / "xrEngine.exe")
        (bin_dir / "cst_bridge.dll").touch()
        (root / "fsgame.ltx").write_bytes(original)
        env = {k:v for k,v in os.environ.items() if not k.upper().startswith("CST_")}
        env["CST_NATIVE_TRANSITION"] = "1"
        env["TRANSITION_TEST_MODE"] = mode
        result = subprocess.run([str(bin_dir / "cst_launcher.exe"), "host", "127.0.0.1",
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
