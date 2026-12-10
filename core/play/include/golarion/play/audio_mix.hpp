#pragma once
#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace golarion::play
{
    enum class PlaybackAction
    {
        Play,
        Pause,
        Stop,
        Seek,
        Loop,
        Remove,
        ReplaceTarget
    };
    enum class AudioInsert
    {
        Solo,
        Add,
        Replace
    };
    struct Playback
    {
        std::string runId;
        std::chrono::steady_clock::time_point started;
        std::chrono::milliseconds duration{}, offset{};
        bool paused = false;
        std::chrono::milliseconds position(std::chrono::steady_clock::time_point now) const
        {
            return paused ? offset : offset + std::chrono::duration_cast<std::chrono::milliseconds>(now - started);
        }
    };
    struct AudioTrack
    {
        std::string id, assetId, name;
        bool loop = false;
        std::optional<Playback> playback{};
        std::shared_ptr<const std::filesystem::path> file{};
        bool unavailable = false;
    };
    using AudioMix = std::vector<AudioTrack>;
} // namespace golarion::play
