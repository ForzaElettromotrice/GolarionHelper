#include "golarion/play/session_audio_manager.hpp"
#include "atomic_file.hpp"
#include "golarion/play/campaign_library.hpp"
#include "golarion/play/server_protocol.hpp"
#include <algorithm>
#include <fstream>
#include <set>

namespace golarion::play
{
    using Json = nlohmann::json;
    using namespace std::chrono;
    namespace
    {
        constexpr std::size_t MaxTracks = 32;
        auto invalid()
        {
            return ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid session audio request");
        }
        PlaybackAction parsePlaybackAction(const std::string &name)
        {
            if (name == "play")
                return PlaybackAction::Play;
            if (name == "pause")
                return PlaybackAction::Pause;
            if (name == "stop")
                return PlaybackAction::Stop;
            if (name == "seek")
                return PlaybackAction::Seek;
            if (name == "loop")
                return PlaybackAction::Loop;
            if (name == "remove")
                return PlaybackAction::Remove;
            if (name == "replaceTarget")
                return PlaybackAction::ReplaceTarget;
            throw invalid();
        }
        AudioInsert parseAudioInsert(const std::string &name)
        {
            if (name == "solo")
                return AudioInsert::Solo;
            if (name == "add")
                return AudioInsert::Add;
            if (name == "replace")
                return AudioInsert::Replace;
            throw invalid();
        }
        Json metadata(const AudioTrack &t)
        {
            return {{"id", t.id}, {"asset", t.assetId}, {"name", t.name}, {"loop", t.loop}};
        }
        milliseconds offset(const AudioTrack &t, steady_clock::time_point now)
        {
            auto pos = t.playback->position(now);
            const auto length = t.playback->duration;
            return t.loop && length.count() > 0 ? pos % length : pos;
        }
        void start(AudioTrack &t, milliseconds pos = {}, milliseconds duration = {}, bool paused = false)
        {
            t.playback = Playback{UserToken::generate().value(), steady_clock::now(), duration, pos, paused};
        }
    } // namespace

    SessionAudioManager::SessionAudioManager(const std::filesystem::path &dir, const CampaignLibrary &library)
    {
        if (dir.empty())
            return;
        archive_ = dir / "audio-mix.json";
        const auto status = std::filesystem::symlink_status(archive_);
        if (!std::filesystem::exists(status))
            return;
        if (!std::filesystem::is_regular_file(status))
            throw std::runtime_error("Invalid campaign audio archive");
        const auto rows = Json::parse(std::ifstream(archive_)).get<Json::array_t>();
        std::set<std::string> ids;
        if (rows.size() > MaxTracks)
            throw invalid();
        for (const auto &row : rows)
        {
            AudioTrack track{row.at("id").get<std::string>(), row.at("asset").get<std::string>(), row.at("name").get<std::string>(),
                             row.at("loop").get<bool>()};
            if (track.id.empty() || !ids.insert(track.id).second)
                throw invalid();
            if (library.kindOf(track.assetId) == LibraryEntryKind::Audio)
                tracks_.push_back(std::move(track));
        }
    }

    void SessionAudioManager::save(const AudioMix &tracks) const
    {
        if (archive_.empty())
            return;
        auto rows = Json::array();
        for (const auto &t : tracks)
            rows.push_back(metadata(t));
        detail::writeAtomicFile(archive_, rows.dump());
    }

    bool SessionAudioManager::forget(const std::vector<std::string> &ids)
    {
        if (!std::erase_if(tracks_, [&](const auto &t) { return std::ranges::find(ids, t.assetId) != ids.end(); }))
            return false;
        try
        {
            save(tracks_);
        }
        catch (const std::system_error &)
        {
        } // Reload also filters deleted assets.
        return true;
    }

