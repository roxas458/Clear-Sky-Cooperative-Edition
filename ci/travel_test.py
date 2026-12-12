"""Group consent against the packaged protocol, including the bridge worker."""
import ctypes
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
from server_ready import check_banner

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1", 0))
    port = reserve.getsockname()[1]

server = subprocess.Popen([sys.argv[1], "127.0.0.1", str(port), "Host"], stdout=subprocess.PIPE)
bridge = ctypes.CDLL(sys.argv[2])
bridge.cst_start.argtypes = [ctypes.c_char_p, ctypes.c_uint, ctypes.c_char_p]
bridge.cst_tick.argtypes = [ctypes.c_char_p, ctypes.c_float, ctypes.c_float, ctypes.c_float]
bridge.cst_travel_begin.argtypes = [ctypes.c_char_p]
bridge.cst_travel_status.argtypes = [ctypes.c_char_p, ctypes.c_uint]
bridge.cst_travel_cancel.restype = bridge.cst_stop.restype = None

def wait(check):
    for _ in range(160):
        if check():
            return
        time.sleep(0.05)
    raise AssertionError("timed out")

try:
    check_banner(server)
    with ExitStack() as stack:
        def connect(name):
            sock = stack.enter_context(socket.create_connection(("127.0.0.1", port), timeout=4))
            stream = stack.enter_context(sock.makefile("rwb"))
            def send(command):
                stream.write((command+"\n").encode())
                stream.flush()
                return stream.readline().decode().strip()
            assert send("JOIN "+name).startswith("OK JOIN ")
            assert send("POS marsh 0 0 0") == "OK POS"
            return send, stream, sock

        host, stream, sock = connect("Host")
        guests = [connect("Guest"+str(i))[0] for i in range(2)]
        assert bridge.cst_start(b"127.0.0.1", port, b"Guest3")
        assert bridge.cst_tick(b"marsh", 1, 0, 0)
        wait(lambda: "Guest3 marsh" in host("STATE"))
        route = "marsh gate_123_456_7_8"
        # Extraction as an unsigned integer previously treated -1 as UINT64_MAX
        # and made every subsequent legitimate BEGIN stale on this connection.
        for malformed in ("-1", "+1", "18446744073709551616", "1x", "0"):
            assert host("TRAVEL BEGIN "+malformed+" "+route) == "ERR travel_request"
        assert host("TRAVEL BEGIN 1 "+route) == "TRAVEL WAIT 1/4"
        assert guests[0]("TRAVEL BEGIN 1 cordon x") == "ERR travel_exit"
        assert guests[0]("TRAVEL BEGIN 1 "+route) == "TRAVEL WAIT 2/4"
        assert guests[1]("TRAVEL BEGIN 1 "+route+"0") == "TRAVEL WAIT 1/4"
        assert bridge.cst_travel_begin(route.encode())
        buf = ctypes.create_string_buffer(96)
        def status():
            bridge.cst_travel_status(buf, len(buf))
            return buf.value
        wait(lambda: status() == b"TRAVEL WAIT 3/4")
        bridge.cst_travel_cancel()
        wait(lambda: host("TRAVEL POLL 1") == "TRAVEL WAIT 2/4")
        assert guests[1]("TRAVEL BEGIN 2 "+route) == "TRAVEL WAIT 3/4"
        assert guests[1]("TRAVEL POLL 1") == "ERR travel_stale"
        assert bridge.cst_travel_begin(route.encode())
        wait(lambda: host("TRAVEL POLL 1") == "TRAVEL GO")
        # Host unloads and disconnects before the other games see the grant.
        assert host("HIDE") == "OK HIDE"
        stream.close()
        sock.close()
        for guest, serial in zip(guests, (1, 2)):
            assert guest("TRAVEL POLL "+str(serial)) == "TRAVEL GO"
        wait(lambda: status() == b"TRAVEL GO")
        host, _, _ = connect("Host")
        assert guests[0]("TRAVEL BEGIN 2 "+route) == "TRAVEL WAIT 1/4"
        assert host("POSEPROFILE marsh 0 0 0 0 0 0 csky 0").startswith("STATE ")
        assert host("TRAVEL BEGIN 1 "+route) == "ERR travel_dead"
        assert guests[0]("TRAVEL POLL 2") == "ERR travel_stale"
        assert host("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
        assert guests[0]("TRAVEL BEGIN 3 "+route) == "TRAVEL WAIT 1/4"
        assert host("HIDE") == "OK HIDE"
        assert guests[0]("TRAVEL POLL 3") == "ERR travel_stale"
        print("PASS: four-player group travel, different exits, cancel, stale vote and host unload")
finally:
    bridge.cst_stop()
    server.terminate()
    server.wait(timeout=5)
