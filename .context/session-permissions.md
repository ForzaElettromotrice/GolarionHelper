# Session Permissions

Status: integrated 2026-11-17; targeted live refresh added 2026-11-18. Host Session owns PermissionManager; ServerProtocol checks current masks through ResourceManager, and JSON v4/client DTOs/permission files use numeric masks. RoleManager is removed. Permission-command adapters notify only the affected user after effective committed changes. Connected-user snapshots/events now use authenticated zero-bit access without exposing other users' masks; see session-participants.md, session-permission-commands.md and session-events.md.

## Model and Policy

- `Permission` is a closed uint64_t enum. Any (authenticated) and NoAuth (public) are command requirements only. Bits 0–2 are reserved legacy flags; bits 3–7 are ManageLibrary, ManageRooms, ChangePermissions, ImportImages and ManageAudio. Bits 9–19 are ObserveRooms, NavigateRooms, MoveParticipants, ViewMasterLayer, EditMapLayer, EditMasterLayer, EditPlayerLayer, MovePlayerPieces, ReadAllLibrary, WriteSharedSheets and ImportAudio.
- `PermissionSet` in `golarion/play/permission_set.hpp` is a value wrapper holding one private 64-bit mask. Its default value is empty. Construction accepts a single assignable typed flag or an initializer list; Any, NoAuth, invalid enum values and combined enum values are rejected. Combine known flags with `|`. fromMask(uint64_t) validates that only known bits are set; toMask() is used by the actual JSON/storage consumers. Numeric zero is a valid empty set, not an assigned Any flag.
- `hasAll(required)` tests `(owned & required) == required`; `hasAny(candidates)` tests a nonzero intersection. `add` and `remove` accept sets, with a validated implicit conversion from a single Permission. `all()` contains all assignable flags. Sets support value equality and are trivially copyable.
- Empty requirements match every registered user; an unknown UserId still rejects. CommandRequirements(Permission::NoAuth) explicitly selects Public access, used for join/resume. Permission::Any, a default requirement or PermissionSet{} selects Authenticated access with no flags. Both masks are zero but have distinct access modes. Public access cannot combine participant flags, and unknown access enum values reject registration. See `session-commands.md`.
- The immutable Host UserId is stored separately from permissions. The host always owns all permissions; runtime mutations and presets cannot target the host, including no-op changes. There is no Host role or hierarchy inside this model.
- Only the host grants or revokes ChangePermissions. A non-host possessing it can change ordinary flags on other registered participants, including another delegate, but cannot modify itself or the host. Checks run before mutation and before no-op treatment; revocations take effect on the next call.
- Master, Player and Spectator are enum-based presets, not participant roles or inherited permissions. Applying a preset replaces all ordinary flags and preserves an existing delegation except for Spectator: only the host may demote a delegate to this read-only preset. No preset grants that bit. After application individual flags may be freely customized by an authorized actor.

| Preset | Ordinary permissions |
| --- | --- |
| Spectator | ObserveRooms, ViewMasterLayer, ReadAllLibrary. Browsing rooms locally does not move the participant. |
| Player | MovePlayerPieces (current room, layer 2, position only), WriteSharedSheets (requires per-file write access), DrawRoom and AddRoomText. |
| Master | All ordinary permissions, excluding ChangePermissions. |

ReadAllLibrary exposes every folder and file, without write privileges. Per-file write access requires WriteSharedSheets to edit a sheet, or ManageLibrary overrides it. Image transfers between layers require edit access to both. EditMasterLayer includes visibility; ViewMasterLayer alone does not permit editing.

DrawRoom (bit 20) and AddRoomText (bit 21) can be granted independently. Each authorizes its own annotation on the Players layer of the assigned room; elsewhere the tool also requires the usual room access and edit permission on its target layer.

New registered users receive Player permissions, with no administrative flag. UserId is shared in `golarion/play/user_id.hpp`; IDs remain case sensitive and reject empty values and ASCII whitespace/control characters. PermissionManager has no dependency on RoleManager or the network/frontend.

