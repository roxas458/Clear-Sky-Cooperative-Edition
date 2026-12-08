# 0.78.9 Multiplayer Stability Review (source milestone)

Reviewed the player lifecycle, movement and animation source milestones,
A-Life census sort and generated preflight wiring. Found a bounded-history
edge case: 256 accumulated remote identities could cause the oldest binding
to be evicted even if its player was still connected. The floor could then
reject that player's valid future poses.

Protect the IDs of all peers in the incoming snapshot before accepting any
row. Evict only an unprotected identity, retain existing per-peer ordering
and binding-floor checks, and reject duplicate peer rows atomically. Enforce
the wire identity limit in the shared history helper. Explicit session reset
continues to clear the history. No new protocol or save format.

Verified standalone C++17 regression with -O2 -DNDEBUG -Wall -Wextra -Werror:
596 joins with two persistent peers, rejection of retired/invalid identities,
death/respawn, map mismatch and explicit session reset. Re-ran the existing
0.78.8 standalone census test successfully. Added a generated Players
integration regression, which still requires source generation/compilation.

Acceptance checklist for 0.79.0:
- Generate all overlays and run full preflight and CTest suite.
- Windows OpenXRay compilation and package validation.
- Host/guest join, repeated leave/rejoin, same-map reload after death,
  return to main menu, map change and disconnect while a route is active.
- Compare both clients' logs, replica counts, memory and FPS in the same scene.
- Confirm ordinary NPC walking/rest transitions and native script ownership.

No full native integration, leak analysis or two-client gameplay test was
performed here. The original host crash is not proven resolved. No automatic
Windows build was dispatched. Distribution version remains 0.78.0.
