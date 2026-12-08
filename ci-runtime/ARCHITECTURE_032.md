# CST 0.32.0 — Architecture Overhaul

## Scope and status

This is a source milestone, not a tested Windows build. The current server relays host-engine observations; it does not simulate the Zone on its own. Native actors, authoritative NPC replication, quest ownership, independent player saves, headless world and main-menu integration are later milestones. Do not expose this version to the public Internet. No player authentication or encrypted transport exists.

## Campaign boundary

A campaign is now a named server slot with a permanent catalog, a fixed host name and a separately configured 1–4 online slots. The existing hard protocol/engine cap of four is unchanged. Up to 256 distinct participant names can be registered across a campaign's lifetime. These slots are logical metadata, not trusted accounts. The current session assigns transient connection IDs; the catalog maps each active connection to a stable participant slot, restored across restart. Case-insensitive duplicates cannot occupy two slots simultaneously. Names must not be used to authorize private inventory or transfer ownership. Authentication must precede public access and individual player saves.

    csce_server.exe 127.0.0.1 27040 Host --campaign story_01 4

Start this command manually from the game root using bin\csce_server.exe. Existing --persistent and ephemeral mode remain unchanged. The command creates cst_campaigns/campaign_story_01/ with campaign.cst (catalog), session.cst (host owner), session.lock, checkpoint.cst and up to three prior checkpoint records once published, and stash.cst if used. The existing lock and checksummed atomic disk layer are reused. The slot, owner and slot count are fixed on creation; restart using the same parameters. Corruption rejects startup. No automatic migration from cst_persistent. Back up closed directories.

The launcher GUI still uses its existing legacy modes; use the raw server CLI and connect with matching clients over a trusted private network. Do not start a second server on the same address/port. Use a separate test installation and do not overwrite existing saves. The host still loads an original game save to supply the live simulation.

## New raw protocol requests (after JOIN)

- CAMPAIGNINFO -> CAMPAIGNINFO 1 <campaign> <owner> <phase> <online> <slots> <registered> <checkpoint_revision_or_0> <disk_status>
- CAMPAIGNPLAYER -> CAMPAIGNPLAYER 1 <stable_slot>
- CAMPAIGNROSTER -> CAMPAIGNROSTER 1 <count> <transport_id>:<stable_slot> ...

In legacy mode these return ERR no_campaign. No in-game console aliases yet. Phase is awaiting_host, awaiting_world, or host_relay. It describes the reported host map, not proof of game-world synchronization. No dedicated-world phase is exposed until a real engine backend exists.

## Next architecture gates

0.33: prove a standalone engine world process can load a Clear Sky campaign/map, tick A-Life and publish a world snapshot without a local player. Inspect native server game-type and actor lifecycle. Retain the host relay as fallback until proven.
0.34: native multiple actor entities, unique authority, join/leave lifecycle and validation; avoid moving the original single-player actor for each guest.
0.35: authoritative NPC/object IDs, server-side spawn/despawn, snapshot plus event ordering, relevance/streaming, no independent NPC creation in clients for replicated objects.
0.36: server-owned quest progression and script compatibility.
0.37: atomic campaign checkpoints and per-player character data bound to authenticated IDs, with recovery and compatibility checks.
0.38–0.39: original-style Cooperative menu, campaign selection, connection state and private server list.
0.40+: measure 8/16/32-player traffic, CPU, simulation budgets and actual multiplayer stability before increasing every parser and server cap. Authentication and access control are prerequisites for any public server.

Manual build policy: GitHub Actions workflow_dispatch only; do not build on push. All regression tests run only when the workflow is explicitly started. Keep the 0.31 resource packaging fix: preserve the game's own patches and fsgame.ltx, use Clear Sky-compatible gamedata.
