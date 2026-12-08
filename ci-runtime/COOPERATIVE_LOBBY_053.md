# CST 0.50.3 — Cooperative Lobby

After both clients load a level and join through their existing bridge, open F9 in the pause menu and navigate to Lobby. R marks ready, U marks not ready, Enter requests session release (host only), G reopens/reset readiness (host only). The host can release only when all joined members are alive, reporting the same loaded map and individually ready. The server validates current roster and revision; stale commands are rejected, not retried automatically. Join, leave, unload or an observed map/life change invalidates readiness and release. Loading/stale presence is unavailable. The participant limit remains four.

This is a live-session coordination lobby, not a pre-game room: it does not prevent individual game movement, automatically load saves or start a native shared world. It uses the existing joined socket and separate lobby state, not story journal readiness. The next global 0.60 milestone should separate pre-level session transport from local engine loading, introduce a session lifecycle and reconnect contracts, and validate native actor/world ownership before advertising seamless play. Do not equate server release with gameplay validation.

Unit and real TCP tests are registered. No compilation or gameplay testing performed for this revision. Build only on explicit request through ci/BUILD_REQUEST.txt or workflow_dispatch.
