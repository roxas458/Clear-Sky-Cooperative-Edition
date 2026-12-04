"""Loopback server regression using synthetic dialogue identifiers."""
import pathlib
import socket
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager
from server_ready import wait_ready

exe=pathlib.Path(sys.argv[1]).resolve()

@contextmanager
def peer(port):
    with socket.create_connection(("127.0.0.1",port),timeout=5) as sock:
        with sock.makefile("rwb") as stream:
            def cmd(line):
                time.sleep(.11)
                stream.write((line+"\n").encode("ascii"));stream.flush()
                return stream.readline().decode("ascii").strip()
            yield cmd

with tempfile.TemporaryDirectory() as td:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0));port=sock.getsockname()[1]
    process=subprocess.Popen([str(exe),"127.0.0.1",str(port),"Host","--campaign","dialogue_test","2"],
                             cwd=td,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
        wait_ready(process,port)
        with peer(port) as h,peer(port) as g:
            assert h("JOIN Host").startswith("OK JOIN ")
            assert g("JOIN Guest").startswith("OK JOIN ")
            for p in (h,g):
                assert p("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            empty="DIALOG1 0 0 0 0 0 - - - - -"
            greeting="1 1 15 2 marsh topic greeting - -"
            answer="2 1 15 1 marsh topic reply topic 3"
            assert g("DIALOGUEREAD")==empty
            assert g("DIALOGUE "+greeting)=="ERR dialogue_owner_or_revision"
            assert h("DIALOGUE "+greeting)=="OK DIALOGUE"
            assert g("DIALOGUEREAD")=="DIALOG1 1 "+greeting
            assert h("DIALOGUE "+answer)=="OK DIALOGUE"
            assert g("DIALOGUEREAD")=="DIALOG1 1 "+answer
            assert h("DIALOGUE "+greeting)=="ERR dialogue_owner_or_revision"
            assert h("DIALOGUE "+answer.replace("reply","different"))=="ERR dialogue_owner_or_revision"
            assert g("POSEPROFILE garbage 0 0 0 0 0 0 csky 1").startswith("STATE ")
            assert g("DIALOGUEREAD")==empty
            assert g("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            assert h("DIALOGUE "+answer.replace("marsh","garbage"))=="ERR dialogue_map"
            assert h("DIALOGUE "+answer+" extra")=="ERR dialogue_arguments"
            assert h("DIALOGUE 3 0 0 0 - - - - -")=="OK DIALOGUE"
            assert g("DIALOGUEREAD")=="DIALOG1 1 3 0 0 0 - - - - -"
            time.sleep(5.2)
            assert g("DIALOGUEREAD")==empty
    finally:
        if process.poll() is None:process.kill()
        process.wait(timeout=5)
print("PASS dialogue ownership, choice, map isolation, close and expiry")
