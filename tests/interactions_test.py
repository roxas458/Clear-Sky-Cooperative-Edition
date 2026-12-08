"""CST 0.14 server and DLL interaction telemetry regression."""
import ctypes as C
import socket
import subprocess
import sys
import time
from contextlib import ExitStack

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0))
    port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
bridge=C.CDLL(sys.argv[2])
bridge.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
bridge.cst_tick.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float]
bridge.cst_interact_enable.argtypes=[]
bridge.cst_interact_submit.argtypes=[C.c_char_p]
bridge.cst_interact_read.argtypes=[C.c_char_p,C.c_uint]
bridge.cst_stop.restype=None
buf=C.create_string_buffer(16384)
def wait(fn):
    for _ in range(160):
        v=fn()
        if v:return v
        time.sleep(.05)
    raise AssertionError("timed out")
def snapshot():
    if bridge.cst_interact_read(buf,len(buf))>0:return buf.value.decode()
    return ""
try:
    assert "Clear Sky Together 0.79.0" in server.stdout.readline()
    with ExitStack() as stack:
        def conn(name):
            sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
            f=stack.enter_context(sock.makefile("rwb"))
            def cmd(s):
                f.write((s+"\n").encode());f.flush();return f.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            return sock,f,cmd
        hs,hf,host=conn("Host")
        gs,gf,guest=conn("Guest")
        assert host("POS marsh 0 0 0")=="OK POS"
        assert guest("POS marsh 1 0 0")=="OK POS"
        door="51 door physic_object door_1 101 1 2 3 0 0 0.75 1"
        zone="52 zone anomaly zone_1 0 2 2 3 2 0 0 0"
        box="53 box inventory_box box_1 0 3 2 3 2 5 0 0"
        scan="INTERSCAN marsh 3 "+door+" "+zone+" "+box
        assert guest(scan)=="ERR host_only"
        assert host(scan)=="OK INTERSCAN"
        before=guest("INTERREAD")
        assert before.startswith("INTER ") and "marsh 3" in before and "box_1" in before
        assert host(scan.replace("0.75 1","1.75 1"))=="ERR invalid_interactions"
        assert host(scan.replace("52 zone","51 zone"))=="ERR invalid_interactions"
        assert host(scan.replace("marsh","cordon"))=="ERR invalid_interactions"
        assert guest("INTERREAD")==before
        assert guest("POS cordon 1 0 0")=="OK POS"
        assert guest("INTERREAD").endswith("0 - 0")
        assert guest("POS marsh 1 0 0")=="OK POS"
        assert host("POS cordon 0 0 0")=="OK POS"
        assert guest("INTERREAD").endswith("0 - 0")
        assert host("POS marsh 0 0 0")=="OK POS"
        assert host(scan)=="OK INTERSCAN"
        assert bridge.cst_start(b"127.0.0.1",port,b"Tester")
        assert bridge.cst_tick(b"marsh",1,0,0)
        wait(bridge.cst_interact_enable)
        assert not bridge.cst_interact_submit(scan.encode())
        wait(lambda:"box_1" in snapshot())
        assert host(scan.replace("0.75 1","0.25 1"))=="OK INTERSCAN"
        wait(lambda:"0.25 1" in snapshot())
        assert host("HIDE")=="OK HIDE"
        wait(lambda:snapshot().endswith("0 - 0"))
        assert host("POS marsh 0 0 0")=="OK POS"
        assert host(scan)=="OK INTERSCAN"
        wait(lambda:"box_1" in snapshot())
        time.sleep(4.5)
        wait(lambda:snapshot().endswith("0 - 0"))
        bridge.cst_stop()
    print("PASS: interaction snapshots, host authority, validation, map transitions, expiry and DLL transport")
finally:
    bridge.cst_stop()
    server.terminate()
    server.wait(timeout=5)
