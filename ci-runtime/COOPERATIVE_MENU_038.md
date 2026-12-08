# CST 0.38.0 — Cooperative Menu

## Native entry
The Windows engine inserts Cooperative into CUIMMShniaga's initial main menu list, before the original multiplayer/options entry. The existing font, colour, dimensions, scroll view and menu selection animation are reused. It does not replace ui_mm_main.xml, original Lua scripts, patches or fsgame.ltx. The entry is English ASCII for compatibility with the game's font/codepage; the new setup window is Russian. The pause menu, difficulty and original multiplayer pages are unchanged. The selector now uses the active page's own vector length to avoid out-of-bounds indexing.

On click, the game confirms the restart, starts the matching bin/csce_coop_menu.exe and requests normal engine quit. The new setup waits for the parent process to exit before enabling launch. The original CST_LAUNCHER.exe remains available as fallback. The setup is a separate Win32 window, not a fully native X-Ray settings page. The game must restart to select a different isolated FS profile. Close an already running setup before opening another. The helper also runs directly from bin if needed.

## Setup
Create campaign: choose an unused lowercase campaign ID, host name, IPv4 bind address and 1–4 slots. Starts the named server with the existing campaign option, then launches the host worker.
Continue campaign: reads bounded checksummed campaign.cst metadata from local campaign directories; owner and slot count are read from the record. The server independently validates the campaign and save records on start. A listed campaign is not proof of a valid checkpoint.
Join by IP: enters the host IPv4 and your own player name; does not launch a server.
Single player: returns to the original isolated single-player launch path.

All coop modes use --isolated-lan --visual --world with invasive experiments off. Port remains 27040. Server startup status means the process was started; connection is not confirmed until the client loads a map and the existing network bridge connects. The server console remains separate. Closing the setup does not kill a running game or server. Stop the server through its own console after players leave. No firewall changes, elevation, public listing, automatic save loading or authenticated access. Only use trusted private network adapters, never public Internet. Back up profiles first.

## Continue
The named server restores its existing checkpoint metadata. The host still needs to load the intended original save; guests use the existing checkpoint fetch/load workflow. Shared Saves metadata is not restored automatically. No native multi-actor simulation or new A-Life authority is implied.

## Verification
Unit tests cover fixed launch arguments, campaign IDs, IPv4, slots and mode isolation. A GUI executable self-test checks plan construction. Both are added to the manual CI workflow; interactive menu rendering, actual restart, campaign creation, connection and save loading still need Windows gameplay tests. Keep original game resources. No automatic builds.
