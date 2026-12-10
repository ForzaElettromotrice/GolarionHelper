#include "golarion/play/client_audio_manager.hpp"
#include "client_wire.hpp"
#include "media_download.hpp"
#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
namespace golarion::play
{
    using Json = nlohmann::json;
    std::future<Json> ClientAudioManager::insert(ClientProtocol &p, std::string asset, AudioInsert mode, std::string target)
    {
        return ClientWire::request(p, "audio.insert",
                                   {{"asset", asset},
                                    {"mode", mode == AudioInsert::Solo  ? "solo"
                                             : mode == AudioInsert::Add ? "add"
                                                                        : "replace"},
                                    {"target", target}});
    }
    std::future<Json> ClientAudioManager::control(ClientProtocol &p, std::string id, PlaybackAction action, std::int64_t duration, std::int64_t position,
                                                  bool loop, std::string target)
    {
        Json args{{"id", id}, {"durationMs", duration}};
        switch (action)
        {
        case PlaybackAction::Play:
            args["action"] = "play";
            break;
        case PlaybackAction::Pause:
            args["action"] = "pause";
            break;
        case PlaybackAction::Stop:
            args["action"] = "stop";
            break;
        case PlaybackAction::Seek:
            args["action"] = "seek";
            args["positionMs"] = position;
            break;
        case PlaybackAction::Loop:
            args["action"] = "loop";
            args["enabled"] = loop;
            break;
        case PlaybackAction::Remove:
            args["action"] = "remove";
            break;
        case PlaybackAction::ReplaceTarget:
            args["action"] = "replaceTarget";
            args["target"] = target;
            break;
        }
        return ClientWire::request(p, "audio.control", std::move(args));
    }
    void ClientAudioManager::applyList(const Json &p)
    {
        auto next = std::make_shared<AudioMix>();
        std::set<std::string> ids;
        for (const auto &row : p.at("tracks").get_ref<const Json::array_t &>())
        {
            AudioTrack t{row.at("id").get<std::string>(), row.at("asset").get<std::string>(), row.at("name").get<std::string>(), row.at("loop").get<bool>()};
            if (next->size() >= 32 || t.id.empty() || t.assetId.empty() || !ids.insert(t.id).second)
                throw std::invalid_argument("Invalid audio mix");
            if (row.contains("playback"))
            {
                const auto &r = row.at("playback");
                const auto ms = r.at("ms").get<std::int64_t>();
                if (ms < 0 || ms > 315360000000LL)
                    throw std::invalid_argument("Invalid audio position");
                t.playback =
                    Playback{r.at("run").get<std::string>(), std::chrono::steady_clock::now(), {}, std::chrono::milliseconds(ms), r.at("paused").get<bool>()};
            }
            if (view_)
            {
                auto i = std::ranges::find(*view_, t.assetId, &AudioTrack::assetId);
                if (i != view_->end())
                {
                    t.file = i->file;
                    t.unavailable = i->unavailable;
                }
            }
            next->push_back(std::move(t));
        }
        if (std::ranges::find(*next, asset_, &AudioTrack::assetId) == next->end())
        {
            asset_.clear();
            file_.reset();
            offset_ = total_ = 0;
        }
        view_ = std::move(next);
    }
    std::optional<Json> ClientAudioManager::request()
    {
        if (!view_)
            return {};
        if (asset_.empty())
            for (const auto &t : *view_)
                if (!t.file && !t.unavailable)
                {
                    asset_ = t.assetId;
                    break;
                }
        if (asset_.empty())
            return {};
        return Json{{"id", asset_}, {"offset", offset_}};
    }
    bool ClientAudioManager::accept(const Json *result)
    {
        if (asset_.empty())
            return false;
        bool failed = false;
        try
        {
            if (!detail::appendMediaChunk(result, file_, offset_, total_))
                return false;
        }
        catch (const std::exception &)
        {
            failed = true;
        }
        auto next = std::make_shared<AudioMix>(*view_);
        for (auto &t : *next)
            if (t.assetId == asset_)
            {
                if (!failed)
                    t.file = file_;
                t.unavailable = failed;
            }
        asset_.clear();
        file_.reset();
        offset_ = total_ = 0;
        view_ = std::move(next);
        return true;
    }
} // namespace golarion::play
