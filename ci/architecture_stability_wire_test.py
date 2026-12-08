"""Manual CI: concurrent status, admission, named host reservation and cleanup."""
import pathlib
import socket
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager, ExitStack
from concurrent.futures import ThreadPoolExecutor
from release_package import VERSION
from server_ready import wait_ready

exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as td:
    @contextmanager
    def server(campaign,slots):
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        proc=subprocess.Popen([exe,"127.0.0.1",str(port),"Host","--campaign",campaign,str(slots)],
            cwd=td,stdout=subprocess.PIPE,text=True)
        try:
            wait_ready(proc, port)
            yield port
        finally:
            if proc.poll() is None:proc.kill()
            proc.wait(timeout=5)
    @contextmanager
    def peer(port):
        with socket.create_connection(("127.0.0.1",port),timeout=5) as s,s.makefile("rwb") as f:
            def cmd(line):
                f.write((line+"\n").encode("ascii"));f.flush()
                return f.readline().decode("ascii").strip()
            yield cmd
    with server("single_slot",1) as p,peer(p) as g,peer(p) as h:
        assert g("JOIN Guest")=="ERR campaign_host_reserved"
        assert h("JOIN Host").startswith("OK JOIN ")
        assert g("SERVERINFO 1").split()[7:9]==["1","1"]
    with server("two_slots",2) as p,peer(p) as g,peer(p) as extra,peer(p) as h:
        assert g("JOIN Guest").startswith("OK JOIN ")
        assert extra("JOIN Other")=="ERR campaign_host_reserved"
        assert h("JOIN Host").startswith("OK JOIN ")
        assert extra("SERVERINFO 1").split()[7:9]==["2","2"]
        def churn():
            for _ in range(25):
                assert h("POSEACTOR marsh 0 0 0 0 0 0 csky 1 0 1").startswith("STATE ")
                assert h("HIDE")=="OK HIDE"
        def observer(cmd):
            for _ in range(25):
                v=cmd("SERVERINFO 1").split()
                assert v[:3]==["SERVERINFO","1",VERSION]
                assert v[7:9]==["2","2"]
                assert (v[5],v[6]) in (("-","awaiting_world"),("marsh","host_relay"))
        with ExitStack() as stack:
            observers=[stack.enter_context(peer(p)) for _ in range(32)]
            with ThreadPoolExecutor(max_workers=33) as pool:
                tasks=[pool.submit(churn)]+[pool.submit(observer,c) for c in observers]
                for task in tasks:task.result(timeout=30)
        assert extra("SERVERINFO 1").split()[7:9]==["2","2"]
print("PASS named campaign host reservation, concurrent status consistency and 32 observer admission")
