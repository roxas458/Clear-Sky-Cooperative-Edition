"""CST shared inventory regression through actual server and DLL."""
import ctypes as C
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
from concurrent.futures import ThreadPoolExecutor

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0))
    port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
bridge=C.CDLL(sys.argv[2])
bridge.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
bridge.cst_tick.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float]
bridge.cst_inventory_request.argtypes=[C.c_char_p]
bridge.cst_inventory_reply.argtypes=[C.c_char_p,C.c_uint]
bridge.cst_status.argtypes=[C.c_char_p,C.c_uint]
bridge.cst_stop.restype=None
buf=C.create_string_buffer(8192)
def wait(fn):
    for _ in range(160):
        v=fn()
        if v:return v
        time.sleep(.05)
    raise AssertionError("timed out")
def revision(view):return int(view.split()[1])
def count(view,kind,key):
    for part in view.split("|")[1:]:
        p=part.split()
        if p[0]==kind and p[1]==key:return int(p[2])
    return 0
def response():
    if bridge.cst_inventory_reply(buf,len(buf))>0:return buf.value.decode()
    return ""
def command(s):
    wait(lambda: bridge.cst_inventory_request(s.encode()))
    return wait(response)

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
        assert guest("POS marsh 2 0 0")=="OK POS"
        v=host("INVREAD");r=revision(v)
        assert count(v,"C","bread")==8
        # Both race against the same revision; only one mutation can succeed.
        with ThreadPoolExecutor(max_workers=2) as pool:
            a=pool.submit(host,f"INVDO {r} take bread 8")
            b=pool.submit(guest,f"INVDO {r} take bread 8")
            outcomes=[a.result(),b.result()]
        assert sum(x.startswith("OK INV ") for x in outcomes)==1
        assert outcomes.count("ERR stale_inventory")==1
        h=host("INVREAD");g=guest("INVREAD")
        assert count(h,"B","bread")+count(g,"B","bread")==8 and count(h,"C","bread")==0
        owner=host if count(h,"B","bread") else guest
        recipient=guest if owner==host else host
        target=2 if owner==host else 1
        assert owner(f"INVDO {revision(owner('INVREAD'))} offer {target} bread 3 10").startswith("OK INV ")
        o=recipient("INVREAD");offer=int(next(p.split()[1] for p in o.split("|")[1:] if p.strip().startswith("O ")))
        assert owner(f"INVDO {revision(o)} accept {offer}")=="ERR not_recipient"
        assert recipient(f"INVDO {revision(o)} accept {offer}").startswith("OK INV ")
        assert count(recipient("INVREAD"),"B","bread")==3
        assert "credits=90" in recipient("INVREAD")
        assert "credits=110" in owner("INVREAD")
        assert recipient(f"INVDO {revision(recipient('INVREAD'))} accept {offer}")=="ERR no_offer"
        assert owner(f"INVDO {revision(owner('INVREAD'))} put bread 6")=="ERR insufficient_items"
        # Native ground catalogue is independent of test cache and writable only by host.
        scan="INVSCAN marsh 1 43 bread 1 2 3 0.9"
        assert guest(scan)=="ERR host_only"
        assert host(scan)=="OK INVSCAN"
        assert "G 43 bread 1 2 3" in guest("INVGROUND")
        assert host("INVSCAN marsh 1 43 bread 1 2 3 2")=="ERR invalid_scan"
        assert "G 43 bread" in guest("INVGROUND")
        assert host("POS cordon 0 0 0")=="OK POS"
        assert guest("INVGROUND")=="GROUND - 0"
        assert host("POS marsh 0 0 0")=="OK POS"
        assert host(scan)=="OK INVSCAN"
        # Exercise asynchronous bridge with third real connection.
        assert bridge.cst_start(b"127.0.0.1",port,b"Tester")
        assert bridge.cst_tick(b"marsh",1,0,0)
        def ready():
            bridge.cst_status(buf,len(buf));return b"Tester marsh" in buf.value
        wait(ready)
        s=command("INVREAD")
        r=revision(s)
        assert command(f"INVDO {r} take bandage 2").startswith("OK INV ")
        s=command("INVREAD")
        assert count(s,"B","bandage")==2 and count(s,"C","bandage")==10
        assert host(scan)=="OK INVSCAN"
        assert "G 43 bread" in command("INVGROUND")
        bridge.cst_stop()
        wait(lambda: count(host("INVREAD"),"C","bandage")==12)
        # Disconnect returns all virtual stock, and cancels outstanding offers.
        assert owner(f"INVDO {revision(owner('INVREAD'))} offer {target} bread 2 0").startswith("OK INV ")
        gf.close();gs.close()
        wait(lambda: count(host("INVREAD"),"C","bread")+count(host("INVREAD"),"B","bread")==8 and " | O " not in host("INVREAD"))
        v=host("INVREAD")
        assert count(v,"C","bread")+count(v,"B","bread")==8
    print("PASS: atomic shared inventory, revision race, escrow, credits, permissions, native ground catalogue, DLL, disconnect refunds")
finally:
    bridge.cst_stop()
    server.terminate()
    server.wait(timeout=5)
