# 0.79.4 NPC Network Update Optimization (source milestone)

Build 103 playtest showed irregular arrival of NPC observations. One
possible contributor is the negotiated worker's shared WORLD, ZONE and
DYNAMIC queue. The scheduler used oldest-due selection after player pose
and active travel handling. A due WORLD job could therefore wait behind
both other telemetry jobs even when they had only recently become due.

Use a 100 ms priority window: if WORLD is already due and the oldest
competing job is less than 100 ms overdue, select WORLD. Once a competing
job reaches that age, use original oldest-due selection. No job is
eligible before its deadline. Keep the existing single-bulk-per-pose-pass
budget, original deadlines and send intervals, legacy unnegotiated path,
NETSAME/NETDELTA baselines, native identity and snapshot revision gates.
The window is a scheduling preference, not a guarantee of maximum
network latency; synchronous RPCs may still take longer than the window.

Standalone C++17 regression compiled with -O2 -DNDEBUG -Wall -Wextra
-Werror -pedantic and passed. Synthetic 50 ms service slots, initial
deadlines WORLD=1000, ZONE=950, DYNAMIC=975: at t=1000 the old oldest-due
order would choose ZONE then DYNAMIC then WORLD, while the new scheduler
chooses WORLD first then ZONE and DYNAMIC. All three are serviced once.
Sustained due WORLD jobs do not displace a competing job aged 100 ms.
No actual RTT/FPS improvement measured; the fixture assumes fixed service
slots. Full source generation, Windows compilation and live verification
are pending. No new NPC scans or forced position/animation changes.
Distribution remains 0.79.0; no automatic build.
