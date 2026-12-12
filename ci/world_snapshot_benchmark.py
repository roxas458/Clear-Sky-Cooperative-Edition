"""Measure four local clients reading a 2048-entity world. No engine or game data."""
import argparse
from contextlib import ExitStack
from pathlib import Path
import socket
import statistics
import subprocess
import tempfile
import time

from server_ready import check_banner


def run(executable, rounds):
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    packet = "|".join(
        f"WENTITY {i} npc marsh team_1 1 2 3 1 D 0 stalker npc_{i} "
        r"actors\stalker_nebo\stalker_nebo_1.ogf 0 0.75 X 1 1 0 1"
        for i in range(1, 2049))
    with tempfile.TemporaryDirectory() as cwd, ExitStack() as stack:
        server = stack.enter_context(subprocess.Popen(
            [str(executable.resolve()), "127.0.0.1", str(port), "Host"], cwd=cwd,
            stdout=subprocess.PIPE, text=True))
        stack.callback(server.terminate)
        check_banner(server)

        def connect(name):
            sock = stack.enter_context(socket.create_connection(("127.0.0.1", port), timeout=10))
            stream = stack.enter_context(sock.makefile("rwb"))

            def command(line):
                stream.write(line + b"\n")
                stream.flush()
                reply = stream.readline(4 * 1024 * 1024)
                if not reply.endswith(b"\n"):
                    raise RuntimeError("Incomplete response")
                return reply.rstrip(b"\r\n")

            if not command(b"JOIN " + name).startswith(b"OK JOIN ") or command(b"POS marsh 0 0 0") != b"OK POS":
                raise RuntimeError("Participant setup failed")
            return command

        clients = [connect(name) for name in (b"Host", b"Guest1", b"Guest2", b"Guest3")]
        timings = []
        for i in range(rounds + 2):
            update = f"WPACK WBEGIN|WMETA {i} clear|{packet}|WCOMMIT".encode("ascii")
            start = time.perf_counter_ns()
            if clients[0](update) != b"OK WPACK":
                raise RuntimeError("Update rejected")
            committed = time.perf_counter_ns()
            results = [client(b"WORLD") for client in clients]
            end = time.perf_counter_ns()
            if (len(set(results)) != 1 or results[0].count(b" | E ") != 2048 or
                    not results[0].startswith(f"WORLD {i+1} 1 {i} clear ".encode("ascii"))):
                raise RuntimeError("Missing or divergent snapshot")
            if i >= 2:
                timings.append(((committed - start) / 1e6, (end - committed) / 1e6))
        writes, reads = zip(*timings)
        print(f"loopback rounds={rounds} players=4 entities=2048 bytes_per_read={len(results[0])} "
              f"median_commit_ms={statistics.median(writes):.3f} "
              f"median_four_reads_ms={statistics.median(reads):.3f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path)
    parser.add_argument("--rounds", type=int, default=20, choices=range(3, 101))
    args = parser.parse_args()
    run(args.server, args.rounds)
