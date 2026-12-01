"""Manual TCP regression: individual profiles, revision checks and restart."""
import pathlib
import socket
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from server_ready import wait_ready
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    @contextmanager
    def server():
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        proc=subprocess.Popen([exe,"127.0.0.1",str(port),"Host","--campaign","character_test","4"],
                              cwd=root,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        try:
            wait_ready(proc,port);yield port
        finally:
            if proc.poll() is None:proc.kill()
            proc.wait(timeout=5)
    @contextmanager
    def peer(port,name):
        with socket.create_connection(("127.0.0.1",port),timeout=5) as sock,sock.makefile("rwb") as stream:
            def cmd(line):
                stream.write((line+"\n").encode("ascii"));stream.flush();return stream.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            yield cmd
    def pose(c,inc=1,alive=1):
        assert c(f"POSEACTOR2 marsh 0 0 0 0 0 0 csky {alive} 0 {inc}").startswith("STATE ")
    def tele(c,money):
        assert c(f"COOPUPDATE marsh 1 1 0 {money} 2 1 1 1 medkit 2 0 1 0").startswith("COOP ")
    with server() as port,peer(port,"Host") as h,peer(port,"Guest") as g:
        assert g("CHARSTATUS").split()[3]=="0"
        assert g("CHARSAVE 0")=="ERR character_observation"
        pose(h);pose(g);tele(h,100);tele(g,50)
        assert h("CHARSAVE 0")=="OK CHARSAVE 1"
        assert g("CHARSAVE 0")=="OK CHARSAVE 1"
        assert g("CHARSAVE 1")=="OK CHARSAVE 1"
        assert g("CHARSAVE 0")=="ERR character_revision"
        assert g("CHARREAD 1")=="ERR character_arguments"
        assert g("CHARREAD").startswith("CHARREAD 1 CHARACTER1 1 0 2 ")
        assert g("CHARREAD").endswith("marsh 1 1 0 50 2 1 1 1 medkit 2 0 0 0")
        pose(g,alive=0)
        assert g("CHARSAVE 1")=="ERR character_observation"
        pose(g,2)
        assert g("CHARSAVE 1")=="ERR character_observation"
        tele(g,75)
        assert g("CHARSAVE 1")=="OK CHARSAVE 2"
        assert g("HIDE")=="OK HIDE"
        assert g("CHARSAVE 2")=="ERR character_observation"
    with server() as port,peer(port,"Guest") as g,peer(port,"Other") as o,peer(port,"Host") as h:
        assert g("CHARSTATUS")=="CHARSTATUS 1 2 2 same_checkpoint 0 0 marsh 75 2 1"
        assert h("CHARSTATUS")=="CHARSTATUS 1 1 1 same_checkpoint 0 0 marsh 100 2 1"
        assert o("CHARREAD")=="ERR character_missing"
        assert g("CHARSAVE 2")=="ERR character_observation"
    assert (root/"cst_campaigns"/"campaign_character_test"/"character_2.cst").is_file()
print("PASS participant isolation, durable profiles, revision, stale actor and restart")
