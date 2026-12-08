# CST 0.41.0 — Server Administration

## Private access mode
The server loads cst_access.local in its working directory before starting the listener, if the file exists. Missing file intentionally preserves legacy unauthenticated mode. An invalid existing policy rejects startup. Generate a new file from the game root with:
    py -3 csce_access_setup.py --admin Host --player Guest
The utility never overwrites an existing file. Each account has an independent random 256-bit token, exact ASCII name, and admin or player role. Keep the file local to the server, restrict OS file access, and distribute only the individual token to its intended participant through a private channel. Never use a real account password. Do not commit the file or send it with logs. The package excludes the local policy. For permanent allowlist changes, stop the server, back up the policy privately, edit it and restart. The fixed host must be listed.

## Client handshake
Set CST_ACCESS_TOKEN in the private environment from which the launcher/engine is started, to the participant's own generated token. The bridge sends AUTH <name> <token> before JOIN and fails the connection if AUTH fails. No GUI password field yet. Remove the environment variable when finished. Do not send tokens in command-line arguments, logs or chat. Server tokens are stored in the local policy file as plaintext and sent over unencrypted TCP. The mode is ONLY for trusted private LAN/VPN, not public Internet. No encryption, challenge-response, certificate verification, replay resistance or protection against a compromised client is provided. SERVERINFO remains readable without authentication.

## Administration
After AUTH, raw protocol ADMIN ROLE reports your role. An authenticated admin can use the separate control connection without JOIN or a game slot. From the server's own machine, if the listener accepts loopback connections, run:

    py -3 csce_admin_console.py --name Host

Enter the generated admin token when prompted (input hidden). The console exposes events, kick NAME, block NAME, unblock NAME, quit. The raw protocol accepts ADMIN requests on authenticated connections; access is not limited to this helper. Admin-only commands:
- ADMIN EVENTS: last 64 in-memory events (no tokens)
- ADMIN KICK <name>: revoke a connected non-admin account's current connection
- ADMIN BLOCK <name>: refuse subsequent authentication/join for that non-admin account and revoke existing connection
- ADMIN UNBLOCK <name>: permit future logins again; existing revoked connections stay revoked

The helper uses raw protocol requests, not game console commands. No in-game admin control panel yet. Revocation is checked before every subsequent request, including cached reads; the next request receives ERR access_revoked and the worker exits through existing cleanup. A request already in flight may finish; idle revoked sockets are not immediately closed. Blocks and events are process-local and reset at restart. Administrators cannot target other administrator accounts. The game still uses its existing host authority; admin role is separate from host authority.

## Connection limits
In 0.42, admission is enforced at the listener before worker creation, using the existing connection counter and a limit of 48 sockets including observers. Socket receive/send timeouts are requested. This is not a comprehensive anti-DoS system. Three failed auth/join checks on a protected socket trigger disconnect. Gameplay admission remains four. The existing loopback status benchmark remains below the handler cap.

## Status
Source milestone only. Unit and loopback TCP tests are wired into manual CI. No compilation or gameplay validation has been performed. Public server support needs encrypted authenticated transport, stronger credential storage, rate limits, reliable revocation and testing. Dedicated world, native remote actors, unified A-Life and individual native saves remain unfinished.
