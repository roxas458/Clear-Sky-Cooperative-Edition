"""Restart the real server in a temporary directory, verify durable state.

This test uses synthetic save headers and simulated native item acknowledgements.
It does not prove that X-Ray loads a particular save or merges player inventories.
"""
from server_banner import check_banner
import os
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
from contextlib import contextmanager

exe=str(pathlib.Path(sys.argv[1]).resolve())
data=struct.pack("<III",0xffffffff,7,128)+b"A"*8192
replacement=struct.pack("<III",0xffffffff,7,128)+b"B"*8192
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    def port():
        with socket.socket() as s:
            s.bind(("127.0.0.1",0));return s.getsockname()[1]
    @contextmanager
    def server(persistent=True):
        p=port()
        args=[exe,"127.0.0.1",str(p),"Host"]
        if persistent:args.append("--persistent")
        proc=subprocess.Popen(args,cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            check_banner(proc)
            yield p,proc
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
    def publish(host,bytes):
        assert host("CHECKPOINT START "+str(len(bytes)))=="OK START"
        for i in range(0,len(bytes),4096):
            assert host(f"CHECKPOINT PUT {i} "+bytes[i:i+4096].hex())=="OK PUT"
        assert host("CHECKPOINT COMMIT")=="OK COMMIT"
    def fetch(peer):
        tag,rev,size=peer("CHECKPOINT META").split()
        assert tag=="SAVE"
        return rev,b"".join(bytes.fromhex(peer(f"CHECKPOINT GET {rev} {i}").split()[1]) for i in range(0,int(size),4096))
    with server() as (p,proc):
        with peer(p,"Host") as h:
            assert h("PERSIST").startswith("PERSIST ON")
            publish(h,data)
            rev,got=fetch(h);assert got==data
            assert h("CHECKPOINT START "+str(len(replacement)))=="OK START"
            assert h("CHECKPOINT PUT 0 "+replacement[:4096].hex())=="OK PUT"
            assert h("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            tx=h("NINVPUT bread").split();assert tx[0]=="NINVTX"
            assert h("NINVACK "+tx[1])=="NINVOK "+tx[1]
            tx=h("NINVPUT bandage").split();assert tx[0]=="NINVTX"
            assert h("NINVACK "+tx[1])=="NINVOK "+tx[1]
            item=tx[3]
            grant=h("NINVTAKE "+item).split();assert grant[0]=="NINVTX"
            assert "stash=1" in h("PERSIST")
            # Another process must not open the same persistent slot.
            other=subprocess.run([exe,"127.0.0.1",str(port()),"Host","--persistent"],
                cwd=root,capture_output=True,text=True,timeout=5)
            assert other.returncode!=0 and "already open" in other.stderr
            proc.kill();proc.wait(timeout=5)
    # Process termination discards staging but retains the last committed save.
    with server() as (p,proc):
        with peer(p,"Host") as h,peer(p,"Guest") as g:
            assert fetch(h)==(rev,data) and fetch(g)==(rev,data)
            assert h("CHECKPOINT COMMIT")=="ERR checkpoint"
            assert "stash=1 uncertain=1 frozen=1" in h("PERSIST")
            assert h("NINVPUT bread")=="ERR stash_frozen"
            assert h("NINVACK "+grant[1])=="ERR stash_frozen"
            assert "FROZEN restart_verify_saves" in h("NINVREAD")
            assert h("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            assert "Guest marsh" not in h("STATE3")
    with server(False) as (p,proc):
        with peer(p,"Host") as h:
            assert h("PERSIST").startswith("PERSIST OFF")
            assert h("CHECKPOINT META")=="ERR no_checkpoint"
            assert "items=0" in h("NINVREAD")
    path=root/"cst_persistent"/"host_Host"/"checkpoint.cst"
    assert path.is_file()
    raw=bytearray(path.read_bytes());raw[-1]^=1;path.write_bytes(raw)
    broken=subprocess.run([exe,"127.0.0.1",str(port()),"Host","--persistent"],
        cwd=root,capture_output=True,text=True,timeout=5)
    assert broken.returncode!=0 and "checksum" in broken.stderr
print("PASS: named persistent sessions, committed checkpoint recovery, interrupted upload, exclusive lock, quarantine, ephemeral mode and corrupt record rejection")
