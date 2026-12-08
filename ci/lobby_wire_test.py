"""Real loopback protocol regression. Does not launch the game."""
import pathlib
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
from server_ready import wait_ready

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()),"127.0.0.1",str(port),"Host"],
                      stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
try:
    wait_ready(proc,port)
    with ExitStack() as stack:
        def peer(name):
            sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=5))
            stream=stack.enter_context(sock.makefile("rwb"))
            def cmd(line):
                stream.write((line+"\n").encode("ascii"));stream.flush()
                return stream.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            assert cmd("POSEPROFILE marsh 1 2 3 0 2 0 csky 1").startswith("STATE ")
            return cmd
        h=peer("Host");g=peer("Guest")
        def read(c):
            v=c("LOBBYREAD").split()
            assert v[:2]==["LOBBY","1"]
            return v
        def rev(c):return read(c)[2]
        r=rev(h)
        assert g("LOBBYSTART "+r)=="ERR host_only"
        assert h("LOBBYSTART "+r)=="ERR lobby_not_ready"
        assert h("LOBBYREADY "+r+" 1").startswith("LOBBY ")
        assert g("LOBBYREADY "+r+" 1")=="ERR lobby_revision"
        assert g("LOBBYREADY "+rev(g)+" 1").startswith("LOBBY ")
        assert h("LOBBYSTART "+rev(h)).split()[5]=="1"
        assert g("LOBBYREADY "+rev(g)+" 0")=="ERR lobby_started"
        assert h("LOBBYREOPEN "+rev(h)).split()[5]=="0"
        assert h("LOBBYREADY "+rev(h)+" 1").startswith("LOBBY ")
        assert g("HIDE")=="OK HIDE"
        assert g("LOBBYREADY "+rev(g)+" 1")=="ERR lobby_loading"
        assert h("LOBBYSTART "+rev(h))=="ERR lobby_not_ready"
finally:
    if proc.poll() is None:proc.kill()
    proc.wait(timeout=5)
print("PASS server lobby roster, readiness, stale revision, host start and unload")
