# Game Management and Application Communication

The desktop app creates local campaigns, hosts and joins them with identity-preserving resume. Connected-participant snapshots carry names using JSON v4. Account and token storage are independent. The host handles campaign sheet creation and deletion.

## Confirmed Requirements

Each SessionServer owns an in-memory RoomManager starting with `home`: 16 × 9 cells of 1.5 m, with inclusive bounds x=0…15 and y=0…8. `rooms.expand` requires Permission::RoomManager and accepts e.g. `{"room":"home","side":"left","count":2}`. Side is top/right/bottom/left; a positive integer moves only that boundary without moving existing coordinates. Success echoes the request. `rooms.create` and `rooms.delete` take `{"room":"Crypt"}`; names are unique, creation defaults to 16 × 9 or accepts both positive integer dimensions in cells (e.g. `{"room":"Crypt","width":40,"height":24}`), and `home` cannot be deleted. `rooms.moveUser` takes `{"targetUserId":"…","room":"Crypt"}` and assigns a registered user to an existing room. All three commands require the same permission. Deleting a room returns its occupants to `home`. Rooms and assignments remain in memory; media are not implemented.

- A native desktop application running on PCs, developed in C++.
- A persistent game supports one or more game masters, one or more players, and optional spectators; it can be reopened across multiple play sessions.
- Participants connect from separate PCs over LAN or the Internet.
- A participant's PC hosts the game. The game is reachable while the hosting application is open; its saved data survives closing the application.
- Direct Internet access requiring network configuration, or a VPN, is acceptable for the initial version. A managed online relay or always-on dedicated server is not required.
- Participants may import sheets created locally in the application and interact with assigned/shared sheets according to explicit permissions and bindings. Master/Player/Spectator are configurable permission presets; their names alone must not authorize sheet operations. Per-sheet assignments are independent of session presets.
- Communication currently means inter-application networking for joining and interacting with a shared game. In-app chat, voice, and video are outside the current scope.
- Implementation proceeds in small steps. Session, managers, admission and asynchronous commands, permission RPCs, targeted permission notifications and connected-user query/events are implemented. The desktop app exposes the host and admission lifecycles. The first sheet commands are backend-only.
- The implemented rules engine remains Pathfinder 1e. The user's general reference to DnD does not select another ruleset.

The server tracks each user's current room by name (initially home). Only room managers receive `userRooms` (connected user IDs mapped to room names, including the connected host). Other users receive only their current room and its grid bounds, without occupancy data. On join/resume, disconnect, creation, deletion, movement, expansion and permission changes it pushes `rooms.list` if the recipient's snapshot changed: room managers see every room, others only their current room. ClientRoomManager validates and atomically replaces an immutable list with a current-room index. The global `RoomsUpdated` notification runs after dispatch releases its locks; consumers read `toView<SessionSection::Rooms>()`. Disconnection clears the replica.

SessionClient exposes asynchronous createRoom (default or explicit dimensions), deleteRoom, moveUserToRoom and expandRoom commands. Their futures carry the server reply; only rooms.list events change the local replica.

## Confirmed Structural Decisions for Later Steps

