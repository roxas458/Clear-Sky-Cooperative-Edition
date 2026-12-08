# 0.78.6 NPC Movement Synchronization (source milestone)

The ordinary human exact-route controller previously used one 25 cm
threshold for stopping and resuming movement. Minor differences in target
coordinates can cause repeated stand/walk transitions. Outside asynchronous
path building, even a small same-cell target change replaced the stored goal.

Use a 12 cm stop radius and 24 cm restart radius for the native stalker
movement manager under an active exact host route. The path-work early exit
uses the stop radius, so it cannot block the final part of convergence.
The separate 25 cm host-rest admission threshold remains unchanged.

Retain a checked exact target for sub-10 cm updates in the same graph cell
only while the original lease is live (current or immediately previous
authority epoch), the route still owns the same path and the old target
remains accessible. Otherwise acquire the new checked point as before.
No new network protocol, direct position changes, movement through blocked
geometry or change to protected NPC/mutant behavior is introduced.

Add a C++17 policy regression test for hysteresis, valid/invalid target
retention, non-finite observations and repeated stop/start jitter. The
standalone policy test is not a native engine simulation. Full generated
source preflight, Windows compilation and two-client measurements remain
pending. Thresholds are provisional until gameplay validation.
