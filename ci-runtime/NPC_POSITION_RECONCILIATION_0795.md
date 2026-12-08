# 0.79.5 NPC Position Reconciliation (source milestone)

Build 103 position diagnostics showed substantial outliers. This milestone
does not claim to resolve all such outliers. It tunes two existing native
route behaviors rather than applying a direct transform.

For an already authorized ordinary human route, native walk-to-run
catch-up starts at 4 m rather than 6 m, and continues while error is at
least 2 m rather than 3 m. These are provisional tuning values, not a
measured optimum. The existing standing body and walking gait checks,
vertical 1.5 m limit, graph/point access, identity confirmation, original
route leases, local script and movement protections remain unchanged.
Native movement and animations still own actual speed and collision.

The detail path used the 10 cm target-change threshold even if its old
destination was in a different graph cell. On a checked exact route,
require a finite, accessible old point inside the currently requested
cell before ignoring small changes. Otherwise reassert the new checked
goal and invalidate the path actuality. Same-cell jitter is still
suppressed. No teleportation, extra network updates or NPC scans.

New standalone C++17 policy regression passed with -O2 -DNDEBUG
-Wall -Wextra -Werror -pedantic (including hysteresis, vertical and
non-finite guards, cell boundary, inaccessible point, existing range).
The existing NPC binding test expectations were updated for the new
thresholds. Exact standalone test/header Git blob identities checked.
Full generated preflight, Windows compilation, integrated test and
two-client acceptance are pending. Compare the next position summaries,
route deferrals, movement appearance and FPS under matched conditions.
Distribution remains 0.79.0; no automatic build.
