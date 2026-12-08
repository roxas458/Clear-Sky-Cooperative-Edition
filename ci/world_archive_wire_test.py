"""Restart a named server; archived observations must never become live authority."""
import pathlib,socket,struct,subprocess,sys,tempfile
from contextlib import contextmanager
from server_ready import wait_ready
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as root:
    @contextmanager
    def server():
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        p=subprocess.Popen([exe,"127.0.0.1",str(port),"Host","--campaign","world_archive","4"],
                           cwd=root,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        try:
            wait_ready(p,port);yield port
        finally:
            if p.poll() is None:p.kill()
            p.wait(timeout=5)
    @contextmanager
    def peer(port,name):
        with socket.create_connection(("127.0.0.1",port),timeout=5) as s,s.makefile("rwb") as f:
            def cmd(line):
                f.write((line+"\n").encode("ascii"));f.flush();return f.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            assert cmd("POS marsh 0 0 0")=="OK POS"
            yield cmd
    def feed(h,alive=1):
        assert h(f"ZONEPUT marsh 123 456 100 1 1 0 0 1 R npc stalker one marsh - - 0 7 1 1 {alive} 0 0")=="OK ZONEPUT"
        assert h("DYNPUT marsh 1 clear - 0 10 1 1 ground bread bread01 0 1 0 0 0 1 1 0 0")=="OK DYNPUT"
    def publish(h):
        data=struct.pack("<III",0xffffffff,7,128)+b"A"*16
        assert h(f"CHECKPOINT START {len(data)}")=="OK START"
        assert h("CHECKPOINT PUT 0 "+data.hex())=="OK PUT"
        assert h("CHECKPOINT COMMIT")=="OK COMMIT"
        return h("CHECKPOINT META").split()[1]
    with server() as port:
        with peer(port,"Host") as h,peer(port,"Guest") as g:
            rev=publish(h)
            assert h("WORLDARCHIVE CAPTURE "+rev)=="ERR archive_wait_world"
            feed(h)
            assert g("WORLDARCHIVE CAPTURE "+rev)=="ERR host_only"
            assert h("WORLDARCHIVE CAPTURE "+rev)=="OK WORLDARCHIVE "+rev
            expected=g("WORLDARCHIVE STATUS")
            assert expected.startswith("WORLDARCHIVE 1 BOUND ")
    with server() as port:
        with peer(port,"Host") as h,peer(port,"Guest") as g:
            assert g("WORLDARCHIVE STATUS")==expected
            assert g("WORLDARCHIVE COMPARE")=="ERR archive_wait_world"
            assert g("DYNREAD").split()[2]=="0"
            assert g("ZONEREAD").split()[2]=="0"
            feed(h,0)
            assert g("WORLDARCHIVE COMPARE")==f"WORLDCOMPARE 1 {rev} 1 1 0 1 0 0 1"
            publish(h)
            assert g("WORLDARCHIVE STATUS").startswith("WORLDARCHIVE 1 STALE ")
print("PASS durable world archive and live-state isolation after restart")
