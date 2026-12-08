"""Manual CI: named campaign story reference across real server restarts."""
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
from contextlib import contextmanager, ExitStack
from release_package import VERSION
from server_ready import wait_ready
exe=str(pathlib.Path(sys.argv[1]).resolve())
data=struct.pack("<III",0xffffffff,7,128)+b"A"*8192
second=struct.pack("<III",0xffffffff,7,128)+b"B"*8192
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    @contextmanager
    def server(named=True):
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        args=[exe,"127.0.0.1",str(port),"Host"]
        if named:args+=["--campaign","story_test","4"]
        proc=subprocess.Popen(args,cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            wait_ready(proc, port)
            yield port
        finally:
            if proc.poll() is None:proc.kill()
            proc.wait(timeout=5)
    @contextmanager
    def peer(p,name):
        with socket.create_connection(("127.0.0.1",p),timeout=5) as s,s.makefile("rwb") as f:
            def cmd(line):
                f.write((line+"\n").encode());f.flush();return f.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            assert cmd("POS marsh 0 0 0")=="OK POS"
            yield cmd
    def story(c,goals):
        assert c("STORYSCAN marsh 1 intro 1 intro 0 1 "+goals)=="OK STORYSCAN"
    def publish(c,blob):
        assert c("CHECKPOINT START "+str(len(blob)))=="OK START"
        for i in range(0,len(blob),4096):
            assert c(f"CHECKPOINT PUT {i} "+blob[i:i+4096].hex())=="OK PUT"
        assert c("CHECKPOINT COMMIT")=="OK COMMIT"
        return c("CHECKPOINT META").split()[1]
    def anchor(c,rev):
        return c("CAMPAIGNANCHOR "+c("STORYREAD").split()[1]+" "+rev)
    with server() as p,peer(p,"Host") as h,peer(p,"Guest") as g:
        assert "unbound" in h("CAMPAIGNRECOVERY")
        rev=publish(h,data)
        assert anchor(h,rev)=="ERR incomplete_host_story"
        story(h,"112");story(g,"122")
        assert anchor(g,rev)=="ERR campaign_host"
        assert anchor(h,rev)=="OK CAMPAIGNANCHOR "+rev
        assert h("CAMPAIGNBASE").endswith("intro 0 1 112")
        assert g("CAMPAIGNRECOVERY").endswith("diverged diverged")
        story(g,"112")
        assert g("CAMPAIGNRECOVERY").endswith("aligned aligned")
        story(h,"111")
        assert anchor(h,rev)=="ERR anchor_immutable"
        rev2=publish(h,second)
        assert " stale " in g("CAMPAIGNRECOVERY")
        assert g("CAMPAIGNBASE")=="ERR anchor_unavailable"
        assert anchor(h,rev2)=="OK CAMPAIGNANCHOR "+rev2
    with server() as p,peer(p,"Guest") as g:
        assert g("CAMPAIGNBASE").endswith("intro 0 1 111")
        story(g,"111")
        assert g("CAMPAIGNRECOVERY").endswith("host_missing aligned")
    with server(False) as p,peer(p,"Host") as h:
        assert " disabled " in h("CAMPAIGNRECOVERY")
        assert anchor(h,"1")=="ERR no_campaign"
    assert (root/"cst_campaigns"/"campaign_story_test"/"story_anchor.cst").is_file()
print("PASS campaign story anchor, permissions, immutable revision, mismatch, restart and legacy compatibility")
