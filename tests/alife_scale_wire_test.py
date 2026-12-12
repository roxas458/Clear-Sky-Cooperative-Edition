"""Large real server/DLL snapshots and atomic rejection, not just parser tests."""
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
dll.cst_world_enable.argtypes=[C.c_int]
dll.cst_world_submit.argtypes=[C.c_char_p]
dll.cst_world_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_zone_enable.argtypes=[]
dll.cst_zone_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
buf=C.create_string_buffer(4*1024*1024)
def read(fn):
    n=fn(buf,len(buf))
    return buf.value.decode() if n>0 else ""
def wait(fn):
    deadline=time.monotonic()+15
    while time.monotonic()<deadline:
        result=fn()
        if result:return result
        time.sleep(.05)
    raise AssertionError("timed out")

try:
    check_banner(proc)
    with ExitStack() as stack:
        sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=8))
        stream=stack.enter_context(sock.makefile("rwb"))
        def host(s):
            stream.write((s+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert host("JOIN Host")=="OK JOIN 1 1"
        assert host("POS marsh 1 2 3")=="OK POS"
        n=1024
        rows=[f"WENTITY {i} npc marsh team_1 1 2 3 1 D 0 stalker npc_{i} actors\\stalker_nebo\\stalker_nebo_1.ogf 0 0.75 X 1 1 0 1" for i in range(1,n+1)]
        packet="WPACK WBEGIN|WMETA 123 clear|"+"|".join(rows)+"|WCOMMIT"
        assert len(packet)>65536
        assert host(packet)=="OK WPACK"
        good=host("WORLD")
        assert good.count(" | E ")==n and len(good)>65536
        assert host(packet.replace("npc_1024","npc_1024!",1))=="ERR invalid_pack"
        assert host("WORLD")==good
        # A buffered socket reader must not discard the second pipelined line.
        stream.write(b"STATE2\r\nDIAG\n");stream.flush()
        assert stream.readline().startswith(b"STATE ")
        assert stream.readline().startswith(b"DIAG ")
        count=4096
        census=f"ZONEPUT marsh 123 456 100 {count} 1 1 1 A cordon 1 {count} 0 0 0 {count} "
        census+=" ".join(f"R npc stalker stalker_{i} cordon - - 0 7 1 0 1 0 0" for i in range(count))
        assert len(census)>65536
        assert host(census)=="OK ZONEPUT"
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert dll.cst_tick(b"marsh",4,2,3)
        assert dll.cst_world_enable(1)
        wait(dll.cst_zone_enable)
        # Keep host snapshots fresh while both consumers fetch them.
        def both():
            assert host(packet)=="OK WPACK"
            assert host(census)=="OK ZONEPUT"
            return read(dll.cst_world_read).count(" | E ")==n and "stalker_4095" in read(dll.cst_zone_read)
        wait(both)
        assert read(dll.cst_zone_read).count(" R ")==count
        assert dll.cst_world_read(C.create_string_buffer(65536),65536)==-1
        assert dll.cst_zone_read(C.create_string_buffer(65536),65536)==-1
        assert host("HIDE")=="OK HIDE"
        wait(lambda:read(dll.cst_world_read).startswith("WORLD ") and " | E " not in read(dll.cst_world_read)
             and read(dll.cst_zone_read).endswith(" 0"))
    print("PASS: large TCP/DLL A-Life snapshots, atomic rejection, pipelined commands, buffers, unload")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
