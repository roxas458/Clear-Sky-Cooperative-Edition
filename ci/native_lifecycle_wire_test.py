"""Real Windows local lifecycle test: isolate temporary servers and installations."""
import os
import pathlib
import shutil
import socket
import subprocess
import sys
import tempfile
import time

from server_ready import wait_ready

server = pathlib.Path(sys.argv[1]).resolve()
helper = pathlib.Path(sys.argv[2]).resolve()

def install_helper(root):
    bin_dir = root / "bin"
    bin_dir.mkdir()
    target = bin_dir / "cst_coop_menu.exe"
    shutil.copy2(helper, target)
    return target

def stop(menu):
    return subprocess.run([str(menu), "--native-stop"], cwd=menu.parent.parent,
                          timeout=8, creationflags=subprocess.CREATE_NO_WINDOW).returncode

def start(root, managed):
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    env = os.environ.copy()
    env.pop("CST_NATIVE_MANAGED_SERVER", None)
    if managed:
        env["CST_NATIVE_MANAGED_SERVER"] = "1"
    proc = subprocess.Popen([str(server), "127.0.0.1", str(port),
                             "Host", "--campaign", "local_stop", "2"],
                            cwd=root, env=env, stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL,
                            creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        wait_ready(proc, port)
    except BaseException:
        proc.kill()
        proc.wait(timeout=5)
        raise
    return proc, port

def cleanup(proc):
    if proc.poll() is None:
        proc.kill()  # Only the disposable test child, never a production server.
    proc.wait(timeout=5)

with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp) / "managed"
    other = pathlib.Path(tmp) / "other"
    root.mkdir()
    other.mkdir()
    menu = install_helper(root)
    other_menu = install_helper(other)
    proc, port = start(root, False)
    try:
        assert stop(menu) == 13, "Legacy server must not expose managed stop"
        assert proc.poll() is None
    finally:
        cleanup(proc)
    proc, port = start(root, True)
    try:
        assert stop(other_menu) == 13, "Other installation must not stop this server"
        with socket.create_connection(("127.0.0.1", port), timeout=5) as sock:
            with sock.makefile("rwb") as stream:
                def command(text):
                    stream.write((text + "\n").encode("ascii"))
                    stream.flush()
                    return stream.readline().decode("ascii").strip()
                assert command("JOIN Host").startswith("OK JOIN ")
                assert stop(menu) == 12, "Active player must block shutdown"
                assert command("SERVERINFO 1").startswith("SERVERINFO ")
                assert proc.poll() is None
        # The socket worker may need a short time to finish its normal cleanup.
        deadline = time.monotonic() + 8
        while True:
            result = stop(menu)
            if result == 11:
                break
            assert result == 12 and time.monotonic() < deadline, result
            time.sleep(.15)
        assert proc.wait(timeout=5) == 0, "Managed server must exit normally"
        assert (root / "cst_campaigns" / "campaign_local_stop" / "campaign.cst").is_file()
        assert stop(menu) == 13
    finally:
        cleanup(proc)
print("PASS managed local lifecycle: scope, legacy isolation, busy refusal, normal exit and persistence")