    void SessionAudioManager::registerCommands(ServerProtocol &protocol, const CampaignLibrary &library)
    {
        protocol.setAudioProvider(
            [this](const UserId &)
            {
                auto rows = Json::array();
                for (const auto &t : tracks_)
                {
                    auto row = metadata(t);
                    if (t.playback)
                    {
                        const auto pos = offset(t, steady_clock::now());
                        if (t.playback->paused || t.playback->duration.count() == 0 || pos < t.playback->duration)
                            row["playback"] = {{"run", t.playback->runId}, {"ms", pos.count()}, {"paused", t.playback->paused}};
                    }
                    rows.push_back(std::move(row));
                }
                return Json{{"tracks", std::move(rows)}};
            });
        protocol.add_command("audio.insert", Permission::ManageAudio,
                             [this, &protocol, &library](const CommandContext &ctx, const Json &p)
                             {
                                 const auto asset = p.at("asset").get<std::string>();
                                 const auto visible = library.list(*ctx.userId);
                                 const auto entry = std::ranges::find(visible.entries, asset, &LibraryEntryView::id);
                                 if (entry == visible.entries.end() || entry->kind != LibraryEntryKind::Audio)
                                     throw ProtocolError(ProtocolErrorCode::Forbidden, "Expected readable library audio");
                                 AudioMix next = tracks_;
                                 const auto mode = parseAudioInsert(p.at("mode").get<std::string>());
                                 if (mode == AudioInsert::Solo)
                                     next.clear();
                                 AudioTrack track{UserToken::generate().value(), asset, entry->name};
                                 start(track);
                                 if (mode == AudioInsert::Replace)
                                 {
                                     const auto it = std::ranges::find(next, p.at("target").get<std::string>(), &AudioTrack::id);
                                     if (it == next.end())
                                         throw invalid();
                                     *it = track;
                                 }
                                 else
                                 {
                                     if ((mode != AudioInsert::Add && mode != AudioInsert::Solo) || next.size() >= MaxTracks)
                                         throw invalid();
                                     next.push_back(track);
                                 }
                                 save(next);
                                 tracks_.swap(next);
                                 protocol.publishAudio();
                                 return Json{{"id", track.id}};
                             });
        protocol.add_command("audio.control", Permission::ManageAudio,
                             [this, &protocol](const CommandContext &, const Json &p)
                             {
                                 auto next = tracks_;
                                 auto it = std::ranges::find(next, p.at("id").get<std::string>(), &AudioTrack::id);
                                 if (it == next.end())
                                     throw invalid();
                                 auto &t = *it;
                                 auto &run = t.playback;
                                 const auto action = parsePlaybackAction(p.at("action").get<std::string>());
                                 auto pos = run ? offset(t, steady_clock::now()) : milliseconds{};
                                 auto length = milliseconds(p.value("durationMs", std::int64_t{}));
                                 if (length.count() < 0 || length.count() > 315360000000LL)
                                     throw invalid();
                                 if (!length.count() && run)
                                     length = run->duration;
                                 if (length.count() && t.loop)
                                     pos %= length;
                                 const bool active = run && !run->paused && (!length.count() || pos < length);
                                 bool persist = false;
                                 if (action == PlaybackAction::Remove)
                                 {
                                     next.erase(it);
                                     persist = true;
                                 }
                                 else if (action == PlaybackAction::ReplaceTarget)
                                 {
                                     auto target = std::ranges::find(next, p.at("target").get<std::string>(), &AudioTrack::id);
                                     if (target == next.end() || target == it)
                                         throw invalid();
                                     auto moved = *it;
                                     next.erase(it);
                                     *std::ranges::find(next, p.at("target").get<std::string>(), &AudioTrack::id) = std::move(moved);
                                     persist = true;
                                 }
                                 else if (action == PlaybackAction::Loop)
                                 {
                                     bool loop = p.at("enabled").get<bool>();
                                     if (t.loop != loop && run && (active || run->paused))
                                         start(t, pos, length, run->paused);
                                     if (run && !active && !run->paused)
                                         run.reset();
                                     t.loop = loop;
                                     persist = true;
                                 }
                                 else if (action == PlaybackAction::Stop)
                                     run.reset();
                                 else if (action == PlaybackAction::Play)
                                     start(t, run && run->paused && pos < length ? pos : milliseconds{}, length);
                                 else if (action == PlaybackAction::Pause)
                                 {
                                     if (active)
                                         start(t, pos, length, true);
                                 }
                                 else if (action == PlaybackAction::Seek)
                                 {
                                     const auto target = milliseconds(p.at("positionMs").get<std::int64_t>());
                                     if (target.count() < 0 || !length.count() || target > length)
                                         throw invalid();
                                     start(t, target, length, !active || target == length);
                                 }
                                 else
                                     throw invalid();
                                 if (persist)
                                     save(next);
                                 tracks_.swap(next);
                                 protocol.publishAudio();
                                 return Json::object();
                             });
        protocol.add_command("audio.chunk", Permission::Any,
                             [this, &library](const CommandContext &, const Json &p)
                             {
                                 const auto id = p.at("id").get<std::string>();
                                 if (std::ranges::find(tracks_, id, &AudioTrack::assetId) == tracks_.end())
                                     throw ProtocolError(ProtocolErrorCode::Forbidden, "Audio is not in the session mix");
                                 if (!p.at("offset").is_number_unsigned())
                                     throw invalid();
                                 const auto chunk = library.readMediaChunk(id, p.at("offset").get<std::size_t>(), LibraryEntryKind::Audio);
                                 constexpr char digits[] = "0123456789abcdef";
                                 std::string hex;
                                 hex.reserve(chunk.bytes.size() * 2);
                                 for (unsigned char c : chunk.bytes)
                                 {
                                     hex += digits[c >> 4];
                                     hex += digits[c & 15];
                                 }
                                 return Json{{"data", std::move(hex)}, {"total", chunk.total}};
                             });
    }
} // namespace golarion::play
