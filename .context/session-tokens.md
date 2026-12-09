# Session tokens and identity persistence

Each hosted campaign uses one writer (the desktop holds the campaign lock). SessionServer supplies file paths at construction; the managers load and persist their own state. There is no aggregate session-data getter.

- `identity/permissions.json` (version 1): PermissionManager owns the host ID and the registered user IDs, validated permission masks and display names.
- `identity/tokens.json` (version 1): ServerProtocol owns persistent user/token associations. The temporary loopback host credential is never saved.
- Credentials are eight random bytes encoded as 16 lowercase hex characters (OS RNG); one per user, without automatic rotation. A registered user need not have a token. Clients keep their original credential through restart.

On first startup, both files are prepared and validated in a private staging directory and published by renaming that directory. Old combined archives are not read. On subsequent startup the split files are authoritative: incomplete or malformed state fails startup rather than silently reverting permissions or issuing new tokens.

Mutating permissions, applying presets, registering a user or renaming them writes only the accounts file. Issuing a credential writes only the token file. Each manager stages its change, writes by atomic replacement, then installs its candidate. The protocol asks the permission manager to register a new player first. If token persistence fails it undoes that registration and discards the pending binding. No join reply/token is sent on failure. A process crash between files or a failed compensation can leave an offline user without a token; there is no distributed transaction. Resume never performs registration rollback.

See [permission commands](session-permission-commands.md) for mutation notifications and [admission](session-admission.md) for the network contract.
