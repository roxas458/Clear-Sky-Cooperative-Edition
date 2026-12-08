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
    target = bin_dir / "csce_coop_menu.exe"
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
                assert command("STATE2").startswith("STATE ")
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

# Auto-stop is intentionally restricted to native-managed servers which
# actually hosted a gameplay session. Keep the guest connected after
# the host exits; only start the grace period after the final disconnect.
with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    proc, port = start(root, True)
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=5) as guest:
            with guest.makefile("rwb") as gs:
                with socket.create_connection(("127.0.0.1", port), timeout=5) as host:
                    with host.makefile("rwb") as hs:
                        hs.write(b"JOIN Host\n")
                        hs.flush()
                        assert hs.readline().startswith(b"OK JOIN ")
                        gs.write(b"JOIN Guest\n")
                        gs.flush()
                        assert gs.readline().startswith(b"OK JOIN ")
                        time.sleep(.6)
                # The guest remains active for longer than the auto-stop
                # grace period, even though the host has disconnected.
                until = time.monotonic() + 16
                while time.monotonic() < until:
                    gs.write(b"STATE2\n")
                    gs.flush()
                    assert gs.readline().startswith(b"STATE ")
                    assert proc.poll() is None
                    time.sleep(.5)
        # No user data or running processes are forcibly removed.
        assert proc.wait(timeout=25) == 0, "Empty managed server must stop automatically"
        assert (root / "cst_campaigns" / "campaign_local_stop" / "campaign.cst").is_file()
    finally:
        cleanup(proc)
print("PASS managed auto-stop: guest survives host departure; last departure stops server normally")


# The real native preflight must distinguish unused names from existing
# campaign folders (including incomplete ones) without creating either.
with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    menu = install_helper(root)
    (root / "fsgame.ltx").touch()
    for name in ("xrEngine.exe", "csce_launcher.exe", "csce_bridge.dll", "csce_server.exe"):
        (menu.parent / name).touch()
    occupied = root / "cst_campaigns" / "campaign_story_01"
    occupied.mkdir(parents=True)
    sentinel = occupied / "keep.txt"
    sentinel.write_bytes(b"preserve")
    def check(name):
        return subprocess.run([str(menu), "--native-check", "0", "127.0.0.1",
                               "Host", name, "2"], cwd=root, timeout=8,
                              creationflags=subprocess.CREATE_NO_WINDOW).returncode
    assert check("story_01") == 3
    assert check("story_02") == 0
    assert check("coop_friends-2") == 0
    assert check("../bad") == 2
    assert sentinel.read_bytes() == b"preserve"
    assert sorted(p.name for p in occupied.parent.iterdir()) == ["campaign_story_01"]
print("PASS native campaign preflight: custom and free names, duplicate rejection, no storage mutation")
