"""Manual CI: server info without JOIN or slot allocation."""
import socket
import pathlib
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from release_package import VERSION
from server_ready import wait_ready
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
with tempfile.TemporaryDirectory() as td:
    proc=subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()),"127.0.0.1",str(port),
        "Host","--campaign","browser_test","2"],cwd=td,stdout=subprocess.PIPE,text=True)
    @contextmanager
    def peer():
        with socket.create_connection(("127.0.0.1",port),timeout=5) as s,s.makefile("rwb") as f:
            def cmd(line):
                f.write((line+"\n").encode());f.flush();return f.readline().decode().strip()
            yield cmd
    try:
        wait_ready(proc, port)
        with peer() as q,peer() as h,peer() as g:
            def info():return q("SERVERINFO 1").split()
            assert info()==["SERVERINFO","1",VERSION,"browser_test","Host","-","awaiting_host","0","2","0","ok"]
            assert h("JOIN Host").startswith("OK JOIN ")
            assert info()[6:9]==["awaiting_world","1","2"]
            assert h("POSEACTOR marsh 0 0 0 0 0 0 csky 1 0 1").startswith("STATE ")
            assert info()[5:9]==["marsh","host_relay","1","2"]
            assert g("JOIN Guest").startswith("OK JOIN ")
            assert info()[7:9]==["2","2"]
            assert q("SERVERINFO 2")=="ERR serverinfo"
            assert q("SERVERINFO 1 trailing")=="ERR serverinfo"
            assert h("HIDE").startswith("OK")
            assert info()[5:9]==["-","awaiting_world","2","2"]
    finally:
        if proc.poll() is None:proc.kill()
        proc.wait(timeout=5)
print("PASS read-only pre-join server status, full session, live map and invalid requests")
