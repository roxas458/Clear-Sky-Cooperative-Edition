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
    exe = bin_dir / "csce_shutdown_trace_test.exe"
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
    assert len(lines) in (5, 6), lines
    for line, suffix in zip(lines[:3], expected[:3]):
        assert line.endswith(suffix), line
    assert lines[3].endswith("fault origin | module=csce_shutdown_trace_test.exe RVA=0x0"), lines
    if len(lines) == 6:
        assert "fault thread name | " in lines[4], lines
    assert lines[-1].endswith(expected[-1]), lines
print("PASS independent shutdown trace: path, PID, ordered phases, exception and module RVA")
