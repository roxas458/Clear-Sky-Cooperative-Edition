"""Round-trip binary native-save fixtures through server and actual bridge DLL."""
from server_banner import check_banner
import ctypes as C
from contextlib import ExitStack
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0)); port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE)
dll=C.CDLL(sys.argv[2])
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_checkpoint_request.argtypes=[C.c_int,C.c_char_p]
dll.cst_checkpoint_status.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
buf=C.create_string_buffer(160)
def wait(probe):
    for _ in range(200):
        result=probe()
        if result:return result
        time.sleep(.05)
    raise AssertionError("checkpoint timed out")
def status():
    dll.cst_checkpoint_status(buf,len(buf))
    return buf.value.decode()
def start(name):
    assert dll.cst_start(b"127.0.0.1",port,name)
    wait(dll.cst_world_role)
def connect(stack,name):
    s=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
    f=stack.enter_context(s.makefile("rwb"))
    def command(cmd):
        f.write((cmd+"\n").encode());f.flush();return f.readline().decode().strip()
    assert command("JOIN "+name).startswith("OK JOIN ")
    return command
data=struct.pack("<III",0xffffffff,7,25000)+bytes(range(256))*37
try:
    check_banner(server)
    with tempfile.TemporaryDirectory() as td, ExitStack() as stack:
        root=Path(td)
        original=root/"original.sav";original.write_bytes(data)
        dest=str(root).encode("ascii") if str(root).isascii() else bytes(root)
        viewer=connect(stack,"Observer")
        assert viewer("CHECKPOINT START 120")=="ERR host_only"
        start(b"Host")
        assert dll.cst_checkpoint_request(1,str(original).encode())
        wait(lambda:status()=="PUBLISHED")
        _,rev,size=viewer("CHECKPOINT META").split()
        assert int(size)==len(data)
        got=b"".join(bytes.fromhex(viewer(f"CHECKPOINT GET {rev} {n}").split()[1]) for n in range(0,len(data),4096))
        assert got==data
        dll.cst_stop()
        wait(lambda:viewer("CHECKPOINT META")=="ERR no_checkpoint")
        host=connect(stack,"Host")
        begin=f"CHECKPOINT START {len(data)}"
        assert host(begin)=="OK START"
        assert host("CHECKPOINT PUT 1 01")=="ERR chunk"
        assert host("CHECKPOINT COMMIT")=="ERR checkpoint"
        for n in range(0,len(data),4096):
            assert host(f"CHECKPOINT PUT {n} "+data[n:n+4096].hex())=="OK PUT"
        assert host("CHECKPOINT COMMIT")=="OK COMMIT"
        assert host("CHECKPOINT GET "+rev+" 0")=="ERR checkpoint_changed"
        start(b"Guest")
        assert not dll.cst_checkpoint_request(1,str(original).encode())
        for _ in range(2):
            assert dll.cst_checkpoint_request(0,dest)
            wait(lambda:status().startswith("RECEIVED "))
        imports=list(root.glob("cst_team_*.sav"))
        assert len(imports)==2 and all(p.read_bytes()==data for p in imports)
        assert original.read_bytes()==data and not list(root.glob("*.tmp"))
        print("PASS: checkpoint round trip, authority, bounds, stale revision, incomplete upload and independent copies")
finally:
    dll.cst_stop();server.terminate();server.wait(timeout=5)
