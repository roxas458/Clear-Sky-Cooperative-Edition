# 0.79.2 Guest Animation Recovery (source milestone)

Build 103 playtest: user reports broken guest-side animations and improved
FPS. The supplied guest log contains successful torso selections, but no
[CSCE player animation] messages (the prior logger only printed fallbacks).
The exact visual symptom and whether it affects NPCs or the remote host
model are not established by the logs alone.

The pinned OpenXRay SkeletonAnimated.cpp LL_PlayCycle implementation returns
nullptr for BI_NONE after attempting all partitions, regardless of success.
The native actor's PlayMotionByParts in animation_script_callback.cpp
explicitly checks each partition. Mirror this behavior for the remote
visual, requiring at least one successful start rather than assuming
all-part playback succeeded. Preserve existing full-body/torso ownership.

A failed locomotion start was cached for the requested state, preventing
retry until a different state. Failed torso starts had the same problem.
Schedule a retry at most every 250 ms for an unchanged state; a new request
can still start immediately. If a valid primary start fails and a fallback
works, retry the preferred candidate. Missing primary names with a working
fallback are not retried unnecessarily. Do not retain native blend pointers.
Clear recovery state on destruction. Log selected motion even for the first
successful primary selection per state; log recovery without per-frame spam.

This change applies to the remote player presentation on both clients;
it does not alter NPC authority, NPC animation, interpolation, cache policy,
bone invalidation policy or renderer settings. It is not a full native
animation or NPC synchronization fix.

Standalone C++17 test passed with -O2 -DNDEBUG -Wall -Wextra -Werror
-pedantic, including 250 pre-deadline observations, failed/successful
partition combinations, retry success and reset. Exact header/test blob
identities checked. Full generated preflight, Windows engine compilation
and two-client visual acceptance remain pending. Compare the next guest log
and actual walking/idle/crouch/jump and held-item transitions. Verify FPS
with the same settings. Distribution remains 0.79.0; no automatic build.
