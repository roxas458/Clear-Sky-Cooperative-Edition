"""Manual CI: real TCP, group capture and participant recovery after restart."""
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from release_package import VERSION
from server_ready import wait_ready
exe=str(pathlib.Path(sys.argv[1]).resolve())
data=struct.pack("<III",0xffffffff,7,128)+b"A"*8192
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    @contextmanager
    def server():
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        proc=subprocess.Popen([exe,"127.0.0.1",str(port),"Host","--campaign","shared_test","4"],
            cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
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
            yield cmd
    def publish(h):
        assert h("CHECKPOINT START "+str(len(data)))=="OK START"
        for i in range(0,len(data),4096):
            assert h(f"CHECKPOINT PUT {i} "+data[i:i+4096].hex())=="OK PUT"
        assert h("CHECKPOINT COMMIT")=="OK COMMIT"
        return h("CHECKPOINT META").split()[1]
    def pose(c,x):
        assert c(f"POSEACTOR marsh {x} 0 0 0 0 0 csky 1 0 1").startswith("STATE ")
    def story(c,goals):
        assert c("STORYSCAN marsh 1 intro 1 intro 0 1 "+goals)=="OK STORYSCAN"
    with server() as p,peer(p,"Host") as h,peer(p,"Guest") as g:
        rev=publish(h)
        pose(h,0);pose(g,4);story(h,"112");story(g,"122")
        def request(c,verb):
            return c(verb+" "+c("STORYREAD").split()[1]+" "+rev)
        assert request(g,"SHAREDSAVE")=="ERR campaign_host"
        assert request(h,"SHAREDSAVE")=="ERR anchor_unavailable"
        assert request(h,"CAMPAIGNANCHOR")=="OK CAMPAIGNANCHOR "+rev
        assert request(h,"SHAREDSAVE")=="ERR shared_player_unaligned"
        story(g,"112");pose(h,0);pose(g,4)
        assert request(h,"SHAREDSAVE")=="OK SHAREDSAVE "+rev
        assert request(h,"SHAREDSAVE")=="ERR shared_save_immutable"
        assert g("SHAREDPLAYER")==f"SHAREDPLAYER 1 {rev} 2 marsh csky 4 0 0 0 0 1"
        assert h("SHAREDPLAYER")==f"SHAREDPLAYER 1 {rev} 1 marsh csky 0 0 0 0 0 1"
    with server() as p,peer(p,"Guest") as g:
        assert g("SHAREDPLAYER")==f"SHAREDPLAYER 1 {rev} 2 marsh csky 4 0 0 0 0 1"
        with peer(p,"Other") as o,peer(p,"Host") as h:
            assert o("SHAREDPLAYER")=="ERR shared_player_missing"
            new=publish(h)
            assert g("SHAREDPLAYER")=="ERR shared_save_unavailable"
            assert g("SHAREDSAVESTATUS")==f"SHAREDSAVESTATUS 1 stale {new} {rev} 1"
    assert (root/"cst_campaigns"/"campaign_shared_test"/"shared_saves.cst").is_file()
print("PASS group save metadata, participant isolation, restart and stale checkpoint gate")
