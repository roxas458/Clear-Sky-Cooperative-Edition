"""Offline diagnostic fixtures, with a privacy check for the actual CLI."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile

probe = Path(__file__).resolve().parents[1] / "ci-runtime" / "csce_playtest.py"
start = b"[CSCE] network bridge started\n"
begin = b"[CSCE reload] begin: invalidate old world before object removal\n"
restart = b"[CSCE reload] simulator restart returned; waiting for native actor and ready gate\n"
ready = b"[CSCE reload] native actor ready; releasing cooperative gate incarnation=13\n"
peer = b"[CSCE] native player ready: peer=2 local=15\n"
normal = start + begin + restart + ready + peer + (
    b"[CSCE perf remote] peer=2 calls=60 bones_peak_us=180 bone_forced=1 bone_native=9 bone_exact=50\n"
    b"[CSCE player animation] local=15 requested=idle selected=idle full_body=0 retry=0\n"
    b"[CSCE story] missing=0 extra=1 shape=0 objectives=0 unknown=0\n"
    b"[CSCE NPC position summary] count=16 outside=2 far=1 mean=0.100 max=0.500\n"
    b"[CSCE dialogue choice] sender=2 serial=3 key=PrivateFixture\xff\n"
    b"[CSCE net] NET cache=on pose_rtt_ms=124 tx=5 rx=6\n")


def check(code, *samples):
    with tempfile.TemporaryDirectory() as folder:
        paths = []
        for n, data in enumerate(samples):
            path = Path(folder) / f"PrivateFixture{n}.log"
            path.write_bytes(data)
            paths.append(path)
        result = subprocess.run([sys.executable, str(probe), "--min-peers", "1", "--min-reloads", "1",
                                 *paths], capture_output=True, check=False)
        assert result.returncode == code, (result.stderr, result.stdout)
        assert b"PrivateFixture" not in result.stdout + result.stderr
        output = json.loads(result.stdout)
        assert output["gameplay_validated"] is False
        return output["clients"]


rows = check(0, normal, normal, normal, normal)
assert len(rows) == 4 and all(r["reload_ready"] == 1 and not r["findings"] for r in rows)
assert rows[0]["bone_exact"] == 50 and rows[0]["story_differences"] == 1
assert rows[0]["npc_far_peak"] == 1 and rows[0]["peak_pose_rtt_ms"] == 124
assert "actor_serial_reused" in check(1, normal + begin + restart + ready)[0]["findings"]
assert "remote_before_actor_ready" in check(1, start + begin + peer)[0]["findings"]
assert "reload_unfinished" in check(2, normal + begin + restart)[0]["incomplete"]
assert "no_bridge_start" in check(2, b"")[0]["incomplete"]
fatal = check(1, normal, b"FATAL ERROR\r\n[error]Expression : g_actor\r\n")[1]
assert fatal["findings"] == ["actor_assertion", "fatal_error"]
print("PASS log diagnostics, truncated reloads, assertion detection and redaction")