- `SessionServer(hostId, code, campaignDirectory)` owns the authoritative campaign systems; its host-only API is distinct from `SessionClient()`. They have independent protocol implementations and share the wire format.
- SessionServer is a facade: ServerProtocol implements logical binding/context/lifecycle, credentials and admission. No ConnectionManager is introduced. PermissionManager owns all users/masks and is consumed through ResourceManager. UserId is shared in user_id.hpp.
- Host PermissionManager registers permission command adapters through protocol.add_command. ServerProtocol exposes protocol.sendEvent; clients register host-notification callbacks through their own protocol.on_event feature. ClientSnapshot refreshes on permissions.changed after effective committed changes. See session-events.md.
- SessionServer is the local hosting entry point: start/stop delegates to ServerProtocol's private Hosting implementation, without polling. Pending peers join/resume via JSON; admitted sockets execute registered commands and remain open after ordinary errors. Destruction stops hosting before provider teardown. Lifecycle operations belong outside command callbacks; see `session-admission.md` and `session-commands.md`.
- A session uses a five-character SessionCode with `A-Z` and `0-9`. Verification accepts lowercase by normalization. Desktop hosts supply the campaign's saved code to Session and ServerProtocol. Host-wide uniqueness remains deferred.
- The implemented model stores immutable Host UserId separately from flags. Host owns all six permissions. New users receive Player flags. Presets have no hierarchy; host alone grants/revokes ChangePermissions, delegates change only other non-host users, and presets replace ordinary bits while preserving that flag.
- Permission::NoAuth explicitly selects public command access for registered join/resume; it is not assignable. A zero PermissionSet requirement instead needs an authenticated registered user. Unknown/stale contexts reject, and identity never comes from payload. All requests reuse the common dispatcher.
- Communication uses framed JSON v4 over TCP. Original eight-byte credentials identify participants within their archive across reconnect/restart; host resolves their current permissions. Both peers must use the new wire version.
- Token issuance uses OS randomness. The token file retains the original credentials. Old identity archives are not imported.
- Valid resume replaces a previous live connection while preserving identity/token and returning the current mask. One active binding exists per user; stale messages/disconnects cannot affect its replacement.
- CampaignLibrary reads only `<campaign>/sheets/index.json` on startup, never the character documents. The index is an object containing `sheets` and `folders`; a flat array is rejected. Sheets optionally carry `folderId`, folders optionally carry `parentId`; absence means root. Duplicate names are allowed. Missing index means empty; invalid references, duplicate IDs across kinds or folder cycles prevent hosting.
- Sheet and folder mutations require `Permission::ManageSheets`. `library.create` takes `kind` (`folder` or `sheet`), `name` and optional `parentId`. Null or omitted parent means root; the reply contains id and trimmed name. Images can only be imported. `library.move` takes id (sheet, image or folder) and parentId (destination folder, explicitly null for root), returning both. Moving a folder preserves its subtree; self/descendant destinations are invalid. `library.delete` takes and returns only the entry ID. It requires `ManageLibrary`: a file write grant does not allow deletion. Deleting a folder recursively removes its folders, sheets, images and payload files, without touching siblings. Removed sheet replicas and server caches are reconciled after commit. Folders exist only in the index: moving never relocates or rewrites `sheets/sheet-<id>.json`. The server pushes the `library.list` event after admission/resume and after a successful change that affects the recipient’s tree. The payload contains flat `folders`, `sheets` and optional `images` arrays without loading character files. `ManageSheets` exposes the whole tree including empty folders. Other users see only their accessible files and the folders on those paths; neither list includes assignment maps. Each sheet entry also carries the recipient's effective `access` (`read` or `write`). The client reconciles open-sheet permissions and removes entries no longer visible before publishing the new tree. `SessionClient::toView().libraryList` is null before the first snapshot and after disconnect; a received empty tree is a valid snapshot. There is no listing command.
- `library.setAccess` requires `ManageLibrary` and accepts `{id, userId, access}` for a sheet or image and a registered member (including offline members). Use `read`, `write` (includes read), or null to revoke. The optional `access` object on each file index entry maps users to their assigned levels and is omitted from listing replies. Changes commit to disk before becoming visible in memory. Granting/revoking global `ManageSheets` never rewrites the assignments.
- Authenticated `sheets.open({id})` verifies effective access, lazily loads the campaign sheet, records the caller's UserId in the sheet's runtime viewer set and returns `{id, access, sheet}`, where `sheet` is the current in-memory sheet serialized as a save-format JSON object. Duplicate opens are idempotent. `sheets.close({id})` returns `{id, closed}`; it removes only the caller, without unloading or deleting the sheet. Revocation of read access, deletion, disconnect and connection replacement invalidate the affected openings. Neither command changes the tree.
- `sheets.update({id, changes:[{method,args}, ...]})` requires effective write access. Allowed names and named parameters match gameplay mutations on CharacterSheet, not getters, disk I/O or internal recomputation. Classes use catalog IDs; abilities and skills use resource names; other operation enums use lower camel case. Each request runs in order on a candidate sheet, including rule validation; only a serializable successful batch is committed and saved. Only the requester receives `{id, results}`. The ordered `results` array contains `{index, spellCast}` for each successful casting action (zero-based index into `changes`); ordinary edits return an empty array. A valid cast whose targets or effects cannot be evaluated returns `{index, spellCastError:"exportFailed"}` instead of partial effects; its normal costs stand and the next action runs. A genuinely invalid action still rejects the entire batch, with no costs or partial results committed. The cast contains `maxTargets`, caster-frozen `effects` and nullable `metamagic` (levels and applied grants, not live resource pools). The reply must fit the transport limit before committing the batch. The server drains admitted requests in reception order and emits one `sheets.updated({id,sheet})` snapshot per changed sheet per drain, only to current authorized viewers (writer included if open). `SessionClient::openSheet`, `updateSheet` and `closeSheet` are asynchronous. Successful open/close replies install/remove entries before completing the future. For open replies and content events the client builds a `ClientSheetReplica` from the save-format JSON. It retains the `CharacterSheet`, its cached view, pending choices and resource names; read-only spell queries use the retained model. A successfully built replacement affects only that sheet; existing readers keep a consistent snapshot. Reading `OpenSheets` or changing access does not rebuild the replica. `toView<SessionSection::OpenSheets>()` returns the open entries keyed by campaign sheet ID; subscribers receive `OpenSheetsUpdated` after a change, outside state locks. Disconnect clears the open sheets. The campaign tree entry is a separate label from the character identity.
- Networking handles admission, generic commands, permission queries/mutations, transactional identity saving, token resume, targeted permission events and connected-only presence snapshots. The local host is included; all admitted users receive the list without extra permission bits. Sheet bindings remain separate work; see session-participants.md.

