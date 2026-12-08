"""Real loopback server regression; synthetic camera observations, not gameplay."""
import pathlib
import socket
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager
from server_ready import wait_ready

exe = pathlib.Path(sys.argv[1]).resolve()

@contextmanager
def peer(port):
    with socket.create_connection(("127.0.0.1", port), timeout=5) as sock:
        with sock.makefile("rwb") as stream:
            def cmd(line):
                time.sleep(.11)
                stream.write((line+"\n").encode("ascii"))
                stream.flush()
                return stream.readline().decode("ascii").strip()
            yield cmd

with tempfile.TemporaryDirectory() as td:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0))
        port=sock.getsockname()[1]
    process=subprocess.Popen([str(exe),"127.0.0.1",str(port),"Host","--campaign","cutscene_test","2"],
                             cwd=td,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
        wait_ready(process,port)
        with peer(port) as h,peer(port) as g:
            assert h("JOIN Host").startswith("OK JOIN ")
            assert g("JOIN Guest").startswith("OK JOIN ")
            assert g("CUTSCENEREAD")=="CUT1 0 0 0 0"
            assert g("CUTSCENE 1 1 123")=="ERR cutscene_owner_or_revision"
            assert h("CUTSCENE 1 1 123")=="OK CUTSCENE"
            assert g("CUTSCENEREAD")=="CUT1 1 1 1 123"
            assert h("CUTSCENE 1 1 124")=="ERR cutscene_owner_or_revision"
            assert h("CUTSCENE 1 0 0")=="OK CUTSCENE"
            assert g("CUTSCENEREAD")=="CUT1 1 1 0 0"
            assert h("CUTSCENE 1 1 123")=="ERR cutscene_owner_or_revision"
            assert h("CUTSCENE 2 1 456")=="OK CUTSCENE"
            assert g("CUTSCENEREAD")=="CUT1 1 2 1 456"
            assert h("CUTSCENE 2 0 456")=="ERR cutscene_arguments"
            assert g("CUTSCENEREAD extra")=="ERR cutscene_arguments"
            time.sleep(5.2)
            assert g("CUTSCENEREAD")=="CUT1 0 0 0 0"
            assert h("CUTSCENE 2 0 0")=="OK CUTSCENE"
            assert g("CUTSCENEREAD")=="CUT1 1 2 0 0"
            assert h("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            assert g("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            pose=" P1 marsh 1 2 3 0 0 1 0 1 0 75"
            assert h("CUTSCENE 3 1 789"+pose)=="OK CUTSCENE"
            assert g("CUTSCENEREAD")=="CUT1 1 3 1 789"+pose
            assert g("POSEPROFILE garbage 0 0 0 0 0 0 csky 1").startswith("STATE ")
            assert g("CUTSCENEREAD")=="CUT1 1 3 1 789"
            assert g("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            time.sleep(1.6)
            assert g("CUTSCENEREAD")=="CUT1 1 3 1 789"
            assert h("CUTSCENE 3 1 789 P1 marsh 1 2 3 0 0 1 0 0 1 75")=="ERR cutscene_arguments"
    finally:
        if process.poll() is None:process.kill()
        process.wait(timeout=5)
print("PASS host-authoritative camera state, completion, stale expiry and malformed requests")
