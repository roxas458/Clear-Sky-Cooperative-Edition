# CST 0.60.1 — Session Stabilization

Pre-level room now distinguishes PREENTER (prepare) from PRECOMMIT (server-confirmed handoff). The original menu remains open until COMMIT_OK arrives after explicit UI acknowledgement. No automatic replay of conflicting mutation requests. Pending but uncommitted departures invalidate release. Committed departures preserve the current cohort, subject to the existing release timeout and other unconfirmed departures. The helper rechecks the room before spawning the launcher; failure after engine exit requires reopening the game. This still does not reserve a real gameplay JOIN slot or prove seamless launch.

The room removes members that have not sent a valid accepted command/read for over 12 seconds, when a subsequent room operation runs. The normal helper polls every second and keeps its lease during the bounded engine-exit wait. Rejoin obtains a new room ID and clears readiness. A stale connection cannot remove a new member with the same name. The server disconnects a client whose membership is no longer present.

UI checks self identity and nondecreasing revision, requires the expected IPC phase before exit, times out pending requests and offers explicit Retry connection with the last validated setup. Back closes the control pipes; retry never automatically starts the game. Existing idle server remains available; no automatic deletion of campaign saves. The helper verifies required files before starting. Unit/TCP regression fixtures expanded; Windows compilation and actual gameplay remain unverified.

Next: 0.61.0 — separate control-to-game admission contract, reconnect and profile lifecycle. No increase to the four-player gameplay limit. Builds on explicit request only.