## Campaign Library

Each server owns one CampaignLibrary index for folders, character sheets and image metadata, loaded from the campaign archive (or kept entirely in memory if no campaign directory was supplied). Two typed **internal** ResourceManager features query it for a registered campaign user:

- `library.list(userId)` returns a detached `CampaignLibraryView`, sorted by stable entry ID. Each row has an ID, optional parent ID, name, kind and (for files only) the recipient's effective access. Neither contents nor grant maps are part of the view.
- `library.access(userId, entryId)` returns `Read`, `Write` (includes read), or no file access. A folder, an unknown ID or an inaccessible file returns no access even if the caller can see the folder as a path. An unknown user is rejected.

The internal mutation `library.importImage(actor, name, folderId, bytes) → imageId` requires `ImportImages`; the actor comes from the trusted caller. A null folder selects the root. The server recognizes PNG, JPEG, WebP and GIF from their headers (it does not decode or re-encode pixels) and accepts at most 64 MiB per file. It stores the exact bytes in `<campaign>/images/<id>.<format>`; the display name is never a filesystem path. Without a campaign directory the library owns the bytes in memory instead.

`ManageLibrary` uses the existing `ManageSheets` bit: managers see even empty folders and can write every indexed file. Everyone else sees only their granted files and the ancestors needed to locate them. Folders do not pass grants to siblings or descendants. Changing the global permission does not rewrite a user's file grants.

`library.create`, `library.move`, `library.setAccess` and `library.delete` mutate this index directly. `library.list` retains its existing wire format: recipients see sheet and folder rows plus an optional `images` array with the same per-file metadata. Paths to visible images are included. Sheet open, update and notifications consult the same file grants. SheetManager retains the character document cache and viewer sets. Moves only change the parent ID, never the document path. Failed index writes leave the previous metadata visible; a failed creation removes the new document, and recursive deletion stages the affected documents until the index commits.

In the saved library index, the `images` array is optional. When present, each image entry must specify its `format` (`png`, `jpeg`, `webp` or `gif`); a missing or unknown format invalidates the index. The index is published only after the payload is written. Failed index writes roll back the file; deletion stages images and sheets together so a failed subtree deletion restores both. `CampaignLibraryClient` streams a selected local file via acknowledged `library.importImage` chunks on the original connection (one pending upload per user). Only the final successful commit publishes `library.list`. A non-manager with `ImportImages` may choose the root or a visible folder and receives write access to their own upload. There is no image download or room placement yet.

## Implemented Session Hosting

- `core/play/` is an independent C++20 module built as `golarion_play`, with nlohmann_json 3.12, standard threads, and native sockets. It links the sheet model privately and needs no frontend.
- Each session owns a ResourceManager and its role-specific protocol; PermissionManager, CampaignLibrary, SheetManager and RoomManager live on the server. All workers are stopped/joined before provider teardown.
- Accepted sockets start pending; registered NoAuth join/resume callbacks verify code/token, persist/register Player flags or restore current masks, and retain admitted peers. Successful generic public commands do not extend pending expiry. Ordinary admitted errors keep sockets open; framing/pending failures close them.
- Connection/lifecycle state is synchronized. Stop joins the network worker and releases peers/bindings while retaining permissions, tokens and the ID counter. Local commands remain available; shutdown joins them before provider destruction.
- The hosting application starts a server and admits its own client over loopback using a single-use in-memory token. Both host and guests use SessionClient for all requests and notifications.
- On Arch, all 21 native play suites passed (`ctest --test-dir build -R '^play_'`, including loopback tests). They cover the client protocol, filtered trees, archive reload, byte-for-byte image imports and rollback on failed writes or deletions. This integration has not been tested on Windows.

## Desktop Hosted Campaigns

