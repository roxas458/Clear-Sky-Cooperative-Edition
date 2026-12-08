# 0.78.7 NPC Animation Stabilization (source milestone)

A single phase jump from at least 75% to at most 25% previously admitted
a new same-name finite animation occurrence. This can replay a completed
seated clip or restart a still-playing transition after an isolated
regressed observation.

The shared FiniteReplay tracker retains the high-water phase and requires
two distinct low-phase observations with progression before admitting
a same-name restart. Repeated phase values, return to the previous high
range, and unknown finite phases cannot unlock a completed clip. A real
clip name change remains immediate. Looping clips retain their existing
behavior. The native adapter continues to enforce local ownership,
movement, definition, lease and callback guards.

This deliberately delays a genuine same-name restart until confirmation;
it is not a wire-level occurrence ID and cannot distinguish every missed
or regressed phase sequence. No forced animation, root motion, native
callback changes, or new movement replication was introduced.

Standalone C++17 regression compiled with warnings-as-errors and passed.
Updated the older NPC binding test expectations; full binding tests,
source generation, native compilation and in-game validation are pending.
No Windows build was dispatched.
