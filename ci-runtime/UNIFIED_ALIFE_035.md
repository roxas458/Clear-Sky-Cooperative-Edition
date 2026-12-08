# CST 0.35.0 — Unified A-Life: server observation catalogue

## Implemented
The server now derives two independently scoped catalogues from existing validated host-only ZONEPUT and DYNPUT snapshots:
- A: cross-map A-Life census (NPCs, mutants, squads), identified by the existing kind/section/story-or-name key.
- D: currently loaded dynamic objects (zones, doors, boxes, artefacts and ground items), using the existing dynamic key.

IDs A1, D1, etc. are distinct across streams and allocated monotonically for the lifetime of a single server process. They are NOT native object IDs, durable save IDs, or proof of the same object on a different client. Map scope, graph signature, authority changes, unload and expiry invalidate the corresponding epoch. Existing host-only validation, snapshots and reconciliation remain unchanged. No extra engine scan is required. Incomplete snapshots mark absent rows unobserved, never confirm disappearance; two consecutive complete scans without a unique key are required before emitting not_observed. Duplicate keys invalidate their current binding without a destruction event. Reappearing retired/ambiguous keys receive new IDs. Bounded storage cannot be used to infer missing entities. Observed/changed/not_observed events are informational, not native spawn/despawn. The catalogue does not include every kind of engine entity.

## Read-only raw protocol (after JOIN)
UAINFO A or D -> UAINFO 1 <feed> <epoch> <revision> <owner> <scope> <complete> <visible> <retained> <duplicate_keys> <overflow>

UAPAGE <feed> <epoch> <revision> <offset> <count> -> UAPAGE 1 <feed> <epoch> <revision> <offset> <returned> <visible_total> followed by | rows: id kind section name map story graph online alive members state. Count 1–128. Query UAINFO first. Restart a paginated read after ERR ua_revision. A row is visible only if present uniquely in the latest validated scan. Dynamic online/alive values are presence placeholders, not health data.

UAEVENTS <feed> <epoch> <after> -> UAEVENTS 1 <feed> <epoch> <last_sequence> <count> | seq type id. Read up to 128 retained events; after=0 requests retained history, not every event since server creation. For a missed nonzero cursor return ERR ua_history_gap where detectable. Rebaseline on epoch change. No in-game console aliases or remote entity mutations.

## Remaining gates
This is NOT a unified running simulation. The host still owns its original world, and clients may run their own A-Life. Native dedicated probe and remote CActor creation remain unvalidated/unimplemented. Never create or destroy entities based solely on catalogue disappearance or name matches. Next steps require native entity identity and creation packets, authoritative lifecycle, script/quest ownership and engine-side client replication. Four-player cap and private network restriction unchanged. No build/test execution requested; manual CI includes unit and TCP regression cases.
