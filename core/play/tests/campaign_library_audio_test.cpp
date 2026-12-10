#include "host_client.hpp"
#include "golarion/play/session_server.hpp"
#include <fstream>
#include <iostream>
#include <thread>

namespace
{
    using namespace golarion::play;
    namespace fs = std::filesystem;

    void check(bool result, const char *reason)
    {
        if (!result) throw std::runtime_error(reason);
    }

    template<typename F> bool denied(F action)
    {
        try { action(); } catch (const ProtocolError &) { return true; }
        return false;
    }

    // Mono PCM, long enough to require more than one network chunk.
    std::string wave()
    {
        const unsigned samples = 160000;
        std::string bytes = "RIFF";
        const auto append = [&](unsigned value, int length) {
            for (int i = 0; i < length; ++i) bytes.push_back(static_cast<char>((value >> (8*i)) & 255));
        };
        append(36 + samples, 4);
        bytes += "WAVEfmt ";
        append(16, 4); append(1, 2); append(1, 2); append(8000, 4); append(8000, 4);
        append(1, 2); append(8, 2);
        bytes += "data";
        append(samples, 4);
        bytes.append(samples, static_cast<char>(128));
        return bytes;
    }

    template<class Predicate> auto expectMix(SessionClient &client, Predicate match) {
        for (int i=0;i<300;++i) {
            auto mix=client.toView<SessionSection::Audio>();
            if (mix && match(*mix)) return mix;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        throw std::runtime_error("Missing expected session audio mix");
    }

    void expectAudio(SessionClient &client, const std::string &id, const std::string &folder)
    {
        for (int i = 0; i < 200; ++i) {
            auto view = client.toView<SessionSection::Library>();
            if (view && view->audio.size() == 1 && view->audio.front().id == id &&
                view->audio.front().folderId == folder && view->folders.size() == 1) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        throw std::runtime_error("Missing audio or parent in the library view");
    }
}

int main()
{
    try {
        const auto root = fs::temp_directory_path() / ("golarion-audio-test-" + UserToken::generate().value());
        check(fs::create_directory(root), "Cannot create temporary campaign");
        struct Cleanup { fs::path path; ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); } } cleanup{root};
        const auto file = root / "theme.wav";
        std::ofstream(file, std::ios::binary) << wave();
        std::string id, folder;
        {
            SessionServer server("host", {}, root);
            const auto port = server.startHosting("127.0.0.1", 0);
            SessionClient host, player;
            test::connectHost(host, server, port);
            auto user = player.joinSession("127.0.0.1", port, SessionCode(server.getSessionCode())).get().userId;
            host.updatePermissions(user, Permission::ImportImages, {}).get();
            check(denied([&] { player.importAudio(file).get(); }), "Image permission authorized audio upload");
            folder = host.createLibraryEntry(LibraryCreateKind::Folder, "Scene").get().at("id");
            id = host.importAudio(file, folder).get().at("id");
            expectAudio(host, id, folder);
            auto theirs = player.toView<SessionSection::Library>();
            check(!theirs || theirs->audio.empty(), "Import implicitly shared audio");
            check(denied([&]{player.insertAudio(id,AudioInsert::Add).get();}),"Player added track");
            host.updatePermissions(user,Permission::RoomManager,{}).get();
            check(denied([&]{player.insertAudio(id,AudioInsert::Add).get();}),"Room manager controlled audio");
            host.updatePermissions(user,Permission::ManageAudio,Permission::RoomManager).get();
            check(denied([&]{player.insertAudio(id,AudioInsert::Add).get();}),"Audio manager bypassed library access");
            auto first=host.insertAudio(id,AudioInsert::Solo).get().at("id").get<std::string>();
            auto mix=expectMix(player,[](const auto &m){return m.size()==1 && m[0].file && m[0].playback;});
            std::ifstream bytes(*mix->front().file,std::ios::binary);
            check(std::string(std::istreambuf_iterator<char>{bytes},{})==wave(),"Audio bytes changed");
            check(player.toView<SessionSection::Library>()->audio.empty(),"Playback granted library access");
            host.setLibraryAccess(id,user,LibraryAccess::Read).get();
            expectAudio(player,id,folder);
            auto second=player.insertAudio(id,AudioInsert::Add).get().at("id").get<std::string>();
            player.controlAudio(first,PlaybackAction::Loop,20000,0,true).get();
            auto both=expectMix(host,[](const auto &m){return m.size()==2 && m[0].loop && !m[1].loop && m[1].playback;});
            auto run=both->front().playback->runId;
            auto replaced=player.insertAudio(id,AudioInsert::Replace,second).get().at("id").get<std::string>();
            expectMix(host,[&](const auto &m){return m.size()==2 && m[1].id==replaced && m[0].playback->runId==run;});
            check(denied([&]{player.controlAudio(first,PlaybackAction::Seek,20000,20001).get();}),"Out of range seek accepted");
            player.controlAudio(first,PlaybackAction::Pause,20000).get();
            expectMix(host,[](const auto &m){return m[0].playback->paused && !m[1].playback->paused;});
            player.controlAudio(first,PlaybackAction::ReplaceTarget,0,0,false,replaced).get();
            expectMix(host,[&](const auto &m){return m.size()==1 && m[0].id==first && m[0].loop;});
            std::ofstream(file, std::ios::binary) << "not audio";
            check(denied([&] { host.importAudio(file).get(); }), "Invalid audio accepted");
        }
        {
            SessionServer server("host", {}, root);
            const auto port = server.startHosting("127.0.0.1", 0);
            SessionClient host;
            test::connectHost(host, server, port);
            expectAudio(host, id, folder);
            expectMix(host,[&](const auto &m){return m.size()==1 && m[0].assetId==id && m[0].loop && !m[0].playback;});
            const auto stored = root / "audio" / (id + ".wav");
            std::ifstream in(stored, std::ios::binary);
            check(std::string(std::istreambuf_iterator<char>{in}, {}) == wave(), "Stored payload changed");
            in.close();
            host.deleteLibraryEntry(folder).get();
            expectMix(host,[](const auto &m){return m.empty();});
            check(!fs::exists(stored), "Recursive deletion left the audio file");
        }
    } catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
