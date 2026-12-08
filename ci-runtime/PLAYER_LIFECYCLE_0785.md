# 0.78.5 Player Lifecycle & Respawn (source milestone)

The server already assigns a different binding to death, revival, hidden
or expired actors, map changes and native incarnation changes. Existing
managed replica exports omit dead actors. This milestone keeps that policy.

The client interpolation cache now validates a full snapshot against
per-session binding history before updating tracks or their freshness.
Older bindings, regressed incarnations and contradictory state under the
same binding are rejected atomically. History survives short absence and
pose timeout; explicit Players::clear resets it at world/session reset.
A bounded recent identity history and retired binding floor avoid unbounded
memory use during repeated joins. Legacy unbound rows retain existing
visibility handling. Native presentation refuses dead poses before creating
or updating a living remote proxy.

Regression fixtures use a new binding when life, map or incarnation
changes. A new CTest covers death, stale packets, respawn, disappearance,
long gaps and explicit reset. Also update the generated-source preflight
assertion to match the 0.78.4 animation transition code.

No new respawn command, forced save load, corpse replication or inventory
restore is added. A real respawn still originates from the owning client's
game and save flow. No Windows build was requested or dispatched. Native
compilation, full source generation and actual multiplayer tests are pending.
