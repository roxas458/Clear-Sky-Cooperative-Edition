# CST 0.50.1 — Native Menu UX

Cooperative Beta now opens a mode selection page with Create campaign, Continue campaign, Join by IP, Saved servers and Back. Each mode exposes only relevant options. Select a row to edit, type or explicitly paste ASCII text (Ctrl+V); Ctrl+A selects all, arrows/Home/End move the cursor, Backspace/Delete edit, Enter confirms and Esc restores the previous value. Campaign IDs are lowercase; IPv4 and names are validated. Click player slots or use Left/Right to choose 1–4.

Continue: choose a local campaign from the paged folder list or enter its ID manually. The list shows candidate IDs, not validated save contents. Check/Start independently verifies campaign metadata through the existing helper.

Join: select an explicit saved address or type one, save/remove it, check connection and join. The saved list shares cst_profiles/server_browser.txt with the external fallback (up to 8, loopback always present). No automatic network scanning or public registry. A check does not reserve a place. Escape and Back return to the parent screen; leaving a pending check cancels automatic launch, not the short-lived helper process.

Start still restarts the engine to select its isolated profile. This is not a new seamless runtime networking architecture. Test navigation, field editing, clipboard, lists, invalid addresses, checks and restart on Windows. The new portable CTest covers routing, paging and editing; gameplay remains experimental.
