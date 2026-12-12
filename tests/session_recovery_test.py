"""Exercise both directions of dialogue and camera delivery through the actual bridge."""
import ctypes as C
from contextlib import ExitStack
from pathlib import Path
import socket
import socketserver
import subprocess
import sys
import tempfile
import threading
import time

from server_banner import check_banner

ip = "127.0.0.1"
drop_reply = threading.Event()
disconnected = threading.Event()
reconnected = threading.Event()
stopping = threading.Event()
relay_errors = []


class Relay(socketserver.StreamRequestHandler):
    # Simulate variable latency and fragmented TCP responses. On request,
    # lose an entire reply and close both sockets to force a new JOIN.
    def handle(self):
        try:
            self.relay()
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError) as error:
            # cst_stop may close a connection between the two fragments.
            if not stopping.is_set():
                relay_errors.append(error)
        except Exception as error:
            relay_errors.append(error)

    def relay(self):
        with socket.create_connection((ip, port), timeout=5) as upstream, upstream.makefile("rb") as reader:
            for i, request in enumerate(self.rfile):
                upstream.sendall(request)
                response = reader.readline()
                if not response:
                    return
                if drop_reply.is_set() and request.startswith(b"DIALOGUEREAD"):
                    drop_reply.clear()
                    disconnected.set()
                    return
                if disconnected.is_set() and response.startswith(b"OK JOIN "):
                    reconnected.set()
                time.sleep((.06, .12, .09)[i % 3])
                self.wfile.write(response[:3])
                time.sleep(.005)
                self.wfile.write(response[3:])


def wait(condition, label):
    end = time.monotonic() + 8
    while time.monotonic() < end:
        if condition():
            return
        time.sleep(.05)
    raise AssertionError("timed out waiting for " + label)


dll = C.CDLL(str(Path(sys.argv[2]).resolve()))
dll.cst_start.argtypes = [C.c_char_p, C.c_uint, C.c_char_p]
dll.cst_tick.argtypes = [C.c_char_p, C.c_float, C.c_float, C.c_float]
dll.cst_stop.restype = None


def read(fn):
    buf = C.create_string_buffer(1024)
    fn.argtypes = [C.c_char_p, C.c_uint]
    assert fn(buf, len(buf)) > 0
    return buf.value.decode("ascii")


def observe():
    assert dll.cst_dialogue_submit(b"0 0 0 0 - - - - -")
    assert dll.cst_cutscene_submit(b"0 0 0")


with socket.socket() as reserve:
    reserve.bind((ip, 0))
    port = reserve.getsockname()[1]

with tempfile.TemporaryDirectory() as path, ExitStack() as stack:
    server = stack.enter_context(subprocess.Popen(
        [str(Path(sys.argv[1]).resolve()), ip, str(port), "Host"], cwd=path, stdout=subprocess.PIPE))
    stack.callback(server.terminate)
    check_banner(server)

    def connect(name):
        sock = stack.enter_context(socket.create_connection((ip, port), timeout=5))
        stream = stack.enter_context(sock.makefile("rwb"))

        def call(command):
            stream.write((command + "\n").encode("ascii"))
            stream.flush()
            return stream.readline().decode("ascii").strip()

        assert call("JOIN " + name).startswith("OK JOIN ")
        assert call("POS marsh 0 0 0") == "OK POS"
        return call

    host = connect("Host")
    relay = stack.enter_context(socketserver.ThreadingTCPServer((ip, 0), Relay))
    thread = threading.Thread(target=relay.serve_forever, args=(.05,), daemon=True)
    thread.start()
    stack.callback(thread.join, 2)
    stack.callback(relay.shutdown)
    stack.callback(dll.cst_stop)
    stack.callback(stopping.set)
    assert dll.cst_start(ip.encode(), relay.server_address[1], b"Guest")
    assert dll.cst_tick(b"marsh", 1, 0, 0)
    wait(lambda: dll.cst_world_role() == 1, "guest join")
    assert host("DIALOGUE 1 1 7 2 marsh topic greeting - -") == "OK DIALOGUE"
    assert host("CUTSCENE 1 1 123 P1 marsh 1 2 3 0 0 1 0 1 0 75") == "OK CUTSCENE"
    observe()
    assert dll.cst_dialogue_choice_submit(b"1 marsh answer")
    wait(lambda: " P1 marsh " in read(dll.cst_cutscene_read), "fresh host camera")
    wait(lambda: "greeting" in read(dll.cst_dialogue_read), "host dialogue")
    assert host("DIALOGCHOICE 0 - -").endswith("1 marsh answer")
    third = connect("Third")
    fourth = connect("Fourth")
    assert "greeting" in third("DIALOGUEREAD")
    assert "123" in fourth("CUTSCENEREAD")
    drop_reply.set()
    assert disconnected.wait(6)
    assert host("DIALOGUE 2 0 0 0 - - - - -") == "OK DIALOGUE"
    assert host("CUTSCENE 1 0 0") == "OK CUTSCENE"
    assert reconnected.wait(6)
    wait(lambda: dll.cst_world_role() == 1, "guest reconnect")
    assert read(dll.cst_dialogue_read) == "DIALOG1 0 0 0 0 0 - - - - -"
    assert read(dll.cst_cutscene_read) == "CUT1 0 0 0 0"
    assert host("DIALOGCHOICE 0 - -") == "DIALOGCHOICE1 0 0 - -"
    observe()
    assert dll.cst_dialogue_submit(b"2 1 7 0 marsh - - - - guide stalker")
    wait(lambda: "guide stalker" in host("DIALOGUEREAD"), "new guest interaction")
    assert dll.cst_clear_pose()
    wait(lambda: "Guest marsh" not in host("STATE"), "hide")
    assert "guide" not in host("DIALOGUEREAD")
    assert dll.cst_tick(b"cordon", 0, 0, 0)
    wait(lambda: "Guest cordon" in host("STATE"), "new level")
    assert read(dll.cst_cutscene_read) == "CUT1 0 0 0 0"
if relay_errors:
    raise relay_errors[0]
print("PASS delayed fragmented TCP, dropped reply, reconnect and dialogue/camera isolation")
