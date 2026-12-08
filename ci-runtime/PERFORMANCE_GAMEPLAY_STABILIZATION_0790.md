# Clear Sky Together 0.79.0 — Performance & Gameplay Stabilization

Experimental source candidate integrating all nine 0.78.x milestones.
This is not a claim that the original host crash, lag or animation issues
are resolved in a real multiplayer session. No Windows binaries or ZIP
have been built for this candidate yet.

## Included changes

- 0.78.1 — save reload and stale pose reply guards.
- 0.78.2 — remote presentation cache and conservative bone refresh.
- 0.78.3 — buffered player movement and appearance continuity.
- 0.78.4 — player gait and animation phase selection.
- 0.78.5 — player identity, death/rejoin and respawn generation checks.
- 0.78.6 — native NPC goal retention and movement hysteresis.
- 0.78.7 — finite NPC animation occurrence confirmation.
- 0.78.8 — cached A-Life census ordering keys.
- 0.78.9 — protect active identities during bounded history eviction.

Package, native menu/HUD, server browser, launcher, build and ZIP verifier
identify the candidate as 0.79.0. Preserve the existing wire protocol,
campaign/save format, native AI safeguards, original resources and default
focus behavior. Existing four-player limit remains unchanged.
All milestone documents are mandatory in both package creation and verification.

## Validation performed during candidate preparation

Recompiled four standalone C++17 tests with -O2 -DNDEBUG -Wall -Wextra
-Werror: save_reload_guard, remote_frame_budget, census_order and
multiplayer_stability. All four passed with fixture inputs matching Git
blob identities. No complete generated-source preflight, CTest, Windows
engine compilation, archive packaging or live gameplay was performed.

## Required release gates

1. Explicit Windows validation build: all ordered overlays, generated
   preflight, beta audit, CTest and wire tests, pinned OpenXRay compilation
   and experimental ZIP/hash verification. No source-only push triggers it.
2. Install identical builds on both PCs in separate backed-up profiles
   using legitimate Clear Sky files; start through bin/xrEngine.exe.
3. Reproduce the original host death and last-save reload scenario; repeat
   for guest, same-map reload, map change, disconnect/rejoin and main menu.
4. Observe peer walking, running, crouching and idle transitions; compare
   NPC walking, sitting, standing and rest behavior near the same camp.
5. Compare FPS, frame-time and memory with the same scene, settings and
   clients; collect both OpenXRay logs, not just the guest log. Run a longer
   session to check lingering replicas and memory growth.
6. Verify campaign progress, save integrity and existing item-transfer
   behavior. Keep the candidate experimental until actual acceptance.

No forced coordinated save rollback or new automatic respawn mechanism.
The A-Life benchmark measures string-key calls in a synthetic fixture,
not real FPS. New movement thresholds remain provisional. Do not label
gameplay_validated true until real two-client evidence is available.
