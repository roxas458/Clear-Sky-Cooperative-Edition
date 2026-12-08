# 0.78.4 Player Animation Synchronization (source milestone)

The native remote player previously mapped every crouching state to cr_idle_0
and both running and sprinting to norm_run_fwd_0. It also keyed transitions
on raw motion and grounding flags, even when two flags selected the same clip.

- Select locomotion from the interpolated position and existing motion flag.
  Hold recent movement for 180 ms to avoid flicker on duplicate samples.
- Separate idle, walk, run, sprint, crouch idle and crouch movement.
  Preferred crouch and sprint names follow the pinned OpenXRay actor animation
  definitions (cr_walk_fwd_0 and norm_escape_00). All assets are resolved locally.
- Keep jump, airborne, landing and climb states; fall and air share a cycle.
  Preserve an already playing MotionID when adjacent states use the same clip.
- Blend changed cycles; restore head/torso tracks after full-body playback.
  Use the visual gait for torso selection. Preserve original body stance,
  buffered transforms and wire format.
- Log missing/fallback cycles once per requested cycle per native object.
  Keep an initialized peer visible if a later cycle cannot be resolved.
- Add a standalone CTest for visual gait, pauses, crouch, sprint, phases,
  duplicate timestamps, invalid samples and discontinuities.

This is not frame-exact skeletal or animation phase replication. The movement
hold and displacement threshold need real two-client testing, and meshes may
lack preferred clips. Direction-specific strafing, death/respawn, fallback
proxy parity and native OpenXRay compilation remain unvalidated. No Windows
build was requested; distribution version and build marker remain 0.78.0.
