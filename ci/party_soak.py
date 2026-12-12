"""Loopback endurance test. No game files, campaign saves or remote connections."""
import argparse
import ctypes as C
from contextlib import ExitStack, contextmanager
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time

from server_ready import wait_ready


class Replica(C.Structure):
    _fields_ = [("id", C.c_uint32), ("x", C.c_float), ("y", C.c_float), ("z", C.c_float),
                ("yaw", C.c_float), ("motion", C.c_uint32), ("outfit", C.c_uint32),
                ("name", C.c_char*49), ("faction", C.c_char*49), ("alive", C.c_uint32),
                ("binding", C.c_uint64), ("incarnation", C.c_uint64)]


def rss_kib(proc):
    status = Path(f"/proc/{proc.pid}/status")
    if status.is_file():
        for line in status.read_text().splitlines():
            if line.startswith("VmRSS:"):
                return int(line.split()[1])
    return None


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


@contextmanager
def peer(port, name):
    with socket.create_connection(("127.0.0.1", port), timeout=5) as sock, sock.makefile("rwb") as stream:
        def cmd(line, prefix):
            stream.write((line+"\n").encode("ascii"))
            stream.flush()
            reply = stream.readline(32768).decode("ascii").strip()
            require(reply.startswith(prefix), (line, reply[:120]))
            return reply

        number = int(cmd("JOIN " + name, "OK JOIN ").split()[2])
        yield number, cmd


def pose(cmd, level, generation, alive=1):
    return cmd(f"POSEACTOR2 {level} 0 1 0 0 1 0 team {alive} 0 {generation}", "STATE ")


def run(server, bridge, rounds, cycle_tool):
    require(C.sizeof(Replica) == 152, "ABI mismatch")
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    if cycle_tool:
        # Keep the instrumented DLL in a separate process. The C++ test
        # exits normally so its sanitizer can check live allocations.
        with tempfile.TemporaryDirectory() as cwd, ExitStack() as stack:
            proc = stack.enter_context(subprocess.Popen(
                [str(server.resolve()), "127.0.0.1", str(port), "Host"], cwd=cwd, stdout=subprocess.DEVNULL))
            stack.callback(proc.terminate)
            wait_ready(proc, port)
            subprocess.run([str(cycle_tool.resolve()), str(port)], cwd=cwd, check=True, timeout=180)
            require(proc.poll() is None, "server exited during lifecycle test")
        return
    dll = C.CDLL(str(bridge.resolve()))
    dll.cst_start.argtypes = [C.c_char_p, C.c_uint, C.c_char_p]
    dll.cst_pose_replica.argtypes = [C.c_char_p]+[C.c_float]*4+[C.c_uint]*2+[
        C.c_char_p, C.c_uint, C.c_uint, C.c_ulonglong]
    dll.cst_remote_replicas.argtypes = [C.c_char_p, C.POINTER(Replica), C.c_uint]
    dll.cst_stop.restype = None
    rows = (Replica*3)()
    started = time.monotonic()
    samples = []
    last = {}

    def visible(level):
        n = dll.cst_remote_replicas(level.encode(), rows, 3)
        require(0 <= n <= 3, "invalid replica count")
        state = {r.name.decode(): (r.id, r.binding, r.incarnation) for r in rows[:n]}
        require(len(state) == n and len({row[1] for row in state.values()}) == n, "duplicate participant")
        return state

    def wait(level, wanted, generation=None):
        deadline = time.monotonic() + 6
        while True:
            state = visible(level)
            if set(state) == wanted and (generation is None or all(
                    v[2] == generation and v[1] > last.get(name, 0) for name, v in state.items())):
                return state
            require(time.monotonic() < deadline, (level, generation, wanted, state, last))
            time.sleep(.015)

    with tempfile.TemporaryDirectory() as cwd, ExitStack() as stack:
        proc = stack.enter_context(subprocess.Popen(
            [str(server.resolve()), "127.0.0.1", str(port), "Host"], cwd=cwd, stdout=subprocess.DEVNULL))
        stack.callback(proc.terminate)
        wait_ready(proc, port)
        _, host = stack.enter_context(peer(port, "Host"))
        stack.callback(dll.cst_stop)
        require(dll.cst_start(b"127.0.0.1", port, b"Observer"), "bridge start")
        previous = None
        for i in range(1, rounds + 1):
            level = "cordon" if (i // 3) % 2 else "marsh"
            if previous:
                require(dll.cst_clear_pose(), "clear")
                host("HIDE", "OK HIDE")
                require(not visible(previous), "old map survived clear")
            pose(host, level, i)
            require(dll.cst_pose_replica(level.encode(), 1, 0, 0, 0, 1, 0, b"team", 1, 0, i), "pose")
            first = wait(level, {"Host"}, i)
            if previous and level != previous:
                require(not visible(previous), "previous level leaked into the new one")
            with peer(port, "Third") as (third_id, third):
                pose(third, level, i)
                three = wait(level, {"Host", "Third"}, i)
                require(three["Third"][0] == third_id and first["Host"] == three["Host"], "third JOIN")
                with peer(port, "Fourth") as (fourth_id, fourth):
                    pose(fourth, level, i)
                    all_names = {"Host", "Third", "Fourth"}
                    four = wait(level, all_names, i)
                    require(four["Fourth"][0] == fourth_id, "stale fourth connection")
                    last = {key: value[1] for key, value in four.items()}
                    down = "Host" if i % 2 else "Third"
                    actor = host if i % 2 else third
                    pose(actor, level, i, 0)
                    wait(level, all_names - {down})
                    pose(actor, level, i)
                    revived = wait(level, all_names)
                    require(revived[down][1] > last[down], "binding survived death")
                    last[down] = revived[down][1]
                wait(level, {"Host", "Third"})
            wait(level, {"Host"})
            previous = level
            if i == 1 or i % 25 == 0 or i == rounds:
                samples.append([i, rss_kib(proc)])
                print(f"completed {i}/{rounds}", flush=True)
        print(json.dumps({"rounds": rounds, "guest_joins": 2*rounds, "map_changes": rounds//3,
                          "reloads": rounds-1, "seconds": round(time.monotonic()-started, 2),
                          "net_opt_requested": os.getenv("CST_NET_OPT") == "1", "server_rss_kib": samples}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path)
    parser.add_argument("bridge", type=Path, nargs="?")
    parser.add_argument("--cycle-tool", type=Path, help="run linked bridge_cycle_test instead of the roster test")
    parser.add_argument("--rounds", default=150, type=int)
    args = parser.parse_args()
    if args.rounds < 1:
        parser.error("rounds must be positive")
    if bool(args.bridge) == bool(args.cycle_tool):
        parser.error("provide a bridge library or --cycle-tool")
    run(args.server, args.bridge, args.rounds, args.cycle_tool)
