"""Real TCP named-campaign identity continuity; no game engine required."""
import pathlib,socket,subprocess,sys,tempfile,time
from contextlib import contextmanager
from server_ready import wait_ready
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as root:
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
    p=subprocess.Popen([exe,"127.0.0.1",str(port),"Host","--campaign","actor_life","4"],cwd=root,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    @contextmanager
    def peer(name):
        with socket.create_connection(("127.0.0.1",port),timeout=5) as s,s.makefile("rwb") as f:
            def cmd(line):
                f.write((line+"\n").encode("ascii"));f.flush();return f.readline().decode().strip()
            join=cmd("JOIN "+name).split();assert join[:2]==["OK","JOIN"],join
            yield cmd,int(join[2])
    def life(cmd,who):
        result=cmd("ACTORLIFE").split("|")
        assert result[0].strip().startswith("ACTORLIFE 1 ")
        return next((row.split() for row in result[1:] if int(row.split()[0])==who),None)
    def pose(cmd,who,inc=1,alive=1,map="marsh"):
        reply=cmd(f"POSEACTOR2 {map} 0 0 0 0 1 0 csky {alive} 0 {inc}")
        assert reply.startswith("STATE "),reply
        row=life(cmd,who);assert row is not None
        return row
    try:
        wait_ready(p,port)
        with peer("Host") as (h,hid):
            with peer("Guest") as (g,gid):
                first=pose(g,gid,2);slot=first[1];assert int(slot)>0 and first[-1]=="loaded"
                host=pose(h,hid,1)
                assert h("NATIVEINVPUT 0 1 marsh 1 1 1 3 bandage 900 1 0 E 65535 65535")=="OK NATIVEINV"
                assert g("NATIVEINVPUT 0 2 marsh 0 1 0 E 65535 65535")=="OK NATIVEINV"
                observed=h(f"NATIVEINVREAD {hid}")
                revision=observed.split()[4]
                command=f"NATIVEGIVECHECK {gid} {host[2]} {first[2]} {revision} 3"
                assert h(command).startswith("NATIVEGIVECHECK 1 "),h(command)
                assert h(f"NATIVEGIVECHECK {gid} {host[2]} {first[2]} {revision} 99")=="ERR native_give_item"
                assert h("NATIVEGIVECHECK -1 1 1 1 3")=="ERR native_give_request"
                assert h(f"NATIVEINVREAD {hid}")==observed
                request=command.replace("NATIVEGIVECHECK","NATIVEGIVEREQUEST")+" 1"
                pending=h(request)
                assert " pending bandage 900" in pending,pending
                assert h(request)==pending
                assert g("NATIVEGIVEINBOX").startswith("NATIVEGIVEINBOX 1 1 | ")
                decision=f"NATIVEGIVEDECIDE {hid} {host[2]} 1 "
                assert h(decision+"accept")=="ERR native_give_recipient"
                approved=g(decision+"accept")
                assert " approved bandage 900" in approved,approved
                assert g(decision+"accept")==approved
                assert h(request)==approved
                assert h(f"NATIVEINVREAD {hid}")==observed
                assert h("POSEACTOR2 marsh 10 0 0 0 1 0 csky 1 0 1").startswith("STATE ")
                assert " invalidated " in h(decision+"status")
                assert g(decision+"accept")=="ERR native_give_not_pending"
                assert h(command)=="ERR native_give_distance"
                pose(h,hid,1)
                select=f"NATIVEGIVESELECT {gid} {first[2]} 0 marsh 3 bandage 900 1 0"
                assert h(select+" 2").startswith("NATIVEGIVESTATE 1 ")
                assert " pending bandage 900" in h(select+" 2")
                assert h(select.replace("900","800")+" 3")=="ERR native_give_item_changed"
                assert " cancelled " in h(f"NATIVEGIVEDECIDE {hid} {host[2]} 2 cancel")
                assert h(f"NATIVEINVREAD {hid}")==observed
                assert pose(g,gid,2)[2]==first[2]
                dead=pose(g,gid,2,0);assert dead[-1]=="dead" and dead[2]!=first[2]
                alive=pose(g,gid,2);assert alive[-1]=="loaded" and alive[2]!=dead[2]
                assert g("HIDE")=="OK HIDE"
                assert life(h,gid)[-1]=="hidden"
                assert g("POSEACTOR2 marsh 0 0 0 0 1 0 csky 1 0 1")=="ERR actor_binding"
                new=pose(g,gid,2);assert new[2]!=alive[2]
                time.sleep(3.2)
                assert life(h,gid)[-1]=="stale"
                recovered=pose(g,gid,2);assert recovered[2]!=new[2]
                changed=pose(g,gid,2,map="cordon");assert changed[2]!=recovered[2]
            for _ in range(50):
                if life(h,gid) is None:break
                time.sleep(.05)
            else:raise AssertionError("Disconnected actor still registered")
            with peer("Guest") as (g,newid):
                fresh=pose(g,newid)
                assert newid!=gid and fresh[1]==slot and fresh[2]!=changed[2]
    finally:
        if p.poll() is None:p.kill()
        p.wait(timeout=5)
print("PASS native actor lifecycle and durable participant identity")
