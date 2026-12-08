# CST 0.42.1 — Build Stabilization

No new gameplay features or build certification. At the time of this change no newer manual build than the failed 0.31.0 run had been recorded. Fixes are based on source review: the 0.40 overlay inserted POSEACTOR RTT classification a second time after 0.34; remove the duplicate. Several newer TCP tests no longer block indefinitely on a banner line; a bounded loopback SERVERINFO version check verifies the server is listening. Not every historical fixture has been migrated.

## Manual workflow
In Actions > CST Windows alpha build > Run workflow, choose branch cst/0.16.4-lan. Set source_only=true to extract the base archive, check the pinned upstream, run the source/package fixture gates and apply all overlays without building binaries. The generated-source manifest records hashes and exact commit IDs, with compiled=false and gameplay_validated=false. A successful source-only job produces a source-diagnostics artifact, not an installable release. For the full manual Windows build set source_only=false (default). The original compiler, CTest, wire, engine and package gates remain mandatory. No automatic push trigger.

## Remaining
No source-only or full workflow was run for this change. A successful source-only run verifies generation, not C++ compilation or gameplay. The previous confirmed working game build remains 0.30.0. If generation fails, use the first failing step and exact error; if compilation fails, use its first diagnostic. Do not skip tests or treat 0.42.1 as a beta. Native player replication, world authority and unified A-Life still require actual engine implementation and gameplay verification.
