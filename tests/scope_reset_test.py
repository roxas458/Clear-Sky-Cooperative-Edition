"""Four real TCP participants, including a same-level reload without an intervening read."""
from contextlib import ExitStack
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile

from server_banner import check_banner

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1", 0))
    port = reserve.getsockname()[1]


def peer(stack, name):
    sock = stack.enter_context(socket.create_connection(("127.0.0.1", port), timeout=5))
    stream = stack.enter_context(sock.makefile("rwb"))

    def command(line, expected=None):
        stream.write((line + "\n").encode("ascii"))
        stream.flush()
        result = stream.readline().decode("ascii").strip()
        if expected is not None and result != expected:
            raise AssertionError((name, line, result, expected))
        return result

    assert command("JOIN " + name).startswith("OK JOIN ")
    pose(command, 1)
    return command


def pose(command, generation, level="marsh"):
    assert command(f"POSEACTOR2 {level} 1 0 0 0 1 0 team 1 0 {generation}").startswith("STATE ")


def upload(host, payload):
    host(f"CHECKPOINT START {len(payload)}", "OK START")
    host("CHECKPOINT PUT 0 " + payload.hex(), "OK PUT")


empty_dialogue = "DIALOG1 0 0 0 0 0 - - - - -"
no_choice = "DIALOGCHOICE1 0 0 - -"
hold = "DIALOGUEGUEST 1 1 7 0 marsh - - - - guide stalker"
talk = "DIALOGUE 1 1 7 2 marsh topic greeting - -"
choice = "DIALOGCHOICE 1 marsh answer"
scene = "CUTSCENE 1 1 123 P1 marsh 1 2 3 0 0 1 0 1 0 75"
save = struct.pack("<III", 0xffffffff, 7, 123) + b"stable"

with tempfile.TemporaryDirectory() as root:
    server = subprocess.Popen([str(Path(sys.argv[1]).resolve()), "127.0.0.1", str(port),
                               "Host", "--campaign", "reload_test", "4"],
                              stdout=subprocess.PIPE, cwd=root, text=True)
    try:
        check_banner(server)
        with ExitStack() as stack:
            host, first, second, observer = [peer(stack, name) for name in ("Host", "First", "Second", "Observer")]
            first(hold, "OK DIALOGUE")
            second(hold, "ERR dialogue_busy")
            assert "guide stalker" in host("DIALOGUEREAD")
            first("HIDE", "OK HIDE")
            pose(first, 2)
            host("DIALOGUEREAD", empty_dialogue)
            second(hold, "OK DIALOGUE")
            pose(second, 2, "cordon")
            pose(second, 2)
            host("DIALOGUEREAD", empty_dialogue)
            first(hold, "ERR dialogue_busy")
            first(hold.replace("GUEST 1", "GUEST 2"), "OK DIALOGUE")
            host(talk, "OK DIALOGUE")
            host(scene, "OK CUTSCENE")
            first(choice, no_choice)
            observer("DIALOGCHOICE 0 - -", "DIALOGCHOICE1 2 1 marsh answer")
            assert "greeting" in observer("DIALOGUEREAD")
            assert " P1 marsh" in observer("CUTSCENEREAD")
            journal = "STORYSCAN marsh 1 intro 1 intro 0 1 112"
            host(journal, "OK STORYSCAN")
            first(journal, "OK STORYSCAN")
            assert " P 2 " in observer("STORYREAD")
            upload(host, save)
            host("CHECKPOINT COMMIT", "OK COMMIT")
            previous = observer("CHECKPOINT META")
            upload(host, save + b"incomplete")
            host("HIDE", "OK HIDE")
            pose(host, 2)
            host("CHECKPOINT COMMIT", "ERR checkpoint")
            assert " P " not in observer("STORYREAD")
            observer("CHECKPOINT META", previous)
            observer(f"CHECKPOINT GET {previous.split()[1]} 0", "DATA " + save.hex())
            host("DIALOGUEREAD", empty_dialogue)
            observer("DIALOGUEREAD", empty_dialogue)
            observer("CUTSCENEREAD", "CUT1 0 0 0 0")
            first(choice, no_choice)
            observer("DIALOGCHOICE 0 - -", no_choice)
            host(talk, "ERR dialogue_owner_or_revision")
            host(scene, "ERR cutscene_owner_or_revision")
            host(talk.replace("DIALOGUE 1", "DIALOGUE 2"), "OK DIALOGUE")
            host(scene.replace("CUTSCENE 1", "CUTSCENE 2"), "OK CUTSCENE")
            assert "greeting" in observer("DIALOGUEREAD")
            # A newer native generation alone must also retire the old map state.
            pose(host, 3)
            observer("CUTSCENEREAD", "CUT1 0 0 0 0")
            observer("DIALOGUEREAD", empty_dialogue)
    finally:
        server.terminate()
        server.wait(timeout=5)
print("PASS four-player dialogue contention, camera expiry, replay rejection and checkpoint rollback")
