"""Bounded readiness probe for the disposable local servers started by CI."""
import socket
import time
from release_package import VERSION

def wait_ready(proc, port, timeout=12):
    deadline=time.monotonic()+timeout
    last="no response"
    while time.monotonic()<deadline:
        if proc.poll() is not None:
            raise RuntimeError(f"CST server exited during startup: {proc.returncode}")
        try:
            budget=max(.001,min(.5,deadline-time.monotonic()))
            with socket.create_connection(("127.0.0.1",port),timeout=budget) as sock:
                sock.sendall(b"SERVERINFO 1\n")
                raw=bytearray()
                while len(raw)<=512 and time.monotonic()<deadline:
                    sock.settimeout(max(.001,min(.5,deadline-time.monotonic())))
                    part=sock.recv(128)
                    if not part:break
                    raw.extend(part)
                    if b"\n" in raw:break
                if len(raw)<=513 and raw.endswith(b"\n") and raw.count(b"\n")==1:
                    fields=raw.decode("ascii").split()
                    if len(fields)==11 and fields[:3]==["SERVERINFO","1",VERSION]:
                        return
                last="unexpected or incomplete SERVERINFO response"
        except (OSError,UnicodeError) as error:
            last=type(error).__name__
        time.sleep(min(.05,max(0,deadline-time.monotonic())))
    raise RuntimeError(f"CST {VERSION} did not become ready: {last}")


def check_banner(process):
    line = process.stdout.readline()
    if isinstance(line, bytes):
        line = line.decode("ascii")
    _, address, port, *options = process.args
    host = options[0] if options else "migration"
    expected = f"Clear Sky: Cooperative Edition {VERSION} | {address}:{port} | host policy: {host}"
    if line.rstrip("\r\n") != expected:
        raise AssertionError(f"Expected server banner {expected!r}, received {line!r}")
