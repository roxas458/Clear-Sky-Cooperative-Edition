"""Restart persistent server and download immutable revision through real DLL."""
from release_package import VERSION
import ctypes as C
from contextlib import contextmanager
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
import time

exe=str(pathlib.Path(sys.argv[1]).resolve())
dll=C.CDLL(str(pathlib.Path(sys.argv[2]).resolve()))
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_world_role.restype=C.c_int
dll.cst_checkpoint_history.argtypes=[]
dll.cst_checkpoint_fetch_revision.argtypes=[C.c_ulonglong,C.c_char_p]
dll.cst_checkpoint_request.argtypes=[C.c_int,C.c_char_p]
dll.cst_checkpoint_status.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
buf=C.create_string_buffer(160)
def status():
    return buf.value.decode() if dll.cst_checkpoint_status(buf,len(buf))>0 else ""
def wait(fn):
    deadline=time.monotonic()+15
    while time.monotonic()<deadline:
        val=fn()
        if val:return val
        time.sleep(.05)
    raise AssertionError("timed out")
def sample(i):
    return struct.pack("<III",0xffffffff,7,128)+bytes([i])*8192
def checksum(data):
    h=14695981039346656037
    for b in data:h=((h^b)*1099511628211)&0xffffffffffffffff
    return h

with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    dest=root/"guest";dest.mkdir()
    original=dest/"original.sav";original.write_bytes(b"untouched")
    @contextmanager
    def server():
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        proc=subprocess.Popen([exe,"127.0.0.1",str(port),"Host","--persistent"],cwd=root,stdout=subprocess.PIPE,text=True)
        try:
            assert f"Clear Sky Together {VERSION} |" in proc.stdout.readline()
            yield port
        finally:
            dll.cst_stop()
            if proc.poll() is None:proc.kill()
            proc.wait(timeout=5)
    @contextmanager
    def peer(port,name):
        with socket.create_connection(("127.0.0.1",port),timeout=4) as sock,sock.makefile("rwb") as stream:
            def cmd(s):
                stream.write((s+"\n").encode());stream.flush()
                return stream.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            yield cmd
    def publish(host,b):
        assert host("CHECKPOINT START "+str(len(b)))=="OK START"
        for off in range(0,len(b),4096):
            assert host(f"CHECKPOINT PUT {off} "+b[off:off+4096].hex())=="OK PUT"
        assert host("CHECKPOINT COMMIT")=="OK COMMIT"
    with server() as port:
        with peer(port,"Host") as h:
            for i in range(1,6):publish(h,sample(i))
            assert h("CHECKPOINT HISTORY")=="HISTORY 4 5:8204 4:8204 3:8204 2:8204"
            assert h("CHECKPOINT META2 2")==f"SAVE2 2 8204 {checksum(sample(2))}"
            assert h("CHECKPOINT META2 1")=="ERR no_checkpoint"
            assert h("CHECKPOINT START 8204")=="OK START"
            assert h("CHECKPOINT PUT 0 "+sample(6)[:4096].hex())=="OK PUT"
    with server() as port:
        with peer(port,"Host") as h:
            assert h("CHECKPOINT HISTORY")=="HISTORY 4 5:8204 4:8204 3:8204 2:8204"
            assert h("CHECKPOINT COMMIT")=="ERR checkpoint"
            assert dll.cst_start(b"127.0.0.1",port,b"Guest")
            wait(dll.cst_world_role)
            assert dll.cst_checkpoint_history()
            wait(lambda:status()=="HISTORY 4 5:8204 4:8204 3:8204 2:8204")
            assert dll.cst_checkpoint_fetch_revision(2,str(dest).encode())
            result=wait(lambda:status() if status().startswith("RECEIVED ") else "")
            path=dest/(result.split()[1]+".sav")
            assert path.name.startswith("cst_team_r2_") and path.read_bytes()==sample(2)
            assert dll.cst_checkpoint_fetch_revision(1,str(dest).encode())
            wait(lambda:status()=="ERR no_checkpoint")
            assert dll.cst_checkpoint_request(0,str(dest).encode())
            result=wait(lambda:status() if status().startswith("RECEIVED ") else "")
            latest=dest/(result.split()[1]+".sav")
            assert latest.name.startswith("cst_team_r5_") and latest.read_bytes()==sample(5)
            assert original.read_bytes()==b"untouched"
            assert len(list(dest.glob("cst_team_*.sav")))==2
            assert not list(dest.glob("*.tmp"))
print("PASS: persistent revision rotation, restart, exact historical and latest DLL downloads, no overwrite")
