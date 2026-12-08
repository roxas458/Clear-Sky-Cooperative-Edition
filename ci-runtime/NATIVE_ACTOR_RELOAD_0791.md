# 0.79.1 Native Actor Reload Fix (source milestone)

Build 103 host log: quicksave successfully loaded in 11.941 s, then
"[CSCE reload] simulator restart returned; waiting for normal ready gate",
then assertion g_actor in Actor_Network.cpp:66. The shutdown trace
confirms the primary-thread assertion but does not identify its caller.

Pinned OpenXRay Actor() verifies g_actor before returning it. Therefore
a conditional such as !Actor() is not a nullable guard. CST dialogue
capture, guest dialogue request/hold and inventory-give UI now inspect
the native nullable pointer, after level and single-player checks.
Do not change the engine's Actor() assertion or normal save serialization.

Reload now has a distinct AwaitingActor phase after simulator return.
Only a normal eligible frame with a present, non-destroying native
control actor can release that phase. No cooperative replication or
HUD reallocation during the wait. Dialogue and choice caches are cleared
before the old world is removed. Native engine spawning is not blocked.
Log the actual gate release to distinguish simulator completion from
actor readiness.

Standalone C++17 regression compiled with -O2 -DNDEBUG -Wall -Wextra
-Werror -pedantic: passed 1000 missing-actor observations, early actor
observation, late native actor, repeated reload, stop and app shutdown.
Updated the existing save_reload_guard fixture for the two-stage gate.
Full generated preflight, Windows build and in-game acceptance are pending.
No exact assertion caller proved; other native actor users may still
need review. Test host and guest quickload, dead-player reload, successive
same-map loads, and verify gate release and peer recovery in both logs.
No animation or performance policy changes; distribution stays 0.79.0.
