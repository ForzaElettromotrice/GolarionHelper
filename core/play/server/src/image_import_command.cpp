#include "golarion/play/campaign_library.hpp"
#include "golarion/play/server_protocol.hpp"
#include "golarion/play/permission_error.hpp"
#include "golarion/play/user_token.hpp"
#include "image_transfer.hpp"

namespace golarion::play
{
    void CampaignLibrary::discardUpload(const UserId &user) { uploads_.erase(user); }

    void CampaignLibrary::registerImportCommand(ServerProtocol &protocol, LibraryEntryKind kind)
    {
        static_assert(MaximumImageBytes == detail::ImageLimitBytes);
        const bool audio = kind == LibraryEntryKind::Audio;
        protocol.add_command(audio ? "library.importAudio" : "library.importImage", audio ? Permission::ImportAudio : Permission::ImportImages, [this, &protocol, kind](const CommandContext &context, const nlohmann::json &p) -> nlohmann::json {
            const auto &user = context.userId.value();
            const auto invalid = [] { return ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid media upload chunk"); };
            try
            {
                const auto &data = p.at("data").get_ref<const std::string &>();
                const bool continuation = p.contains("token");
                if (p.size() != (continuation ? 4u : 3u + p.contains("folderId"))) throw invalid();
                const bool final = p.at("final").get<bool>();
                if (data.empty() || data.size() % 2 || data.size() > 2 * detail::ImageChunkBytes) throw invalid();
                const auto digit = [&](char c) -> unsigned {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                    throw invalid();
                };
                std::vector<std::uint8_t> chunk(data.size() / 2);
                for (std::size_t i = 0; i < chunk.size(); ++i) chunk[i] = (digit(data[2*i]) << 4) | digit(data[2*i+1]);
                if (!continuation)
                {
                    auto name = p.at("name").get<std::string>();
                    if (name.size() > 1024) throw invalid();
                    validateName(name);
                    std::optional<std::string> folder;
                    if (p.contains("folderId")) { folder = p.at("folderId").get<std::string>(); validateId(*folder); }
                    uploads_.insert_or_assign(user, Upload{kind, UserToken::generate().value(), std::move(name), std::move(folder), {}});
                }
                auto it = uploads_.find(user);
                if (it == uploads_.end() || it->second.kind != kind || (continuation && (p.at("token").get_ref<const std::string &>() != it->second.token || p.at("offset") != it->second.bytes.size()))) throw invalid();
                auto &upload = it->second;
                if (chunk.size() > MaximumImageBytes - upload.bytes.size()) { uploads_.erase(it); throw invalid(); }
                upload.bytes.insert(upload.bytes.end(), chunk.begin(), chunk.end());
                if (!final) return {{"token", upload.token}};
                auto complete = uploads_.extract(it);
                const auto &file = complete.mapped();
                auto id = importMedia(user, file.name, file.folder, file.bytes, kind);
                protocol.publishSheetLists();
                return {{"id", id}};
            }
            catch (const nlohmann::json::exception &) { throw invalid(); }
            catch (const PermissionDenied &e) { throw ProtocolError(ProtocolErrorCode::Forbidden, e.what()); }
            catch (const std::invalid_argument &e) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, e.what()); }
        });
    }
}
