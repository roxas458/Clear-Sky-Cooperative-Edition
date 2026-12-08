"""Bounded local CST transport benchmark. Starts its own server on loopback.
No external targets, engine process, gameplay simulation or existing saves.
"""
import argparse
import concurrent.futures
import json
import pathlib
import socket
import statistics
import subprocess
import tempfile
import threading
import time
from contextlib import contextmanager, ExitStack


def expected_version():
    # The source-tree benchmark follows the release metadata. The standalone
    # copy included in the installation ZIP follows its package manifest.
    try:
        from release_package import VERSION
    except ModuleNotFoundError as error:
        if error.name != "release_package":
            raise
        manifest = pathlib.Path(__file__).resolve().with_name("CSCE_MANIFEST.json")
        return json.loads(manifest.read_text(encoding="utf-8"))["version"]
    return VERSION

def percentile(values, fraction):
    ordered=sorted(values)
    return round(ordered[max(0,min(len(ordered)-1,int(len(ordered)*fraction+0.999999)-1))],3)

def stats(values):
    return {"samples":len(values),"p50_ms":round(statistics.median(values),3),
            "p95_ms":percentile(values,.95),"p99_ms":percentile(values,.99),"max_ms":round(max(values),3)}

@contextmanager
def peer(port):
    with socket.create_connection(("127.0.0.1",port),timeout=4) as sock,sock.makefile("rwb") as stream:
        def cmd(line):
            start=time.perf_counter()
            stream.write((line+"\n").encode("ascii"));stream.flush()
            raw=stream.readline(4*1024*1024)
            if not raw.endswith(b"\n"):raise RuntimeError("Missing or oversized response")
            return raw.decode("ascii").strip(),(time.perf_counter()-start)*1000
        yield cmd

def loadinfo(cmd):
    line,_=cmd("LOADINFO 1")
    fields=line.split()
    names=("joined","slots","active","peak_active","accepted","requests","received","sent",
           "cache_hits","errors","send_failures","processing_us","peak_processing_us")
    if fields[:2]!=["LOADINFO","1"] or len(fields)!=len(names)+2:
        raise RuntimeError("Unsupported LOADINFO: "+line[:120])
    return dict(zip(names,map(int,fields[2:])))

def wait_ready(port,proc,version):
    deadline=time.monotonic()+12
    last="no response"
    while time.monotonic()<deadline:
        if proc.poll() is not None:raise RuntimeError(f"Server exited during startup: {proc.returncode}")
        try:
            with peer(port) as cmd:
                line,_=cmd("SERVERINFO 1")
                fields=line.split()
                if len(fields)==11 and fields[:3]==["SERVERINFO","1",version]:return
                last=line[:160]
        except (OSError,RuntimeError,UnicodeError) as error:last=f"{type(error).__name__}: {error}"
        time.sleep(.05)
    raise RuntimeError(f"CST {version} server did not become ready; last response: {last}")

def run(exe, rounds):
    version=expected_version()
    with tempfile.TemporaryDirectory(prefix="cst_scale_") as td:
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        proc=subprocess.Popen([str(exe),"127.0.0.1",str(port),"Host","--campaign","scale_test","4"],
            cwd=td,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        try:
            wait_ready(port,proc,version)
            results=[]
            for observers in (0,4,8,16,32):
                # Exactly four admitted game protocol peers; observers never JOIN.
                with ExitStack() as stack:
                    players=[stack.enter_context(peer(port)) for _ in range(4)]
                    for i,c in enumerate(players):
                        assert c("JOIN "+("Host" if not i else f"Player{i}"))[0].startswith("OK JOIN ")
                        assert c("NETCAPS")[0]=="NETCAPS 1"
                    with peer(port) as extra:
                        assert extra("JOIN Overflow")[0].startswith("ERR ")
                    barrier=threading.Barrier(4+observers,timeout=10)
                    def game(i,c):
                        barrier.wait()
                        times=[]
                        for tick in range(rounds):
                            reply,ms=c(f"POSEACTOR marsh {i+tick/10:.2f} 0 0 0 0 0 csky 1 {i} 1")
                            assert reply.startswith("STATE "),reply[:120]
                            times.append(ms)
                            reply,_=c("NETREAD PARTYREAD")
                            assert reply.startswith("PARTY ") or reply=="NETSAME",reply[:120]
                            time.sleep(.05)
                        return times
                    def observer():
                        with peer(port) as c:
                            barrier.wait()
                            times=[]
                            for _ in range(rounds):
                                reply,ms=c("SERVERINFO 1")
                                fields=reply.split()
                                assert len(fields)==11 and fields[:3]==["SERVERINFO","1",version] and fields[7:9]==["4","4"],reply[:120]
                                times.append(ms)
                                time.sleep(.1)
                            return times
                    start=time.perf_counter()
                    with concurrent.futures.ThreadPoolExecutor(max_workers=4+observers) as pool:
                        games=[pool.submit(game,i,c) for i,c in enumerate(players)]
                        queries=[pool.submit(observer) for _ in range(observers)]
                        pose=[ms for f in games for ms in f.result()]
                        status=[ms for f in queries for ms in f.result()]
                    m=loadinfo(players[0])
                    assert m["joined"]==4 and m["slots"]==4
                    assert m["peak_active"]>=4+observers
                    results.append({"game_peers":4,"status_observers":observers,"elapsed_s":round(time.perf_counter()-start,3),
                                    "pose_rtt":stats(pose),"status_rtt":stats(status) if status else None,
                                    "process_lifetime_counters":m})
                # Server socket cleanup is asynchronous. Do not start a new round
                # until all four joined peers have actually left.
                deadline=time.monotonic()+5
                while True:
                    with peer(port) as c:
                        line,_=c("SERVERINFO 1")
                        if line.split()[7:9]==["0","4"]:break
                    if time.monotonic()>=deadline:raise RuntimeError("Joined peers did not clean up")
                    time.sleep(.05)
            return {"version":version,"scope":"loopback TCP only; four synthetic joined peers, up to 32 status observers",
                    "rounds_per_peer":rounds,"gameplay_validated":False,"results":results}
        finally:
            if proc.poll() is None:proc.kill()
            proc.wait(timeout=5)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("server",type=pathlib.Path)
    p.add_argument("--rounds",type=int,default=10,choices=range(3,41),metavar="3..40")
    p.add_argument("--out",type=pathlib.Path)
    a=p.parse_args()
    report=run(a.server.resolve(),a.rounds)
    output=json.dumps(report,indent=2)+"\n"
    if a.out:
        with a.out.open("x",encoding="utf-8") as f:f.write(output)
    print(output,end="")

if __name__=="__main__":main()
