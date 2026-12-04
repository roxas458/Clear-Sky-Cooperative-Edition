"""Verify the actual Win32 writer in an isolated game-shaped installation."""
import pathlib
import shutil
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory(prefix="cst-shutdown-") as tmp:
    root = pathlib.Path(tmp)
    bin_dir = root / "bin"
    bin_dir.mkdir()
    exe = bin_dir / "cst_shutdown_trace_test.exe"
    shutil.copy2(pathlib.Path(sys.argv[1]).resolve(), exe)
    proc = subprocess.Popen([str(exe)], cwd=root)
    try:
        assert proc.wait(timeout=15) == 0
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
    log = root / "cst_profiles" / "service_logs" / f"cst_shutdown.{proc.pid}.log"
    lines = log.read_text(encoding="utf-8").splitlines()
    expected = [
        "test shutdown phase",
        "test C++ exception | CST diagnostic test exception",
        "UnhandledFilter | exception code 0xC0000005",
        "test shutdown complete",
    ]
    assert len(lines) == len(expected), lines
    for line, suffix in zip(lines, expected):
        assert line.endswith(suffix), line
print("PASS independent shutdown trace: path, append, PID, exception and ordered phases")