## API and ResourceManager Features

PermissionManager receives ResourceManager by reference and Host UserId. It cannot be copied/moved because feature callbacks refer to its address. Host Session calls registerCommands() after construction to register adapters via protocol.add_command. The table lists the internal methods exposed through ResourceManager. `updatePermissions` and `applyPreset` are direct C++ methods, not registry features. Their network commands invoke them directly.

| Feature / method | Signature alias |
| --- | --- |
| `permissions.registerUser` / `registerUser` | `RegisterUserSignature = void(UserId, std::string)` |
| `permissions.getHostId` / `getHostId` | `GetHostIdSignature = UserId()` |
| `permissions.getPermissions` / `getPermissions` | `GetPermissionsSignature = PermissionSet(const UserId &)` |
| `permissions.hasPermissions` / `hasPermissions` | `HasPermissionsSignature = bool(const UserId &, PermissionSet)`; accepts one flag or a set and requires all specified flags |
| `permissions.containsUser` | `bool(const UserId &)` |
| `permissions.undoRegistration` | `void(const UserId &)`; internal compensation for a failed new admission |
| `permissions.setDisplayName` | `bool(const UserId &, std::string)` |
| `permissions.getDisplayName` | `GetDisplayNameSignature = std::string(const UserId &)` |

```cpp
ResourceManager resources;
PermissionManager permissions(resources, "host");
resources.invoke<PermissionManager::RegisterUserSignature>("permissions.registerUser", "alice", "Alice");
permissions.updatePermissions("host", "alice", Permission::Permission5, PermissionSet{});
const auto required = Permission::Permission1 | Permission::Permission5;
const bool allowed = resources.invoke<PermissionManager::HasPermissionsSignature>("permissions.hasPermissions", "alice", required);
```

Invalid IDs, duplicate users and unknown enum values throw std::invalid_argument. Denied mutations throw PermissionDenied, derived from std::invalid_argument; adapters map it to FORBIDDEN. Returned data is detached. State operations use the manager mutex; Host ID is immutable. ResourceManager outlives the manager and fixed registration/removal is not concurrent with invocation. PermissionManager owns its feature registrations, rolls them back on collision and unregisters them on destruction.

## Persistence

The manager writes its own file after validating a candidate change. Snapshots and external commit callbacks are not registry features. See [identity storage](session-tokens.md).

## Verification and Next Steps

The 2026-11-18 migration audit found no remaining RoleManager types, includes, build targets or roles.* services in active code. Test identifiers and diagnostics now use permission terminology. Retired role references remain only in historical documentation, migration explanations and negative tests that reject legacy commands/archives.

`play_permission_set_test` checks constexpr/value semantics, composition/removal, empty requirements, all pairs of flag combinations against independent set membership, rejected flag values and exact presets. `play_permission_manager_test` checks registration, detached state, the delegate mutation matrix, host-only administrative changes, protected host/self targets, preset replacement with preserved delegation, immediate revocation, feature collisions/lifetime cleanup, independent registries and concurrent calls/duplicate registration.


Targeted permission synchronization is implemented through permissions.changed and the shared client registry/dispatch. ClientSnapshot refreshes on validated notifications; permissions.get and authorization read current server state. The desktop dialog uses the atomic update command and refreshes row availability when delegation changes. CampaignLibrary persists per-file read/write grants; the sheet tree and open sheets use those same grants. Global ManageLibrary (ManageSheets) overrides them without changing them.

The permission commands notify and refresh visible resources only after an effective persisted change. See session-permission-commands.md.

The repository-root CMakeLists.txt was configured with -S . -B build, Debug and Ninja. Fifteen library sources, both tools and seventeen native play suites compile under build/core/play; all seventeen suites pass through CTest on Windows. This includes RPC/transaction coverage, live notifications and existing streaming, identity and buffered-stop regressions. See development.md for exact commands; earlier standalone verification is historical.
