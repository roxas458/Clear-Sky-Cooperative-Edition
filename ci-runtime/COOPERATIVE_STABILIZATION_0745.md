# CST 0.74.5 — Cooperative Stabilization

Experimental acceptance checklist (two players, isolated copies or profiles).
Use matching binaries from the same successful Windows build. Back up the
campaign directory and both profiles before replacing binaries. Keep original
Clear Sky resources and compatibility gamedata. Do not overwrite save files.
Start only bin/xrEngine.exe, then Cooperative.

| Test | Expected result | Evidence |
|---|---|---|
| New named campaign | Free name accepted, existing name rejected without deleting files | native menu and service logs |
| Enter game (host) | Transition into original intro; no Fatal Error | screenshot, original and new engine logs, cst_transition log |
| Join (guest) | Host checkpoint loaded; both players visible | CST Online Team 2/4, server log |
| NPC walking and stopping | No repeated backward jumps for confirmed ordinary NPCs | both views, human_routes/parked/deferred counters |
| Host drops an ordinary non-story item | Missing nearby guest preview appears after two snapshots | [CSCE ground] logs; preview only, not pickup |
| Host picks up that item | Guest preview disappears | both views |
| Supported existing quest objective | Guest updates after confirmed host completion | [CSCE quest] Confirmed host objective; PDA |
| Guest disconnects/rejoins | Old network grants do not survive session or level reset | both logs |
| Host leaves while guest remains | Managed server stays up while guest connected | server log |
| All players leave | Managed server exits normally after 15 seconds idle with no reservations | server log, campaign files preserved |

If the guest cannot complete a quest safely, use the original host checkpoint
recovery flow; never force-complete unknown scripted tasks. Disable experimental
quest execution with `cst_story execution off` if task scripts behave unexpectedly.
The ground previews are render-only and must not be treated as transferable items.
No guest-to-host ground item replication, global script execution, reward or
full campaign convergence is certified in this build.

For any Fatal Error capture the exact Expression, Function, File, Line,
Description and any dump. Keep fresh logs from the ordinary profile, lan_host,
lan_guest, and cst_profiles/service_logs. A successful compile and regression
suite are necessary but not sufficient for accepting gameplay.
