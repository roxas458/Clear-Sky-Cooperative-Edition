"""Cross-map census TCP/bridge integration regression."""
from server_banner import check_banner
import ctypes as C
import socket, subprocess, sys, time
from contextlib import ExitStack
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
bridge=C.CDLL(sys.argv[2])
bridge.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
bridge.cst_tick.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float]
bridge.cst_clear_pose.argtypes=[]
bridge.cst_status.argtypes=[C.c_char_p,C.c_uint]
bridge.cst_world_role.argtypes=[]
bridge.cst_world_enable.argtypes=[C.c_int]
bridge.cst_world_read.argtypes=[C.c_char_p,C.c_uint]
bridge.cst_zone_enable.argtypes=[]
bridge.cst_zone_submit.argtypes=[C.c_char_p]
bridge.cst_zone_read.argtypes=[C.c_char_p,C.c_uint]
bridge.cst_stop.restype=None
buf=C.create_string_buffer(32768)
def wait(fn):
    for _ in range(160):
        value=fn()
        if value:return value
        time.sleep(.05)
    raise AssertionError("timed out")
def snapshot():return buf.value.decode() if bridge.cst_zone_read(buf,len(buf))>0 else ""

def verify_reload_order():
    # Hold the bridge's WORLD response while queuing a same-map unload and
    # fresh position. Releasing it must not resurrect the old snapshot.
    with socket.socket() as listener:
        listener.bind(("127.0.0.1",0))
        listener.listen()
        listener.settimeout(4)
        assert bridge.cst_start(b"127.0.0.1",listener.getsockname()[1],b"Host")
        try:
            sock,_=listener.accept()
            with sock, sock.makefile("rwb") as stream:
                sock.settimeout(4)

                def expect(command):
                    actual=stream.readline().decode().strip()
                    assert actual==command, (command,actual)

                def reply(response):
                    stream.write((response+"\n").encode())
                    stream.flush()

                expect("JOIN Host")
                assert bridge.cst_tick(b"marsh",1,0,0)
                reply("OK JOIN 1 1")
                expect("POSSTATE marsh 1 0 0")
                assert bridge.cst_world_enable(1)
                reply("STATE 1")
                expect("WORLD")
                assert bridge.cst_clear_pose()
                assert bridge.cst_tick(b"marsh",2,0,0)
                reply("WORLD 18 1")
                expect("HIDE")
                assert bridge.cst_world_read(buf,len(buf))==0
                reply("OK HIDE")
                expect("POSSTATE marsh 2 0 0")
                # Delay the old actor's response until *after* a second
                # reload starts. It must not publish host authority or flags.
                assert bridge.cst_clear_pose()
                reply("STATE 1 | P 2 OldPeer marsh 9 0 0 | F stale_task 1")
                expect("HIDE")
                assert bridge.cst_world_role()==0
                bridge.cst_status(buf,len(buf))
                assert b"OldPeer" not in buf.value and b"stale_task" not in buf.value,buf.value
                reply("OK HIDE")
                expect("STATE2")
                reply("STATE 1 | F stale_task 1")
                expect("STATE2")
                assert bridge.cst_world_role()==0
                assert not bridge.cst_world_submit(b"WBEGIN\nWMETA 9 rain\nWCOMMIT")
                assert bridge.cst_tick(b"marsh",3,0,0)
                reply("STATE 1")
                expect("POSSTATE marsh 3 0 0")
                reply("STATE 1 | P 1 Host marsh 3 0 0")
                wait(lambda:bridge.cst_world_role()==2)
                bridge.cst_status(buf,len(buf))
                assert b"Host marsh 3" in buf.value
        finally:
            bridge.cst_stop()

try:
    check_banner(server)
    verify_reload_order()
    with ExitStack() as stack:
        def conn(name):
            sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
            f=stack.enter_context(sock.makefile("rwb"))
            def cmd(s):
                f.write((s+"\n").encode());f.flush();return f.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            return cmd
        host=conn("Host");guest=conn("Guest")
        assert host("POS marsh 0 0 0")=="OK POS"
        assert guest("POS cordon 0 0 0")=="OK POS"
        scan="ZONEPUT marsh 123 456 100 2 1 1 1 A cordon 1 1 0 0 1 2 R mutant flesh flesh_1 cordon - - 0 7 1 0 1 0 1 R squad group squad_1 cordon - - 0 8 1 0 1 1 0"
        assert guest(scan)=="ERR host_only"
        assert host(scan)=="OK ZONEPUT"
        v=guest("ZONEREAD");assert v.startswith("ZONE ") and "flesh_1" in v and "squad_1" in v
        assert host(scan.replace("marsh","cordon",1))=="ERR invalid_zone"
        assert host(scan.replace("0 7 1","0 100 1"))=="ERR invalid_zone"
        assert guest("ZONEREAD")==v
        assert bridge.cst_start(b"127.0.0.1",port,b"Tester")
        assert bridge.cst_tick(b"garbage",1,0,0)
        wait(bridge.cst_zone_enable)
        assert not bridge.cst_zone_submit(scan.encode())
        wait(lambda:"squad_1" in snapshot())
        assert host("POS garbage 0 0 0")=="OK POS"
        wait(lambda:snapshot().endswith(" 0"))
        assert host("POS marsh 0 0 0")=="OK POS"
        assert host(scan)=="OK ZONEPUT"
        wait(lambda:"flesh_1" in snapshot())
        assert host("HIDE")=="OK HIDE"
        wait(lambda:snapshot().endswith(" 0"))
        assert host("POS marsh 0 0 0")=="OK POS"
        assert host(scan)=="OK ZONEPUT"
        time.sleep(5.5)
        assert guest("ZONEREAD").endswith(" 0")
        bridge.cst_stop()
    print("PASS: same-map unload ordering, stale world reply, cross-map census, authority, map reset and expiry")
finally:
    bridge.cst_stop();server.terminate();server.wait(timeout=5)
