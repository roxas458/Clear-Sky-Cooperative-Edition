# 0.78.2 Engine Performance Optimization (source milestone)

Build 101 guest diagnostics report stutter and inconsistent NPC state.
No measured baseline FPS or per-frame CPU profile is available.

Remote-player hot path:
- Cache the last validated appearance payload per native instance. Changed
  or invalid input is still parsed, and invalid input never uses old data.
- Compare the bounded attachment roster directly, with no transient set;
  retain the existing transforms, torch visibility and failed-entry policy.
- Avoid repeatedly clearing a nonexistent held visual.
- Keep animation track updates and CalculateBones every update. Force
  invalidation for animation/torso changes, existing or requested equipment,
  and dead actors. For stable unequipped living peers use native cadence.
- Emit [CSCE perf remote] per-peer five-second windows: count, pose and bone
  mean/peak microseconds, cache hits, roster changes, forced/native bone calls.
  Native calls are not proven skipped bone calculations. No FPS claims.

No change to network update frequency, NPC authority, collision behavior,
background simulation or save format. This is not the network interpolation
or player animation overhaul. Standalone helper test uses C++17; full
Windows integration and actual FPS comparison remain pending. Compare
same scene, same graphics, same client count, before/after, including
walking, equipment swap, torch, reload and long session.

Package identity stays 0.78.0 until the next approved release build.
