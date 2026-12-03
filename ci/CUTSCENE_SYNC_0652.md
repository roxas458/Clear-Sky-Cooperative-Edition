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
cannot receive gameplay camera updates. The next stage needs a validated
local asset/playback mechanism, timing, cancellation and story callback
isolation. No guest camera movement, input locks or quest mutations are enabled.
