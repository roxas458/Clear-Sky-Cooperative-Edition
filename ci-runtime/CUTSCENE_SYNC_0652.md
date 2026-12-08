# CST 0.65.2 — Cutscene Synchronization foundation

The engine observes absolute script-camera requests in the pinned OpenXRay
level_script.cpp (add_cam_effector2). It tracks the actual effector identity
through the existing camera manager, without changing its lifetime or
executing remote callbacks. It currently observes the latest tracked camera,
not every overlapping camera, tutorial or postprocessing effect.

Connected clients submit a small camera-state sample to the existing bridge.
Only the gameplay host can publish CUTSCENE; joined clients can read
CUTSCENEREAD. A serial prevents older or completed instances from restarting,
and a five-second lease expires missing updates. The bridge discards responses
that cross a session reset. The campaign panel compares the local and host
camera identifiers. Matching identifiers do not establish matched animation
time or synchronized story state. A short scene between samples may be missed.

The portable C++17 model test passed locally with -Wall -Wextra -Werror
-pedantic -O2. Verified Git blob hashes: eb6c9afc1cb2964cc7432272f2932ce6d41d3701
(header), c681e723fbbed8548a509917754f36145826d2e3 (test).
The real loopback server regression cutscene_wire_test.py is registered in CI
but has not been run. Windows engine compilation and gameplay remain unverified.

For a real test, use identical builds and disposable profiles, join the same
campaign checkpoint, trigger an original script camera on the host, inspect
the campaign panel on both clients, and verify that removal/completion and
disconnect return to idle or unknown. Do not equate this with automatic
cutscene playback. Guests still waiting for the first checkpoint in the lobby
cannot receive gameplay camera updates. ## Camera Playback Integration

The subsequent 0.65.2 development update adds an opt-in render-view preview
for a connected guest. After joining the same campaign and loading the same
map, a guest can enter `cst_camera_follow on` in the console; use
`cst_camera_follow off` to restore the normal view immediately. Default is off,
and the option is reset when the engine hook shuts down. The host supplies
position, forward and up axes, and field of view of its observed absolute
script camera. No remote asset name, file loading or Lua callback is used.
The server includes the pose only if both joined players report the same
map as the pose. Finite, bounded, nearly orthonormal vectors and a bounded
field of view are required. Server and bridge each discard old poses using
a 1.5-second lease; expiry is not a guaranteed end-to-end latency bound.
The actor camera manager applies a valid optional pose after its normal
camera effects, except when an original absolute camera is present or
queued, the game is paused, the actor/level differs, or the view is stale.
No actor transform or input lock is explicitly changed, and the original
HUD camera is retained.

This is sampled viewpoint preview, not synchronized animation, audio,
NPC behavior or story callbacks. Existing 750-ms network polling is retained;
motion can be visibly stepped. Guests waiting for the first checkpoint cannot
use the preview. Use matching experimental builds and disposable profiles.
In-engine behavior (including any indirect effect on gameplay camera logic)
must be checked before enabling it by default.

The updated portable C++17 model passed locally with -Wall -Wextra -Werror
-pedantic -O2. Verified exact Git blob hashes:
7ac5bc74d244b10f8b82462eae97f11df4b17c6a (header) and
b96dcd5ee6f90f563eaf8108a6c23d67d1785594 (test).
The TCP regression now also checks same-map pose delivery, pose stripping
on another map, short expiry and malformed orientation. Those server
tests and Windows compilation/gameplay were not executed. No automatic
build request was made.
