# CST 0.65.4 — Shared Quest Progression

This development update builds on the existing STORYSCAN/STORYREAD journal,
objective comparison, PDA follow and named checkpoint reference/recovery.
It does not introduce a second independent quest protocol.

Native GametaskManager.cpp increments a change generation after a task
grant and state change return from the original code. The engine hook
requests an earlier scan on a changed generation, with a minimum 250-ms
scan interval and existing 750-ms periodic fallback. The existing bridge
publishes the latest journal on its usual schedule. No new network polling
channel or remote task callbacks are added.

The campaign panel shows main-story quest completions reported by the host
versus the subset with identical known objective states in complete journals
from every current participant on the same map. It distinguishes missing,
incomplete, unknown and different reports; absence is never completion.
The cst_story progress command reads the fresh server snapshot and lists
each host storyline quest, its root state (0 failed, 1 active, 2 completed,
x unknown), matched/total players, differences and unavailable reports.
Side quests remain in the existing journal but are excluded from this
summary. PDA selection itself is not counted as quest completion.

This is observed progress, not authoritative execution of quest scripts.
The host's completion does not automatically complete a guest's native task.
No remote rewards, info portions, quest grants, Lua or forced saves. The
existing checkpoint-based recovery remains the supported experimental way
to recover diverged progress; it copies the host save rather than merging
individual character states.

Local portable C++17 model test with synthetic journals passed under
-Wall -Wextra -Werror -pedantic -O2. The exact Git blobs match the locally
tested files: 558db4807f81b9092a5cdeb107a2092be8f327be (header),
b99ccaebc1f88ee50bda97125ddc26a33e8b5c38 (test).
A second integration test exercises the existing actual story Store,
serialized snapshot, convergence and missing/partial members. It is
registered in CTest, but not executed in this session. The accumulated
native overlays and real gameplay remain unverified. No build was requested.

After a successful Windows build, use identical disposable installations.
Join the same shared checkpoint, use cst_story progress on both peers,
perform a normal quest change on the host, compare the report, and verify
that a mismatched guest is not marked complete. Recheck after disconnect,
map transition and loading a checkpoint.
