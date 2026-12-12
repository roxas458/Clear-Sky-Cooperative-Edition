"""Verify negotiated snapshot reuse with real TCP and DLL; no latency claims."""
from server_banner import check_banner
import ctypes as C
import os
import pathlib
import socket
import subprocess
import sys
import time
from contextlib import ExitStack

os.environ["CST_NET_OPT"]="1"
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
dll=C.CDLL(str(pathlib.Path(sys.argv[2]).resolve()))
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_tick.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float]
dll.cst_world_enable.argtypes=[C.c_int]
dll.cst_world_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_net_stats.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
buf=C.create_string_buffer(2*1024*1024)
metrics=C.create_string_buffer(512)
def wait(fn):
    deadline=time.monotonic()+12
    while time.monotonic()<deadline:
        result=fn()
        if result:return result
        time.sleep(.05)
    raise AssertionError("timed out")
def snapshot():
    return buf.value.decode() if dll.cst_world_read(buf,len(buf))>0 else ""
def stats():
    if dll.cst_net_stats(metrics,len(metrics))<=0:return {}
    return dict(word.split("=",1) for word in metrics.value.decode().split()[1:])

try:
    check_banner(proc)
    with ExitStack() as stack:
        def conn(name):
            sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=5))
            stream=stack.enter_context(sock.makefile("rwb"))
            def cmd(s):
                stream.write((s+"\n").encode());stream.flush()
                return stream.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            return cmd
        host=conn("Host");viewer=conn("Viewer")
        assert host("POS marsh 0 0 0")=="OK POS"
        assert viewer("POS marsh 1 0 0")=="OK POS"
        packet="WPACK WBEGIN|WMETA 123 clear|"+"|".join(
            f"WENTITY {i} npc marsh none 1 2 3 1" for i in range(1,513))+"|WCOMMIT"
        assert host(packet)=="OK WPACK"
        original=host("WORLD")
        assert len(original)>10000
        assert viewer("NETREAD WORLD")=="ERR invalid_netread"
        assert viewer("NETCAPS")=="NETCAPS 1"
        assert viewer("NETREAD WORLD")==original
        assert viewer("NETREAD WORLD")=="NETSAME"
        assert viewer("WORLD")==original # old protocol remains full
        assert viewer("NETREAD HIDE")=="ERR invalid_netread"
        assert viewer("NETREAD NINVPUT bread")=="ERR invalid_netread"
        assert viewer("NETREAD DYNREAD")=="ERR invalid_netread"
        assert viewer("NETCAPS")=="NETCAPS 1" # renegotiation clears baseline
        assert viewer("NETREAD WORLD")==original
        delta=conn("Delta")
        # Four slots include Host, Viewer, Delta and the DLL Guest.
        assert delta("NETCAPS2")=="NETCAPS 2"
        assert delta("NETREAD WORLD")==original
        assert delta("NETREAD WORLD")=="NETSAME"
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert dll.cst_tick(b"marsh",2,0,0)
        wait(lambda:stats().get("cache")=="on")
        assert dll.cst_world_enable(1)
        # WorldState may age out a static snapshot. Until then an unchanged
        # response should be reused without changing the reconstructed bytes.
        wait(lambda:snapshot()==original)
        wait(lambda:int(stats().get("hits","0"))>0)
        assert int(stats()["saved_rx"])>=len(original)-7
        assert snapshot()==original
        changed=packet.replace("WMETA 123 clear","WMETA 124 clear",1)
        assert host(changed)=="OK WPACK"
        fresh=host("WORLD")
        assert fresh!=original
        assert viewer("NETREAD WORLD")==fresh
        patch=delta("NETREAD WORLD")
        assert patch.startswith("NETDELTA "),patch[:80]
        _,generation,base,prefix,suffix,size,base_hash,next_hash,middle=patch.split(" ",8)
        assert middle.endswith("#")
        middle=middle[:-1]
        assert int(generation)==1 and int(base)==len(original)
        prefix,suffix,size=map(int,(prefix,suffix,size))
        reconstructed=original[:prefix]+middle+(original[-suffix:] if suffix else "")
        assert reconstructed==fresh and len(reconstructed)==size
        def fingerprint(value):
            h=14695981039346656037
            for b in value.encode():
                h=((h^b)*1099511628211)&((1<<64)-1)
            return h
        assert int(base_hash)==fingerprint(original) and int(next_hash)==fingerprint(fresh)
        assert delta("NETCAPS")=="NETCAPS 1"
        assert delta("NETREAD WORLD")==fresh
        wait(lambda:snapshot()==fresh)
        assert host("HIDE")=="OK HIDE"
        wait(lambda:snapshot().startswith("WORLD ") and " | E " not in snapshot())
        assert viewer("NETREAD WORLD")!="NETSAME"
        assert int(stats()["rpc"])>0 and int(stats()["rx"])>0
    print("PASS: negotiated exact reuse, changed snapshots, baseline reset, legacy commands, mutation exclusion and bridge metrics")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
