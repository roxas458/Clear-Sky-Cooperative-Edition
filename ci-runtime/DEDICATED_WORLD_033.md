# CST 0.33.0 — Dedicated World

## Scope

The new source milestone isolates the native world process from the current CST TCP relay and tests whether the actual Clear Sky A-Life scheduler advances in OpenXRay's dedicated mode. It is not a validated headless campaign server and cannot accept remote CST actors yet. The relay continues to use host authority. WORLDBACKEND (raw protocol, after JOIN) reports that explicitly; a probe cannot promote itself to authority.

## Native source findings

Pinned OpenXRay e973013044fd9afcfa4eb214a811988d14b71a0d:

- src/xrEngine/x_ray.cpp: -dedicated sets GEnv.isDedicatedServer; -start forwards the remaining command to the console.
- res/gamedata/scripts/ui_main_menu.script: original new-game command is start server(all/single/alife/new) client(localhost).
- src/xrGame/game_sv_single.cpp and alife_simulator.cpp: A-Life creation uses /alife with single game type and loads the original spawn/save.
- src/xrGame/Level_start.cpp and Level_network_start_client.cpp: even single-player startup uses direct client connection and client loading phases. Dedicated rendering mode does not remove that dependency.
- src/xrGame/alife_graph_registry.cpp: the active level registry is selected using the registered actor. Do not remove the actor or bypass assertions to obtain an artificial success.
- src/xrGame/xrServer.cpp: OnCL_QueryHost returns false for single game type. Native multiplayer actor/session work is needed.
- src/xrGame/alife_update_manager.cpp: actual update_switch/update_scheduled calls drive the native simulation. The opt-in probe records completed scheduler cycles and native game time, not synthetic TCP counters.

## Manual runtime experiment after a successful manual Windows build

Use a separate backed-up Clear Sky 1.5.10 installation with the matching compatibility gamedata, original patches and fsgame.ltx. Do not run this against the only copy of a valuable campaign. Python 3 is required.

    py -3 csce_world_probe.py --seconds 90

Optional: copy an existing save to the isolated probe profile, leaving the original untouched:

    py -3 csce_world_probe.py --save "C:\path\example.sav" --seconds 120

The supervisor creates a unique cst_world_probes/probe_* directory and a separate cst_probe_*.ltx alias file. It clears inherited CST_ environment settings, starts only its own engine process with -dedicated and -cst_world_probe, and uses the original direct localhost single-player launch path. It does not connect to the TCP relay or open a public server. After the observation window it terminates only its child process; the disposable profile may contain incomplete saves. Do not treat them as production checkpoints. If the engine requires a graphics context or an actor and fails, preserve the probe log rather than bypassing the failure. Run on a trusted private network.

report.json records the last native tick count, game time, object registry count, registry actor flag and local entity flag, native failure, and whether the probe observed monotonic progress. At least two samples with increasing tick count and game time and nonempty registries are required. A fatal error or premature nonzero exit invalidates progress. No log or one heartbeat is insufficient. Report flags are observations, not proof of complete actor independence. A local direct client may still exist even if no local entity is observed. multiplayer_ready is always false.

## Gates for promotion

1. New-game native simulation progresses in dedicated mode without a human-controlled host.
2. A copied real save loads and ticks; document registry actor/local entity dependency and crashes.
3. Prove persistence and clean engine shutdown; design server-owned checkpoint authority.
4. Introduce native remote player actors with unique lifecycles and safe ownership. No cloned standalone world.
5. Connect engine world events to the network authority layer, then enforce one canonical NPC/object registry across clients.

Do not expose a public server or increase the four-player protocol cap on the basis of probe results. Authentication, native actor ownership, relevance filtering and measured performance are prerequisites. Existing modes, old save formats and manual-only CI remain unchanged.