The desktop controller saves each owned campaign under its stable UUID in the local `campaigns/` directory, with a name and a generated invitation code in `campaign.json`. Avvia hosting loads the code and opens the campaign’s `identity/` directory, using the UUID as the host UserId. A sibling lock serializes hosting and moving the full campaign directory to the system trash.

The Qt controller runs archive locking, session preparation, opening the IPv4 listener and collecting invitation addresses in a background task. It publishes the completed result on the GUI thread. The host uses the requested port and reports the actual bound port. The campaign name is published through `Session::registerSessionInfo`. Opening the campaign displays the exact saved code. A manifest without a saved code is not listed or repaired. Participants keep their original credential and update the code once in that case.

`core/play` supplies typed hosted and joined campaign views and data. The joined view supplies name, address and code. Its data also contains the stored credential. `SessionServer::toView()` returns HostSessionView directly; the client keeps its own view. Each identity subsystem persists its own data (see session-tokens.md). Qt adapts the views to QML and writes campaign data using the existing JSON keys.

The controller verifies the hosted campaign's confirmed ID, name and code, checks the on-disk manifest and acquires the campaign locks before moving it. Removing a joined record verifies the stored token against the selected local entry before deleting its file. On failure the controller retains the list entry. The hosted action uses the platform trash operation from [QFile](https://doc.qt.io/qt-6/qfile.html#moveToTrash).

## Proposed Game Model and Lifecycle

Keep the persistent game and live connection state distinct:

- SessionServer owns its registry/managers and asks PermissionManager to register commands during host setup. Admission and permission mutations persist through the existing identity transaction pattern. Campaign names and identities have desktop storage. Other settings, sheet sharing and editing and full game persistence remain deferred.
- Starting and stopping a saved campaign reuses Session delegations to ServerProtocol. Persistent membership follows the identity archive independently of live connections.
- Participant: stable identity, effective permission mask and credentials. Display names remain deferred and descriptive. Client state contains its own admitted identity and latest mask received through permissions.changed.
- `Presence`: current connection and synchronization status. Disconnecting does not remove membership, sheet assignments, or control permissions.
- `SheetBinding`: game-owned sheet ID, permitted controllers/readers, publication policy, and revision, wrapping the existing `CharacterSheet`.

Proposed flow: create or reopen a game, start hosting, invite/admit participants, prepare/import/assign sheets, play, save, and close hosting. Joining an existing game restores its participant rather than creating a new member on every connection. Preparation may begin with the creator alone; enforce any minimum connected master/player requirement only when an explicit live-play lifecycle actually needs it.

## Permissions

Current decisions and the integrated model are in session-permissions.md. ManageSheets controls tree mutations; Permission1–3 and Permission5 remain placeholders; ChangePermissions is the protected delegation flag. Future content commands must check the caller’s effective sheet access.

The former role-based proposal is archived in history/2026-11-17-role-authorization.md; the removed manager API is in history/2026-11-17-role-manager.md. Neither is current authorization policy.

## Proposed Host Authority and Sheet Integration

The hosting application runs the authoritative game service. All participants, including masters, submit commands through the same application-service boundary. The host checks identity, permissions, revisions, and supported operations before mutating the model, saving, and publishing recipient-specific results.

Serialize domain mutations through the game's command queue. This permits simultaneous masters without requiring concurrent mutation of `CharacterSheet`. Reuse existing sheet mutation APIs and their feat-prerequisite rechecks. Keep game membership and networking outside sheet rules and the sheet-specific `golarion::ResourceManager`.

Use stable game, participant, and sheet IDs in the protocol. C++ addresses are process-local and never represent network identities. The desktop app uses the C++ API locally; network messages are a separate application boundary.

Proposed import semantics:

1. A player selects a sheet from their local application library.
2. The application submits its versioned source data through the import command.
3. The host validates supported save/rules/catalog versions, reconstructs the sheet, and assigns a new game sheet ID and control to the importing participant.
4. The game-owned copy becomes authoritative during play. Its accepted changes are saved with the game on the host.
5. The participant may export an authorized updated sheet back to their local library. Importing does not silently overwrite the original local sheet, and independent offline edits are not silently merged into the game copy.

These copy/import/export semantics are a recommendation rather than an already confirmed user choice. Masters have access to imported game copies, not unrelated sheets in another participant's local library.

## Required Inter-Application Features

