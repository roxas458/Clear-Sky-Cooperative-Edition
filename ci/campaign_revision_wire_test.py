"""Manual TCP regression: canonical revision and idempotent per-player acknowledgements."""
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
            assert cmd("POS marsh 0 0 0")=="OK POS"
            return cmd
        h=peer("Host");g=peer("Guest")
        def scan(c,goals="112",complete=1):
            assert c(f"STORYSCAN marsh {complete} intro 1 intro 0 1 {goals}")=="OK STORYSCAN"
        def status(c):return c("CAMPAIGNSYNC").split()
        def key(c):return " ".join(status(c)[2:4])
        assert status(g)[5]=="0"
        scan(h);scan(g)
        k=key(h)
        assert k==key(g)
        assert status(g)[5:11]==["1","2","2","0","1","0"]
        assert g("CAMPAIGNTASKS "+k+" 0 16").endswith("intro 0 1 112")
        assert g("CAMPAIGNACK "+k)=="OK CAMPAIGNACK "+k
        assert g("CAMPAIGNACK "+k)=="OK CAMPAIGNACK "+k
        assert status(g)[8:11]==["1","1","1"]
        scan(g,"111")
        assert key(g)==k and status(g)[8:11]==["0","0","0"]
        assert g("CAMPAIGNACK "+k)=="ERR campaign_sync_diverged"
        scan(g)
        assert status(g)[10]=="0"
        scan(h,"111")
        assert key(h)!=k and g("CAMPAIGNACK "+k)=="ERR campaign_sync_revision"
        scan(h,"111",0)
        assert status(h)[5]=="0"
        assert g("CAMPAIGNTASKS "+k+" 0 1")=="ERR campaign_sync_unavailable"
        scan(h);scan(g)
        new=key(g)
        assert h("HIDE")=="OK HIDE"
        assert status(g)[5]=="0"
        assert h("POS marsh 0 0 0")=="OK POS"
        scan(h)
        assert key(h)!=new
        assert h("STORYREAD").startswith("STORY ")
        assert g("CAMPAIGNRECOVERY").startswith("CAMPAIGNRECOVERY 1 ")
        time.sleep(4.2)
        assert status(g)[5]=="0"
finally:
    if proc.poll() is None:proc.kill()
    proc.wait(timeout=5)
print("PASS canonical campaign revision, idempotent ACK, divergence, scope and freshness")
