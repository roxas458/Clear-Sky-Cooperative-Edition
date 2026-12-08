"""Integration test: shared telemetry, host-only world metadata, stale state removal."""
import ctypes as C
import socket
import subprocess
import sys
import time

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1", 0))
    port = reserve.getsockname()[1]
server = subprocess.Popen([sys.argv[1], "127.0.0.1", str(port), "Host"], stdout=subprocess.PIPE, text=True)
bridge = C.CDLL(sys.argv[2])
bridge.cst_start.argtypes = [C.c_char_p, C.c_uint, C.c_char_p]
bridge.cst_tick.argtypes = [C.c_char_p, C.c_float, C.c_float, C.c_float]
bridge.cst_status.argtypes = [C.c_char_p, C.c_uint]
bridge.cst_sync_submit.argtypes = [C.c_char_p]
bridge.cst_sync_read.argtypes = [C.c_char_p, C.c_uint]
bridge.cst_stop.restype = None

def wait(fn):
    for _ in range(160):
        if fn():
            return
        time.sleep(.05)
    raise AssertionError("timed out")

host_packet = "COOPUPDATE marsh 0.9 0.8 0.1 100 2 3.5 1 1 bread 2 1 1 1 intro 1 | E marsh 100000 10 clear 0"
guest_packet = "COOPUPDATE marsh 0.7 0.6 0.2 50 1 1 1 1 medkit 1 1 1 1 intro 0"
buf = C.create_string_buffer(32768)
def status():
    bridge.cst_status(buf, len(buf))
    return buf.value.decode()
def shared():
    if bridge.cst_sync_read(buf, len(buf)) <= 0:
        return ""
    return buf.value.decode()
def connection():
    s = socket.create_connection(("127.0.0.1", port), timeout=3)
    f = s.makefile("rwb")
    def cmd(line):
        f.write((line + "\n").encode())
        f.flush()
        return f.readline().decode().strip()
    return s, f, cmd

try:
    assert "Clear Sky Together 0.79.0" in server.stdout.readline()
    h, hf, host = connection()
    try:
        assert host("JOIN Host") == "OK JOIN 1 1"
        assert host("POS marsh 1 2 3") == "OK POS"
        first = host(host_packet)
        assert first.startswith("COOP ")
        assert "| E " in first and "marsh 100000 10 clear 0" in first
        assert "| P 1 " in first and "bread 2 1 1 1 intro 1" in first
        assert host(host_packet.replace("bread 2", "bread 1")) == "ERR invalid_coop"
        assert host(host_packet.replace("0.9", "2.0")) == "ERR invalid_coop"
        assert host(host_packet.replace("intro 1", "intro 99")) == "ERR invalid_coop"
        assert host(host_packet.replace("100000 10 clear", "100000 0 clear")) == "ERR invalid_coop"
        assert bridge.cst_start(b"127.0.0.1", port, b"Guest")
        assert bridge.cst_tick(b"marsh", 10, 20, 30)
        wait(lambda: "Guest marsh" in status())
        assert not bridge.cst_sync_submit(host_packet.encode())
        assert bridge.cst_sync_submit(guest_packet.encode())
        wait(lambda: "| P 2 " in shared())
        snap = shared()
        assert "medkit 1 1 1 1 intro 0" in snap
        assert "bread 2 1 1 1 intro 1" in snap
        assert "marsh 100000 10 clear 0" in snap
        assert bridge.cst_sync_read(C.create_string_buffer(8), 8) == -1
        assert "| P 2 " in host("COOPREAD")
        assert host("POS cordon 1 2 3") == "OK POS"
        wait(lambda: "| E " not in host("COOPREAD") and "| P 1 " not in host("COOPREAD"))
        assert host(host_packet) == "ERR invalid_coop"
        assert host("POS marsh 1 2 3") == "OK POS"
        assert host(host_packet).startswith("COOP ")
        # Bridge must receive the new host snapshot even without publishing every poll.
        wait(lambda: "| E " in shared())
        assert bridge.cst_clear_pose()
        wait(lambda: "| P 2 " not in host("COOPREAD"))
        assert shared() == ""
        bridge.cst_stop()
    finally:
        hf.close()
        h.close()
    g, gf, guest = connection()
    try:
        assert guest("JOIN Watcher").startswith("OK JOIN ")
        wait(lambda: guest("COOPREAD").split()[2] == "0")
        assert "| E " not in guest("COOPREAD")
        assert guest("POS marsh 0 0 0") == "OK POS"
        assert guest(host_packet) == "ERR host_only"
        assert guest(guest_packet).startswith("COOP ")
        time.sleep(4.2)
        assert "| P " not in guest("COOPREAD")
    finally:
        gf.close()
        g.close()
    print("PASS: shared telemetry, inventory/task validation, host authority, bridge transfer, map changes, hide, disconnect and expiry")
finally:
    bridge.cst_stop()
    server.terminate()
    server.wait(timeout=5)
