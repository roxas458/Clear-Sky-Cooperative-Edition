# CST 0.65.5 — Join in Progress

The native Join by IP path now distinguishes an idle named campaign lobby
from an active named campaign with a connected designated host, loaded
world, free seat, healthy persistence and a published checkpoint.

The active-campaign control path PRELIVE reserves one guest at a time,
without registering a gameplay player or stopping the host. The reservation
binds the host connection ID, exact guest name and published checkpoint
revision. It reuses PREENTER, PRECOMMIT, PRETICKET, PREPLAN and PREGET,
then requires PRESEAL before gameplay admission. The server checks the
host/revision context on control requests and again on gameplay JOIN.
Changing the checkpoint or losing the original host aborts the attempt.
An unsealed disconnected reservation is removed; a sealed ticket expires
after the normal 120-second ticket lifetime. Other legacy joins cannot
consume the reserved seat; designated-host reconnect remains possible.

## Test procedure

Use identical experimental builds and disposable installations on a trusted
LAN. Start a named campaign as host, load the world and publish a recent
stable checkpoint using the existing campaign publish command. Keep the
host playing. A guest with a unique name selects Cooperative / Join by IP
(or a server in the browser), opens the lobby and selects Enter game.
The existing worker downloads and checks the published file, prepares
the isolated guest profile, and restarts only the joining client into
the selected save. Verify both gameplay connections and journal/world
alignment. Repeat with a full server, a missing checkpoint, cancellation,
host disconnect and publication of a new checkpoint during preparation.

## Limitations

This is checkpoint-based late admission, not cloning the exact live native
world. A published checkpoint may lag behind the host's current position,
quest state or NPC simulation. No automatic fresh save on join, native
quest-state merge, persistent independent guest actor, or automatic world
reconciliation beyond existing experimental systems is introduced. Existing
first-start reservations must finish before a late entrant can reserve a seat.
Only one late join is prepared at a time. The joining client's technical
restart remains. Access controls and existing campaign capacity still apply.

## Validation

Portable C++17 admission regression compiled and passed locally with
-Wall -Wextra -Wno-misleading-indentation -Werror -pedantic -O2 -pthread.
Exact Git blob hashes checked: 119ec7024f7578d85a8d98eaf25930d424948924
(csce_pre_session.hpp), 2e94e9067124f065359c9261e1469131d0af7615
(csce_live_join_test.cpp). The loopback server regression is registered in
manual Windows CI but has not been executed. Full Windows compilation and
in-game tests remain pending. No automatic build requested.
