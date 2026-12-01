"""Manual CI private access regression; loopback, disposable policy and server."""
import pathlib
import socket
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from release_package import VERSION
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    a,b="a"*64,"b"*64
    (root/"cst_access.local").write_text(f"CSTACCESS1 2\nHost admin {a}\nGuest player {b}\n")
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
    proc=subprocess.Popen([exe,"127.0.0.1",str(port),"Host"],cwd=root,stdout=subprocess.PIPE,text=True)
    @contextmanager
    def peer():
        with socket.create_connection(("127.0.0.1",port),timeout=5) as s,s.makefile("rwb") as f:
            def cmd(line):
                f.write((line+"\n").encode());f.flush();return f.readline().decode().strip()
            yield cmd
    try:
        # Policy message can precede the normal server banner.
        for _ in range(10):
            line=proc.stdout.readline()
            if VERSION in line:break
            if not line:raise RuntimeError("Server exited")
        else:raise AssertionError("Missing version banner")
        with peer() as h,peer() as g,peer() as unknown,peer() as control:
            assert unknown("SERVERINFO 1").startswith("SERVERINFO 1 ")
            assert unknown("JOIN Host")=="ERR access_denied"
            assert unknown("AUTH Host "+b)=="ERR access_denied"
            assert h("AUTH Host "+a)=="OK AUTH"
            assert h("JOIN Host").startswith("OK JOIN ")
            assert h("ADMIN ROLE")=="ADMINROLE admin"
            assert g("AUTH Guest "+b)=="OK AUTH"
            assert g("JOIN Guest").startswith("OK JOIN ")
            assert g("ADMIN ROLE")=="ADMINROLE player"
            assert g("ADMIN BLOCK Host")=="ERR admin_denied"
            assert control("ADMIN EVENTS")=="ERR admin_denied"
            assert control("AUTH Host "+a)=="OK AUTH"
            assert control("ADMIN ROLE")=="ADMINROLE admin"
            assert control("SERVERINFO 1").split()[7]=="2"
            assert control("ADMIN BLOCK Guest")=="OK ADMIN BLOCK"
            assert g("NETCAPS")=="ERR access_revoked"
            assert h("ADMIN UNBLOCK Guest")=="OK ADMIN UNBLOCK"
            log=h("ADMIN EVENTS")
            assert "block Guest" in log and a not in log and b not in log
    finally:
        if proc.poll() is None:proc.kill()
        proc.wait(timeout=5)
print("PASS optional access policy, identity binding, roles and revoked request gate")
