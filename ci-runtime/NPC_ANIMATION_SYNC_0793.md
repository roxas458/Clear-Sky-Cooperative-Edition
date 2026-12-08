# 0.79.3 NPC Animation Synchronization (source milestone)

Build 103 guest log: 60 active [CSCE NPC playback] messages and 15 released
messages. Of those logged releases, 14 were lease_invalid (9 with
lease_time_valid=1 and generation_current=0, 5 with expired time), and
one was locomotion_pending. These are throttled messages, not the total
number of animation events. They do not prove all visible defects were
lease-related.

Two targeted corrections:
- The finite occurrence tracker already rejected tentative phase wraps,
  but grant alignment still used the raw phase. Use the accepted
  high-water phase for finite motion, including first alignment after
  a transient interruption that preserves the occurrence tracker.
  Confirmed new occurrences can still start at their newly accepted phase.
- A fresh pending observation of the exact same already-playing loop
  may carry the existing presentation across one adjacent generation.
  Require a live callback-free channel-0 blend, valid local definition,
  non-finite motion, native guards, stationary motion and the original
  deadline. Retain the previous seated handover rules. No deadline
  extension, replay on a missing blend, or acquisition of new authority.

Native script ownership, root motion, movement, NPC identity matching
and original lease expiry remain protected. No network format, snapshot
rate, renderer or performance policy changes. Locomotion animations
still follow the native movement controller.

Extended the existing npc_animation C++17 regression with accepted phase
and exact-loop handover checks. Standalone compilation with -O2 -DNDEBUG
-Wall -Wextra -Werror -pedantic passed, with matching Git blob identities.
Static integration guards added; full generated preflight and Windows
compilation not executed. Actual guest playback and performance must
be tested in game. Distribution remains 0.79.0; no automatic build.
