"""Named-campaign control plane: no native actor or gameplay JOIN."""
import pathlib,socket,subprocess,sys,tempfile,time
from contextlib import ExitStack
from server_ready import wait_ready
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as root:
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
    p=subprocess.Popen([exe,"127.0.0.1",str(port),"Host","--campaign","pre_test","2"],cwd=root,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
        wait_ready(p,port)
        with ExitStack() as stack:
            def peer():
                s=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=5))
                f=stack.enter_context(s.makefile("rwb"))
                last_send=0.0
                def cmd(line):
                    nonlocal last_send
                    # Keep this functional test below the server's 12 requests/s
                    # control-plane limit; the rate gate has its own unit test.
                    time.sleep(max(0.0,last_send+0.11-time.monotonic()))
                    last_send=time.monotonic()
                    f.write((line+"\n").encode("ascii"));f.flush()
                    return f.readline().decode().strip()
                return cmd
            h,g,x=peer(),peer(),peer()
            assert g("PREJOIN Guest").startswith("PRELOBBY 1 ")
            assert x("PREJOIN Other")=="ERR pre_full"
            assert h("PREJOIN Host").startswith("PRELOBBY 1 ")
            assert x("SERVERINFO 1").split()[7:9]==["0","2"]
            def rev(c):return c("PREREAD").split()[2]
            assert g("PRESTART "+rev(g))=="ERR host_only"
            assert h("PRESTART "+rev(h))=="ERR pre_not_ready"
            assert h("PREREADY "+rev(h)+" 1").startswith("PRELOBBY ")
            assert g("PREREADY "+rev(g)+" 1").startswith("PRELOBBY ")
            assert h("PRESTART "+rev(h)).split()[5]=="1"
            assert h("PRECOMMIT "+rev(h))=="ERR pre_not_prepared"
            assert h("PREENTER "+rev(h)).startswith("PRELOBBY ")
            assert h("PRECOMMIT "+rev(h)).startswith("PRELOBBY ")
            assert g("PREENTER "+rev(g)).startswith("PRELOBBY ")
            assert g("PRECOMMIT "+rev(g)).startswith("PRELOBBY ")
            assert h("JOIN Host")=="ERR pre_connection"
            ht=h("PRETICKET "+rev(h)).split()
            gt=g("PRETICKET "+rev(g)).split()
            assert ht[0]==gt[0]=="TICKET1" and len(ht[1])==len(gt[1])==64 and ht[1]!=gt[1]
            assert h("PREPLAN "+gt[1])=="ERR campaign_plan"
            assert h("PREPLAN "+ht[1])=="BOOT1 pre_test 0 0 0"
            assert g("PREPLAN "+gt[1])=="BOOT1 pre_test 0 0 0"
            assert g("PREGET "+gt[1]+" 1 0")=="ERR campaign_chunk"
            assert x("JOIN Host")=="ERR handoff_reserved"
            assert x("HANDOFF Host "+gt[1])=="OK HANDOFF"
            assert x("JOIN Host")=="ERR handoff_invalid"
            assert x("HANDOFF Host "+ht[1])=="OK HANDOFF"
            assert x("JOIN Host").startswith("OK JOIN ")
            y=peer()
            assert y("HANDOFF Guest "+gt[1])=="OK HANDOFF"
            assert y("JOIN Guest").startswith("OK JOIN ")
            assert peer()("SERVERINFO 1").split()[7:9]==["2","2"]
            # Even after a real game JOIN, the control socket cannot become one.
            assert g("JOIN Guest")=="ERR pre_connection"
            assert g("PREREAD")=="ERR pre_member"
    finally:
        if p.poll() is None:p.kill()
        p.wait(timeout=5)
print("PASS named pre-session without gameplay JOIN")
