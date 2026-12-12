#pragma once

#include <cstdint>
#include <initializer_list>
#include <stdexcept>

namespace golarion::play
{
    enum class Permission : std::uint64_t
    {
        Any = 0,
        NoAuth = 1ULL << 63, // Command-only marker, never part of a participant mask.
        Permission1 = 1ULL << 0,
        Permission2 = 1ULL << 1,
        Permission3 = 1ULL << 2,
        ManageLibrary = 1ULL << 3,
        ManageSheets = ManageLibrary, // Existing sheet commands use the same serialized bit.
        ManageRooms = 1ULL << 4,
        RoomManager = ManageRooms,
        Permission5 = RoomManager, // Former name of the same serialized bit.
        ChangePermissions = 1ULL << 5,
        ImportImages = 1ULL << 6,
        ManageAudio = 1ULL << 7,
        ObserveRooms = 1ULL << 9,
        NavigateRooms = 1ULL << 10,
        MoveParticipants = 1ULL << 11,
        ViewMasterLayer = 1ULL << 12,
        EditMapLayer = 1ULL << 13,
        EditMasterLayer = 1ULL << 14,
        EditPlayerLayer = 1ULL << 15,
        MovePlayerPieces = 1ULL << 16,
        ReadAllLibrary = 1ULL << 17,
        WriteSharedSheets = 1ULL << 18,
        ImportAudio = 1ULL << 19,
        DrawRoom = 1ULL << 20,
        AddRoomText = 1ULL << 21
    };

    enum class PermissionPreset
    {
        Master,
        Player,
        Spectator
    };

    class PermissionSet final
    {
    public:
        constexpr PermissionSet() noexcept = default;
        constexpr PermissionSet(Permission permission) : bits_(validatedBit(permission)) {}
        constexpr PermissionSet(std::initializer_list<Permission> permissions)
        {
            for (const auto permission : permissions) bits_ |= validatedBit(permission);
        }

        static constexpr PermissionSet all() noexcept
        {
            return {Permission::Permission1, Permission::Permission2, Permission::Permission3, Permission::ManageLibrary, Permission::RoomManager, Permission::ChangePermissions, Permission::ImportImages, Permission::ManageAudio, Permission::ObserveRooms, Permission::NavigateRooms, Permission::MoveParticipants, Permission::ViewMasterLayer, Permission::EditMapLayer, Permission::EditMasterLayer, Permission::EditPlayerLayer, Permission::MovePlayerPieces, Permission::ReadAllLibrary, Permission::WriteSharedSheets, Permission::ImportAudio, Permission::DrawRoom, Permission::AddRoomText};
        }

        static constexpr PermissionSet fromMask(std::uint64_t mask)
        {
            if ((mask & ~all().bits_) != 0) throw std::invalid_argument("permission mask contains unknown bits");
            PermissionSet result;
            result.bits_ = mask;
            return result;
        }

        constexpr std::uint64_t toMask() const noexcept { return bits_; }

        constexpr bool hasAll(PermissionSet required) const noexcept { return (bits_ & required.bits_) == required.bits_; }
        constexpr bool hasAny(PermissionSet candidates) const noexcept { return (bits_ & candidates.bits_) != 0; }
        constexpr void add(PermissionSet permissions) noexcept { bits_ |= permissions.bits_; }
        constexpr void remove(PermissionSet permissions) noexcept { bits_ &= ~permissions.bits_; }
        constexpr bool operator==(const PermissionSet &) const noexcept = default;

    private:
        static constexpr std::uint64_t validatedBit(Permission permission)
        {
            switch (permission)
            {
                case Permission::Any:
                case Permission::NoAuth: throw std::invalid_argument("Command access requirements are not assignable permissions");
                case Permission::Permission1:
                case Permission::Permission2:
                case Permission::Permission3:
                case Permission::ManageLibrary:
                case Permission::RoomManager:
                case Permission::ManageAudio:
                case Permission::ObserveRooms:
                case Permission::NavigateRooms:
                case Permission::MoveParticipants:
                case Permission::ViewMasterLayer:
                case Permission::EditMapLayer:
                case Permission::EditMasterLayer:
                case Permission::EditPlayerLayer:
                case Permission::MovePlayerPieces:
                case Permission::ReadAllLibrary:
                case Permission::WriteSharedSheets:
                case Permission::ImportAudio:
                case Permission::DrawRoom:
                case Permission::AddRoomText:
                case Permission::ImportImages:
                case Permission::ChangePermissions:
                    return static_cast<std::uint64_t>(permission);
            }
            throw std::invalid_argument("unknown permission flag");
        }

        std::uint64_t bits_ = 0;
    };

    constexpr PermissionSet operator|(PermissionSet left, PermissionSet right) noexcept
    {
        left.add(right);
        return left;
    }

    constexpr PermissionSet operator|(Permission left, Permission right)
    {
        return PermissionSet(left) | PermissionSet(right);
    }

    constexpr PermissionSet permissionsForPreset(PermissionPreset preset)
    {
        switch (preset)
        {
            case PermissionPreset::Master: { auto flags = PermissionSet::all(); flags.remove(Permission::ChangePermissions); return flags; }
            case PermissionPreset::Player: return {Permission::WriteSharedSheets, Permission::MovePlayerPieces, Permission::DrawRoom, Permission::AddRoomText};
            case PermissionPreset::Spectator: return {Permission::ObserveRooms, Permission::ViewMasterLayer, Permission::ReadAllLibrary};
        }
        throw std::invalid_argument("unknown permission preset");
    }
}
