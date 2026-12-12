"""Summarize one launch per CSCE participant. Never upload logs or echo raw lines."""
import argparse
import json
from pathlib import Path
import re
import sys

COUNTER = re.compile(r"\b([a-z_]+)=(\d{1,18})\b")
ACTOR = re.compile(r"\bExpression\s*:\s*g_actor\b", re.I)
READY = re.compile(r"\[CSCE reload\] native actor ready; releasing cooperative gate incarnation=(\d{1,20})\b")


def analyse(lines, min_reloads=0, min_peers=0):
    totals = dict.fromkeys(("reload_started", "reload_ready", "animation_events", "animation_retries",
                            "unavailable_cycles", "perf_windows", "bone_forced", "bone_native", "bone_exact",
                            "peak_bones_us", "party_exits", "dialogue_events", "story_compares",
                            "story_differences", "npc_samples", "npc_far_peak", "peak_pose_rtt_ms"), 0)
    peers = set()
    flags, missing = set(), set()
    last_actor = 0
    phase = "idle"
    bridge = False
    for raw in lines:
        # All markers are ASCII even on Windows-1251 game installations.
        line = raw.decode("ascii", "replace")
        if "FATAL ERROR" in line.upper():
            flags.add("fatal_error")
        if ACTOR.search(line):
            flags.add("actor_assertion")
        if "[CSCE" not in line:
            continue
        if "[CSCE] network bridge started" in line:
            bridge = True
        if "[CSCE] bridge initialization failed" in line:
            flags.add("bridge_init_failed")
        if "[CSCE reload] begin" in line:
            if phase != "idle":
                missing.add("superseded_reload")
            phase = "restart"
            totals["reload_started"] += 1
        elif "[CSCE reload] simulator restart returned" in line:
            if phase != "restart":
                missing.add("missing_reload_begin")
            phase = "waiting"
        elif "[CSCE reload] native actor ready" in line:
            match = READY.search(line)
            if not match:
                missing.add("missing_actor_serial")
            elif phase != "waiting":
                missing.add("missing_restart_marker")
            elif int(match[1]) <= last_actor:
                flags.add("actor_serial_reused")
            else:
                totals["reload_ready"] += 1
                last_actor = int(match[1])
            phase = "idle"
        fields = {k: int(v) for k, v in COUNTER.findall(line)}
        if "[CSCE] native player ready:" in line and fields.get("peer"):
            peers.add(fields["peer"])
            if phase != "idle":
                flags.add("remote_before_actor_ready")
        elif "[CSCE player animation]" in line:
            totals["animation_events"] += 1
            totals["animation_retries"] += fields.get("retry", 0)
            totals["unavailable_cycles"] += int("selected=unavailable" in line)
        elif "[CSCE perf remote]" in line:
            keys = ("bone_forced", "bone_native", "bone_exact")
            if not all(key in fields for key in (*keys, "bones_peak_us")):
                missing.add("incomplete_bone_metrics")
                continue
            totals["perf_windows"] += 1
            for key in keys:
                totals[key] += fields[key]
            totals["peak_bones_us"] = max(totals["peak_bones_us"], fields["bones_peak_us"])
        elif "[CSCE NPC position summary]" in line and "far" in fields:
            totals["npc_samples"] += 1
            totals["npc_far_peak"] = max(totals["npc_far_peak"], fields["far"])
        elif "[CSCE story] missing=" in line:
            totals["story_compares"] += 1
            totals["story_differences"] += int(any(fields.get(key, 0) for key in
                ("missing", "extra", "shape", "objectives", "unknown")))
        elif "[CSCE travel] Team accepted exit" in line:
            totals["party_exits"] += 1
        elif "[CSCE dialogue choice]" in line or "[CSCE dialogue]" in line:
            totals["dialogue_events"] += 1
        elif "[CSCE net] NET " in line:
            totals["peak_pose_rtt_ms"] = max(totals["peak_pose_rtt_ms"], fields.get("pose_rtt_ms", 0))
    if not bridge:
        missing.add("no_bridge_start")
    if phase != "idle":
        missing.add("reload_unfinished")
    if totals["reload_ready"] < min_reloads:
        missing.add("too_few_completed_reloads")
    if len(peers) < min_peers:
        missing.add("too_few_peer_ids")
    if min_peers and not totals["perf_windows"]:
        missing.add("no_remote_timings")
    return dict(totals, distinct_peer_ids=len(peers), findings=sorted(flags), incomplete=sorted(missing))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--min-reloads", type=int, default=0)
    parser.add_argument("--min-peers", type=int, default=0, choices=range(4))
    args = parser.parse_args()
    if len(args.logs) > 4 or args.min_reloads < 0:
        parser.error("Use 1 to 4 logs and a nonnegative reload count")
    reports = []
    try:
        if len(set(p.resolve() for p in args.logs)) != len(args.logs):
            parser.error("Use one distinct log per client")
        for path in args.logs:
            with path.open("rb") as stream:
                reports.append(analyse(stream, args.min_reloads, args.min_peers))
    except OSError:
        parser.error("Cannot read a log file")
    print(json.dumps({"gameplay_validated": False, "clients": reports}, indent=2))
    if any(row["findings"] for row in reports):
        return 1
    return 2 if any(row["incomplete"] for row in reports) else 0


if __name__ == "__main__":
    sys.exit(main())
