#pragma once
#include "golarion/play/audio_mix.hpp"
#include <future>
#include <nlohmann/json_fwd.hpp>
namespace golarion::play
{
    class ClientProtocol;
    class ClientAudioManager
    {
      public:
        static std::future<nlohmann::json> insert(ClientProtocol &, std::string asset, AudioInsert mode, std::string target);
        static std::future<nlohmann::json> control(ClientProtocol &, std::string id, PlaybackAction action, std::int64_t duration, std::int64_t position,
                                                   bool loop, std::string target);
        void applyList(const nlohmann::json &payload);
        std::shared_ptr<const AudioMix> view() const
        {
            return view_;
        }
        std::optional<nlohmann::json> request();
        bool accept(const nlohmann::json *result);

      private:
        std::shared_ptr<const AudioMix> view_;
        std::string asset_;
        std::shared_ptr<const std::filesystem::path> file_;
        std::size_t offset_ = 0, total_ = 0;
    };
} // namespace golarion::play
