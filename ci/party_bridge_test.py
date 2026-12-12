"""Run four isolated bridge workers against one real loopback server."""
import argparse
from contextlib import ExitStack
import ctypes as C
import multiprocessing as mp
import os
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time

from party_soak import Replica, require
from server_ready import wait_ready

NAMES = (b"Host", b"Guest1", b"Guest2", b"Guest3")
# Synthetic header and content for transport validation only.
PAYLOAD = struct.pack("<III", 0xffffffff, 7, 8192) + bytes(range(256))*50


def wait(condition, stage):
    until = time.monotonic() + 15
    while not condition():
        require(time.monotonic() < until, "timeout during " + stage)
        time.sleep(.025)


def participant(lib, port, root, name, barrier):
    host = name == NAMES[0]
    dll = C.CDLL(lib)
    dll.cst_start.argtypes = [C.c_char_p, C.c_uint, C.c_char_p]
    dll.cst_stop.restype = None
    dll.cst_pose_replica.argtypes = [C.c_char_p]+[C.c_float]*4+[C.c_uint]*2+[
        C.c_char_p, C.c_uint, C.c_uint, C.c_ulonglong]
    dll.cst_remote_replicas.argtypes = [C.c_char_p, C.POINTER(Replica), C.c_uint]
    dll.cst_checkpoint_request.argtypes = [C.c_int, C.c_char_p]
    rows = (Replica*3)()
    buf = C.create_string_buffer(65536)
    folder = Path(root) / name.decode()
    folder.mkdir()

    def read(fn):
        size = fn(buf, len(buf))
        require(size >= 0, "reply buffer too short")
        return buf.raw[:size]

    def ready(level, generation):
        count = dll.cst_remote_replicas(level, rows, 3)
        return (count == 3 and {p.name for p in rows} == set(NAMES) - {name}
                and all(p.incarnation == generation and p.alive and p.binding for p in rows)
                and len({p.binding for p in rows}) == 3)

    def transfer_done():
        result = read(dll.cst_checkpoint_status)
        require(not result.startswith(b"ERR"), result)
        return result == b"PUBLISHED" if host else result.startswith(b"RECEIVED ")

    try:
        require(dll.cst_start(b"127.0.0.1", port, name), "start")
        require(dll.cst_world_enable(1), "world enable")
        for generation, level in enumerate((b"marsh", b"cordon", b"cordon"), 1):
            if generation > 1:
                require(dll.cst_clear_pose(), "clear")
                require(not dll.cst_world_role() and not read(dll.cst_world_read), "stale authority")
                require(not read(dll.cst_story_read), "stale journal")
                barrier.wait()
            if name == NAMES[-1]:
                time.sleep(.45)  # load after the other three participants
            require(dll.cst_pose_replica(level, float(generation), 1, 0, 0, 1, 0, b"team", 1,
                                         0, generation), "local pose")
            wait(lambda: ready(level, generation), "joining the level")
            require(dll.cst_world_role() == (2 if host else 1), "role")
            if level != b"marsh":
                require(dll.cst_remote_replicas(b"marsh", rows, 3) == 0, "old level")
            barrier.wait()
            entity = b"WENTITY 17 npc " + level + b" team 1 2 3 1"
            update = b"WBEGIN\nWMETA %d clear\n" % generation + entity + b"\nWCOMMIT"
            require(dll.cst_world_submit(update) == int(host), "world authority")
            expected = b" %d clear | E 17 npc " % generation + level
            wait(lambda: expected in read(dll.cst_world_read), "world convergence")
            require(dll.cst_story_submit(b"STORYSCAN " + level + b" 1 intro 1 intro 0 1 112"), "story submit")
            wait(lambda: read(dll.cst_story_read).count(b" P ") == 4, "four journals")
            barrier.wait()
            if generation == 1:
                local = folder / "test.sav"
                local.write_bytes(PAYLOAD if host else b"existing save")
                require(dll.cst_checkpoint_request(1, os.fsencode(local)) == int(host), "publish authority")
                if host:
                    wait(transfer_done, "publish")
                barrier.wait()
                if not host:
                    require(dll.cst_checkpoint_request(0, os.fsencode(folder)), "download")
                    wait(transfer_done, "receive")
                    downloads = list(folder.glob("cst_team_*.sav"))
                    require(len(downloads) == 1 and downloads[0].read_bytes() == PAYLOAD, "checkpoint bytes")
                    require(local.read_bytes() == b"existing save" and not list(folder.glob("*.tmp")), "overwrite")
                barrier.wait()
                require(dll.cst_travel_begin(level + b" gate_123"), "travel begin")
                wait(lambda: read(dll.cst_travel_status) == b"TRAVEL GO", "four-way consent")
            barrier.wait()
    except BaseException:
        barrier.abort()
        raise
    finally:
        dll.cst_stop()


def run(server, lib):
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    ctx = mp.get_context("spawn")
    barrier = ctx.Barrier(len(NAMES), timeout=25)
    with tempfile.TemporaryDirectory() as root, ExitStack() as stack:
        proc = stack.enter_context(subprocess.Popen(
            [str(server.resolve()), "127.0.0.1", str(port), "Host"], cwd=root, stdout=subprocess.DEVNULL))
        stack.callback(proc.terminate)
        wait_ready(proc, port)
        clients = []
        try:
            for name in NAMES:
                process = ctx.Process(target=participant, args=(str(lib.resolve()), port, root, name, barrier))
                process.start()
                clients.append(process)
            deadline = time.monotonic() + 90
            for client in clients:
                client.join(max(0, deadline - time.monotonic()))
            require(all(client.exitcode == 0 for client in clients),
                    f"bridge workers failed: {[p.exitcode for p in clients]}")
        finally:
            for client in clients:
                if client.is_alive():
                    client.terminate()
                client.join(5)
    print("PASS four separate bridges, world and journal convergence, three checkpoint downloads, group travel and same-map reload")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path)
    parser.add_argument("bridge", type=Path)
    args = parser.parse_args()
    run(args.server, args.bridge)
