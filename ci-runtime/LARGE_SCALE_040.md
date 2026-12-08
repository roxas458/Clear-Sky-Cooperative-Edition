# CST 0.40.0 — Large Scale Multiplayer: measurement milestone

## Scope
The four-player gameplay/transport admission cap is unchanged. Increasing one constant would break the party, story, inventory, actor, save and UI assumptions. This source milestone adds instrumentation and a bounded real-server loopback benchmark; it does not claim support for eight, sixteen or thirty-two game players. No dedicated engine simulation, native remote actors, authentication or public server deployment is added.

## Transport metrics
LOADINFO 1 (after JOIN, raw TCP, not a game console command) reports schema 1 and:
joined, configured slots, active socket handlers, peak active handlers, accepted handlers, processed requests, application request bytes, successfully transmitted application response bytes, NETSAME replies, ERR replies, failed sends, cumulative request processing microseconds, maximum request processing microseconds.

The counters are process lifetime atomics and individually consistent; the sample is not a transactional snapshot of all counters. Byte counters include a newline per complete request/reply, not TCP/IP overhead or partial failed sends. Processing time includes server command dispatch, cache work and lock waiting but excludes socket reads/writes. Active handlers include unjoined sockets; they are not players. The query itself is counted after the snapshot. No personal data is included. This instrumentation measures work, not CPU utilization or frame time. POSEACTOR is now included in the existing client RTT measurement.

## Manual benchmark
After a successful manual build, in a separate disposable test environment:
    py -3 csce_scale_benchmark.py bin/csce_server.exe --rounds 10

The script starts its own loopback server on an ephemeral port in a temporary directory, creates four synthetic joined peers and exercises 0, 4, 8, 16 and 32 concurrent read-only SERVERINFO observers. The latter never send JOIN. Each player sends bounded POSEACTOR updates and negotiated PARTYREAD queries. A fifth join must fail; disconnect cleanup must return admission to zero before the next phase. The script does not use external hosts, modify the original game, or create persistent production campaigns. Reports include p50, p95, p99 and max request RTT and process-lifetime counters. Optional --out writes a new JSON file; existing files are not overwritten. No performance threshold is asserted without a baseline. This is not a distributed load test or engine/gameplay test.

## Promotion gates
1. Run manual CI and fix any accumulated overlay/compiler regressions since 0.30.0. Run the loopback benchmark and inspect actual RTT and counters.
2. Validate dedicated runtime, real remote actors, stable authoritative world registry, quest behavior and save recovery with two and four real clients.
3. Add authenticated sessions and bounded connection admission before wider deployment.
4. Introduce a single negotiated capacity contract for server, bridge, UI, inventory, story, party, checkpoints and actor registry. Add parser and serialization tests for each new capacity.
5. Implement per-client relevance and bounded replication budgets. Measure engine CPU, memory, frame time, bandwidth, reconnect and map transitions with eight real clients, then sixteen and thirty-two. No automatic promotion based on status-only observer results.

Manual CI remains workflow_dispatch only. No build or benchmark has been run for this source update.
