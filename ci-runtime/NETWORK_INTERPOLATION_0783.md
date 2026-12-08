# 0.78.3 Network Interpolation (source milestone)

Build 101 playtest reported player stutter and inconsistent movement. The
existing bridge already buffers received poses. Its continuity check was
resetting the entire track on changes to the complete appearance payload,
including look direction and actor state. Native presentation also applied
a second smoothing filter to the already buffered transform.

Changes:
- Preserve track continuity across metadata, equipment and light changes;
  reset on canonical mesh, outfit, map, alive state or peer identity change,
  large coordinate discontinuity, disconnect and long receipt gap.
- Clamp playback to known snapshots, never extrapolate; cap clock catch-up
  at 1.25x real elapsed time and keep the active bracket where possible.
  Repeated same-time reads do not advance the playback clock.
- Use the validated buffered transform directly for managed native peers
  so render, attachments and native body queries remain aligned. Keep the
  older filter API for other uses and regression coverage.
- Add a dedicated CTest for varying metadata, short outage, repeated reads,
  clock rollback, rotation, reset boundaries and native transform validation.

The timeline is based on receipt times, not sender ticks. No new transport,
wire protocol, extrapolation or global physics/animation authority. A hard
history limit, true teleport or long outage can still require a rebase.
Fallback proxy rendering and complete animation cycle synchronization are
separate work. Actual LAN/remote jitter and frame-rate results must be
measured with two clients. No new Windows build requested. Distribution
version remains 0.78.0 until the next approved release build.
