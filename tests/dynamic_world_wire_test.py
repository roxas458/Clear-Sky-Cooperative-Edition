"""Dynamic-world host authority, large snapshots and bridge freshness.
Native door and weather effect behavior requires two running games.
"""
from server_banner import check_banner
import ctypes as C
import socket,subprocess,sys,time
from contextlib import ExitStack
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
dll=C.CDLL(sys.argv[2])
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_tick.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float]
dll.cst_dynamic_enable.argtypes=[]
dll.cst_dynamic_submit.argtypes=[C.c_char_p]
dll.cst_dynamic_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
buf=C.create_string_buffer(512*1024)
def wait(fn):
    deadline=time.monotonic()+15
    while time.monotonic()<deadline:
        result=fn()
        if result:return result
        time.sleep(.05)
    raise AssertionError("timed out")
def snapshot():
    return buf.value.decode() if dll.cst_dynamic_read(buf,len(buf))>0 else ""
def empty(s):
    return s.startswith("DYN ") and s.split()[2]=="0"
try:
    check_banner(proc)
    with ExitStack() as stack:
        sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=8))
        stream=stack.enter_context(sock.makefile("rwb"))
        def host(s):
            stream.write((s+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert host("JOIN Host")=="OK JOIN 1 1"
        assert host("POS marsh 0 0 0")=="OK POS"
        rows=[
            "1 zone anomaly zone1 0 0 0 0 0 0 0 0 0",
            "2 door physic_object door1 0 1 0 0 0 0 0.2 1 0",
            "3 box inventory_box box1 0 2 0 0 2 2 0 0 12345",
            "4 artefact af_test af1 0 3 0 0 0 1 1 0 0",
        ]
        rows += [f"{i} ground bread item_{i:04d}_"+"a"*45+f" 0 {i} 0 0 0 1 1 0 0" for i in range(5,1025)]
        packet="DYNPUT marsh 1 clear - 0 10 1024 "+" ".join(rows)
        assert len(packet)>65536
        assert host(packet)=="OK DYNPUT"
        before=host("DYNREAD")
        rev=before.split()[1]
        assert "box1" in before and "item_1024" in before
        assert host(packet.replace("1 zone","2 zone",1))=="ERR invalid_dynamic"
        assert host("DYNREAD").split()[1]==rev
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert dll.cst_tick(b"marsh",2,0,0)
        wait(dll.cst_dynamic_enable)
        assert not dll.cst_dynamic_submit(packet.encode())
        def loaded():
            assert host(packet)=="OK DYNPUT"
            return "item_1024" in snapshot()
        wait(loaded)
        assert dll.cst_dynamic_read(C.create_string_buffer(65536),65536)==-1
        fx=packet.replace("clear - 0 10","clear surge 120 10",1)
        fx=fx.replace("zone1 0 0 0 0 0 0 0 0 0","zone1 0 0 0 0 2 0 0 0 0",1)
        assert host(fx)=="OK DYNPUT"
        v=wait(lambda:snapshot() if " E " in snapshot() and "changed zone anomaly zone1" in snapshot() else "")
        epoch=int(v.split()[4]);assert epoch>0
        assert host(fx.replace("surge 120","surge 100",1))=="OK DYNPUT"
        wait(lambda:"surge 100" in snapshot())
        assert int(snapshot().split()[4])==epoch
        assert dll.cst_tick(b"cordon",2,0,0)
        wait(lambda:empty(snapshot()))
        assert dll.cst_tick(b"marsh",2,0,0)
        wait(lambda:"surge" in snapshot())
        assert host("HIDE")=="OK HIDE"
        wait(lambda:empty(snapshot()))
        assert host("POS marsh 0 0 0")=="OK POS"
        assert host(packet)=="OK DYNPUT"
        wait(lambda:"item_1024" in snapshot())
        time.sleep(4.5)
        wait(lambda:empty(snapshot()))
    print("PASS: dynamic host authority, large snapshots, object events, visual FX epochs, map scope, HIDE and expiry")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
