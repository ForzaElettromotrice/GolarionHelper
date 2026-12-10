#include "golarion/play/campaign_library.hpp"
#include <stdexcept>

namespace golarion::play
{
    const char *CampaignLibrary::audioFormatName(AudioFormat format)
    {
        switch (format) {
            case AudioFormat::Wav: return "wav";
            case AudioFormat::Mp3: return "mp3";
            case AudioFormat::Ogg: return "ogg";
        }
        throw std::invalid_argument("Unknown audio format");
    }

    CampaignLibrary::AudioFormat CampaignLibrary::parseAudioFormat(std::string_view name)
    {
        for (auto format : {AudioFormat::Wav, AudioFormat::Mp3, AudioFormat::Ogg})
            if (name == audioFormatName(format)) return format;
        throw std::invalid_argument("Unknown library audio format");
    }

    CampaignLibrary::AudioFormat CampaignLibrary::detectAudioFormat(std::string_view data)
    {
        const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(data[i]); };
        if (data.size() >= 12 && data.starts_with("RIFF") && data.substr(8, 4) == "WAVE") {
            bool format = false, samples = false;
            for (std::size_t i = 12; i + 8 <= data.size();) {
                const auto length = std::uint32_t(byte(i+4)) | (std::uint32_t(byte(i+5)) << 8) |
                    (std::uint32_t(byte(i+6)) << 16) | (std::uint32_t(byte(i+7)) << 24);
                if (length > data.size() - i - 8) break;
                format |= data.substr(i, 4) == "fmt " && length >= 16;
                samples |= data.substr(i, 4) == "data" && length > 0;
                if (format && samples) return AudioFormat::Wav;
                i += 8 + std::size_t(length) + (length % 2);
            }
        }
        if (data.size() >= 28 && data.starts_with("OggS") && byte(4) == 0 && (byte(5) & 2)) {
            const auto start = 27u + byte(26);
            if (byte(26) && start <= data.size()) {
                const auto packet = data.substr(start);
                if (packet.starts_with("OpusHead") || packet.starts_with("\x01vorbis")) return AudioFormat::Ogg;
            }
        }
        // Skip the optional ID3v2 tag; a tag alone is not an MPEG Layer III file.
        std::size_t frame = 0;
        if (data.size() >= 10 && data.starts_with("ID3")) {
            for (unsigned i = 6; i < 10; ++i) {
                if (byte(i) & 128) throw std::invalid_argument("Invalid ID3 tag length");
                frame = (frame << 7) | byte(i);
            }
            frame += 10 + (byte(3) == 4 && (byte(5) & 16) ? 10 : 0);
        }
        if (frame + 4 < data.size() && byte(frame) == 255 && (byte(frame+1) & 0xe6) == 0xe2 &&
            (byte(frame+1) & 0x18) != 8 && (byte(frame+2) & 0xf0) != 0xf0 && (byte(frame+2) & 12) != 12)
            return AudioFormat::Mp3;
        throw std::invalid_argument("Expected WAV, MP3 or Ogg Vorbis/Opus audio");
    }

    std::filesystem::path CampaignLibrary::audioPath(const std::string &id, AudioFormat format) const
    {
        validateId(id);
        if (directory_.empty()) return {};
        const auto dir = directory_.parent_path() / "audio";
        checkDirectory(dir);
        return dir / (id + "." + audioFormatName(format));
    }
}