| Area | Initial behavior to design |
| --- | --- |
| Hosting | Create/open/save a game; start/stop accepting connections on an address and port. |
| Connecting | Join by host address and port, directly on LAN/Internet or through a VPN; report connection failures. LAN discovery can follow basic manual connection. |
| Admission and identity | Game access credentials or invitations, optional admission by a master, stable returning identity, and access revocation. Exact credential UX is still open. |
| Compatibility | Negotiate protocol and sheet/rules/catalog compatibility before importing or applying incompatible operations. |
| Membership and presence | Connected-only listing and presence events are implemented; persisted identities and restricted permission queries remain separate. Richer connection states and removal commands remain future work. |
| Initial synchronization | Receive game metadata, permissions, visible sheet summaries, and authorized sheet state. |
| Sheet transfer | Import a locally created sheet, receive the canonical game ID, and export an authorized updated copy. |
| Sheet control | Assign/revoke control and visibility, and propagate permission changes. |
| Sheet interaction | Submit supported operations against a game sheet and receive an accepted/rejected result and updated authorized state. |
| Concurrency | Carry command IDs and sheet revisions; detect conflicts and reject stale conflicting edits instead of overwriting silently. |
| Recovery | Reconnect as the same participant and retrieve the current permitted state; deduplicate retryable commands. |
| Availability | Distinguish client disconnect from host shutdown. If the host becomes unavailable, live game operations stop until it returns; automatic host migration is outside the initial proposal. |
| Durability | Save accepted authoritative changes consistently before acknowledging them as durable; recover the game from an interrupted save. |

## Proposed Message Contract

Codec, hosting, admission, permission commands, targeted permissions.changed and session.getParticipants/session.participantsChanged are implemented. Sheet-related messages below remain proposals.

Keep network contracts independent from the C++ memory layout and from internal persistence structures. The existing `SaveData` supports importing complete source data; the current `View` structs still require explicit wire serialization and permission filtering before they become network snapshots.

| Direction | Examples |
| --- | --- |
| Client to host | Implemented session.join/session.resume, generic commands and permission adapters; planned session.leave and sheet operations. |
| Host response | Implemented correlated request.accepted/request.rejected, including admission; planned user snapshots. |
| Host event | Implemented permissions.changed for its affected user and session.participantsChanged for all admitted users; planned sheet, assignment and host-closing notifications. |

Commands carry a protocol version, request ID and operation-specific payload. Authenticate the sender through its accepted connection; a client-supplied participant ID never grants authority. Current permission events omit requestId, contain the full numeric mask and have no sequence/replay log; resume supplies the current mask. Sheet revision checks and event gap recovery are future contracts.

For future sheet editing, two masters editing revision 12 should not silently replace one another: after an accepted change produces revision 13, a conflicting change should receive current state for review. Idempotent retry by command ID is also future work, not current command behavior.

Prefer complete authorized snapshots at join/reconnect and per-sheet refresh after a change for the first implementation. Incremental patches are an optimization, not a prerequisite. A client awaiting synchronization cannot present a local draft as accepted game state.

Authorization and filtering apply to snapshots, events, and exports before transmission. Spectators receive only published data; hiding fields in the UI is insufficient. Plan authenticated protected connections for direct Internet use; the exact TLS/credential setup belongs to transport design.

Initially use reliable ordered messages for commands and synchronization. Transport delivery alone does not solve application-level identity, permissions, retries, save durability, or reconnect state. No transport library has been selected. [Qt Network](https://doc.qt.io/qt-6/qtnetwork-programming.html) is one C++ candidate offering TCP/IP client/server and TLS facilities; the domain model must remain independently testable.

## Possible Implementation Slices

The sheet backend lives in core/sheet; core/play implements host/client Session modes, TCP hosting, native client admission and managers. The Qt desktop frontend uses the C++ APIs directly.

1. Review implemented connected-participant snapshots and choose a separate heartbeat/reconnection step, preserving RPC autosave, current actor checks, provider lifetime, revisions and buffered-stop constraints.
2. Add the sheet ID/name registry, shared assignments, and authorization separately, then connect sheet contents through an application service.
3. Add persistent game storage, import/export, recipient-specific state, command IDs, revisions, and identity-preserving reconnect in separately reviewable steps.
4. Validate actual multi-PC LAN/Internet/VPN operation and introduce authenticated protected connections before treating Session hosting as complete Internet support.

Useful acceptance scenarios: a player imports and controls their own sheet; another player cannot edit it; both masters can modify it; concurrent conflicting changes are explicit; a spectator receives only published state; reconnecting restores identity and control without duplicating an action; permission revocation takes effect; and restarting the host restores the persistent game.

Remaining details for later design: invitation/credential UX, precise spectator views, full game storage beyond the identity archive, any later transport-library adoption, and future UI toolkit. In-app human communication is outside this design.
