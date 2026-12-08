# CST 0.42.0 — Architecture Stabilization

## Reviewed source and concrete fixes

The original 0.10.0 source archive was inspected, including server.cpp and net.hpp, together with the later overlay scripts and selected pinned OpenXRay source. The original process() locks world.mutex after parsing the request. The 0.39 SERVERINFO early-return branch was inserted before that lock; it read the player map, campaign, checkpoint and actor registry concurrently with writers. This branch now acquires the same mutex in a separate scope, before reading any state, and returns before ordinary dispatch. It does not recursively lock the mutex.

The original listener admission cap was four/eight TCP sockets, inconsistent with the 0.40 benchmark (four game peers plus 32 status observers) and the 0.41 worker cap of 48. The existing accept-side connection counter now uses the single 48-socket limit before creating a thread. Remove the redundant handler-side early return, which bypassed the original decrement. Increase listen backlog accordingly. Over-capacity connections are closed without blocking the accept loop on a reply. This does not change the four-player gameplay cap. Set receive/send timeout options to 120 seconds on server sockets; these are per socket operation, not a guaranteed wall-clock deadline or comprehensive denial-of-service protection. Existing client timeouts remain unchanged.

Named campaigns with fewer than four slots previously could fill their last slot with a guest while the fixed host was absent. The join path now reserves that slot before committing participant registration. This does not evict anyone. Existing campaign data formats are unchanged.

Selected pinned OpenXRay menu code was also reviewed. ShowMain, ShowNewGame and ShowNetworkGame indexed element zero without checking the active list, integer selection lacked an upper bound and OnBtnClick dereferenced m_selected unconditionally. The overlay now resets selection on page changes, checks list emptiness and validates the selected index before dispatch. Invalid page selectors do not dereference a null vector. These are defensive changes; original resource loading errors still need diagnosis.

The release package regression explicitly rejects a staged cst_access.local file. Generated-source preflight checks the status lock, admission cap, absence of the redundant lease, native menu guards and current browser version. The manually invoked workflow runs a concurrent loopback regression with two synthetic players and 32 observers, including changing host visibility, host reservation and status consistency. No public target is contacted. The scale benchmark and all component build IDs are updated together.

## Verification boundaries

Source review and GitHub commit are not a successful Windows build. The complete overlay chain has not been generated/compiled or run here; selected engine anchors were inspected but remaining compilation or integration errors may exist. New tests are provided, not claimed passing. The last confirmed working game build was 0.30.0. A normal test run requires the matching Clear Sky-compatible resources and backed-up separate installations.

## Manual stabilization gates before any beta

1. Manually run Windows build workflow on cst/0.16.4-lan. Fix first failed overlay, compiler, unit or wire test; do not skip failures. Verify package manifest and install only into a separate test copy.
2. Verify original single-player menu, new game, save/load, and absence of unexpected changes to vanilla gameplay. Verify Cooperative menu, restart handoff, named campaign creation, direct IP and server list.
3. Two real players: confirm actual character visibility and movement, reconnect, transition, same host checkpoint, NPC differences and save/restore. Record logs without personal data or tokens.
4. Dedicated world probe: native A-Life must actually advance; prove engine-side remote actor creation and ownership. Then unify entity lifecycle and quest execution. Catalogues alone do not provide this.
5. Four real clients: measure actual stability and bandwidth. Only after a single verified world, secure transport and verified native actor saves should 8/16/32-player gameplay be attempted.

0.42 is an experimental stabilization milestone. Do not mark Cooperative Beta or public-server support as complete. CI remains workflow_dispatch only.
