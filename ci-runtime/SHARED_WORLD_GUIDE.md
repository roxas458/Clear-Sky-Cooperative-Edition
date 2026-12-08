# CST 0.31.0 — Shared World Foundation (experimental)

## Installation
Keep the original Clear Sky 1.5.10 patches and fsgame.ltx. This distribution deliberately excludes the generic OpenXRay resource archive and filesystem configuration. If xpatch_openxray_plus.db was installed from 0.30.0, move only that added file out of patches. Keep the separately installed compatible Clear Sky gamedata. See the [OpenXRay installation guide](https://github.com/OpenXRay/xray-16/wiki/%5BEN%5D-How-to-install-and-play#installation-on-clear-sky). Back up the entire working installation and profiles before copying the new binaries. Use matching builds on both PCs and a trusted private network.

## Begin from one checkpoint
1. Host starts and loads a new game. Guest loads a temporary game on the same map to establish a connection.
2. Host makes a manual save named CST_Start (Latin letters) and enters `cst_campaign publish CST_Start` in the game console. Check `cst_campaign status`.
3. Guest enters `cst_campaign fetch` and checks `cst_campaign status`. After the received message, guest loads the newly received save through the original Load Game menu.
4. Host reloads CST_Start. Test on the same location and compare the two lists. Use `cst_alife` on guest, or Full HUD. Share the report, not personal paths or IPs.

This workflow reduces differences in initial NPC registries but does not guarantee identical ongoing simulations. The checkpoint transfer does not merge individual progress or automatically load saves. Do not overwrite irreplaceable saves.

## Report
NPC matched/host count, missing/extra, ambiguous, unknown identities, models, groups, life, protected.
Missing or extra objects are not automatically spawned or deleted; no matching by proximity or raw runtime ID. A unique identity match is not proof of complete synchronization. Native path targets are bounded and checked against the engine's graph; protected story/script/dialog/enemy states retain their local controllers. Idle leases only suppress decision-making and expire. Test reconnect, map change, and expiry.
