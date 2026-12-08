"""Manual loopback regression and measured synthetic 8/16/32 peer workloads."""
import concurrent.futures
import json
import pathlib
import socket
import statistics
import subprocess
import sys
import tempfile
import time
from contextlib import ExitStack, contextmanager

@contextmanager
def peer(port):
    with socket.create_connection(("127.0.0.1",port),timeout=5) as s,s.makefile("rwb") as f:
        def cmd(line):
            f.write((line+"\n").encode("ascii"));f.flush()
            raw=f.readline(8192)
            if not raw.endswith(b"\n"):raise RuntimeError("Missing or oversized response")
            return raw.decode("ascii").strip()
        yield cmd

def run(exe,slots):
    with tempfile.TemporaryDirectory() as td:
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        proc=subprocess.Popen([exe,"127.0.0.1",str(port),"Host","--replication-lab",str(slots)],
                              cwd=td,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        try:
            deadline=time.monotonic()+8
            while True:
                if proc.poll() is not None:raise RuntimeError("Lab server exited")
                try:
                    with peer(port) as c:
                        if c("LABINFO").startswith(f"LABINFO 1 {slots} 0 "):break
                except OSError:pass
                if time.monotonic()>=deadline:raise RuntimeError("Lab not ready")
                time.sleep(.05)
            with ExitStack() as stack:
                peers=[stack.enter_context(peer(port)) for _ in range(slots)]
                for i,c in enumerate(peers):
                    assert c(f"LABJOIN P{i}").startswith("OK LABJOIN ")
                    assert c(f"LABPOSE 1 marsh {i} 0 0")=="OK LABPOSE 1"
                with peer(port) as c:
                    assert c("LABJOIN Extra")=="ERR lab_full"
                    assert c("JOIN Host")=="ERR lab_join_required"
                    for _ in range(6):assert c("LABINFO").startswith("LABINFO 1 ")
                    assert c("LABINFO")=="ERR lab_rate"
                first=peers[0]("LABREAD 2 10")
                assert " | 2 P1 1 1 0 0 | 3 P2 1 2 0 0" in first
                assert peers[1]("LABPOSE 2 cordon 1 0 0")=="OK LABPOSE 2"
                assert "P1 " not in peers[0]("LABREAD 2 10")
                assert peers[1]("LABPOSE 2 marsh 1 0 0")=="ERR lab_sequence"
                def work(i,c):
                    rtts=[]
                    for seq in range(3,13):
                        start=time.perf_counter()
                        assert c(f"LABPOSE {seq} marsh {i} 0 0")==f"OK LABPOSE {seq}"
                        reply=c("LABREAD 16 100")
                        assert reply.startswith("LABSTATE 1 ")
                        assert int(reply.split("|")[0].split()[-1])<=16
                        rtts.append((time.perf_counter()-start)*1000)
                        time.sleep(.05)
                    return rtts
                with concurrent.futures.ThreadPoolExecutor(max_workers=slots) as pool:
                    futures=[pool.submit(work,i,c) for i,c in enumerate(peers)]
                    samples=sorted(x for f in futures for x in f.result())
                assert peers[0]("LABINFO").split()[3:5]==[str(slots),str(slots)]
            deadline=time.monotonic()+5
            while True:
                with peer(port) as c:
                    if c("LABINFO").split()[3]=="0":break
                if time.monotonic()>=deadline:raise RuntimeError("Lab slots leaked")
                time.sleep(.05)
            with peer(port) as c:
                assert c("LABJOIN Reconnect").startswith("OK LABJOIN ")
            assert not (pathlib.Path(td)/"cst_campaigns").exists()
            return {"slots":slots,"samples":len(samples),"pose_read_pair_p50_ms":round(statistics.median(samples),3),
                    "pose_read_pair_p95_ms":round(samples[max(0,(95*len(samples)+99)//100-1)],3)}
        finally:
            if proc.poll() is None:proc.kill()
            proc.wait(timeout=5)

if __name__=="__main__":
    exe=str(pathlib.Path(sys.argv[1]).resolve())
    print(json.dumps({"scope":"loopback synthetic replication only","gameplay_validated":False,
                      "results":[run(exe,n) for n in (8,16,32)]},indent=2))
