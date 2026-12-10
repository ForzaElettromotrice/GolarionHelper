#pragma once
#include "golarion/play/audio_mix.hpp"

namespace golarion::play
{
    class CampaignLibrary;
    class ServerProtocol;
    class SessionAudioManager final
    {
      public:
        SessionAudioManager(const std::filesystem::path &directory, const CampaignLibrary &library);
        void registerCommands(ServerProtocol &protocol, const CampaignLibrary &library);
        bool forget(const std::vector<std::string> &ids);

      private:
        std::filesystem::path archive_;
        AudioMix tracks_;
        void save(const AudioMix &tracks) const;
    };
} // namespace golarion::play
