# CST 0.74.7 Engine Lifecycle Fix

Build 73 (0.74.6) reported a late access violation in the original process
after scheduler destruction and a separate !m_game_graph assertion on exit
from an active game. These are distinct observed failures, not a proven
common root cause.

Test on a disposable campaign, with a backup of existing profiles:
1. Launch bin/xrEngine.exe and quit from the ordinary main menu.
2. Launch again, Cooperative -> Create/Continue; complete the handoff.
3. Confirm the original process exits without an error dialog and the new
   profile is opened exactly once. Preserve the staged-worker validation.
4. Exit while the level is active using the menu, and on a separate run
   close the game window. Repeat with a guest connected.
5. Repeat a host/guest disconnect and rejoin; keep the host server alive
   while any guest is playing, then verify idle shutdown with no players.
6. Check the save can be loaded again.

Collect cst_profiles/service_logs/cst_shutdown.<PID>.log,
cst_transition.<PID>.log, corresponding engine logs and any crash dialog.
The shutdown log must show task workers joined before filesystem destruction.
If an active level survived the quit event, it must show active level
shutdown complete before device shutdown begin. Absence of that fallback
marker is normal when the regular disconnect event already removed the level.
An access violation now includes fault origin (module and RVA) and optional
thread name. Record actual process exit codes; do not treat a successful
handoff as proof that the old process exited normally.

No forced process exit, no disabling assertions or swallowing exceptions.
Actual in-game verification is required.
