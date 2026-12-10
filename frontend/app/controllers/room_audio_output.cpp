#include "room_audio_output.hpp"
#include <QUrl>
#include <algorithm>

void RoomAudioOutput::update(const golarion::play::AudioTrack &track)
{
    const auto file = track.file;
    auto run = track.playback;
    const bool unavailable = track.unavailable;
    if (track.loop == loop_ && file == file_ && unavailable == unavailable_ && ((!run && !run_) || (run && run_ && run->runId == run_->runId))) return;
    loop_ = track.loop;
    unavailable_ = unavailable;
    run_ = std::move(run);
    applied_ = finished_ = false;
    if (file && !player_) {
        output_ = std::make_unique<QAudioOutput>();
        output_->setMuted(muted_);
        output_->setVolume(volume_);
        player_ = std::make_unique<QMediaPlayer>();
        player_->setAudioOutput(output_.get());
        connect(player_.get(), &QMediaPlayer::positionChanged, this, &RoomAudioOutput::progressChanged);
        connect(player_.get(), &QMediaPlayer::durationChanged, this, &RoomAudioOutput::progressChanged);
        connect(player_.get(), &QMediaPlayer::mediaStatusChanged, this, [this] {
            if (player_->mediaStatus() == QMediaPlayer::EndOfMedia && run_ && applied_) finished_ = true;
            synchronize();
            emit progressChanged();
        }, Qt::QueuedConnection);
    }
    if (player_) {
        player_->stop();
        player_->setLoops(loop_ ? QMediaPlayer::Infinite : QMediaPlayer::Once);
        if (!run_ && file == file_ && player_->position() != 0) player_->setPosition(0);
        if (file != file_) player_->setSource(file ? QUrl::fromLocalFile(QString::fromStdU16String(file->u16string())) : QUrl{});
    }
    file_ = file;
    synchronize();
    emit progressChanged();
}

void RoomAudioOutput::synchronize()
{
    if (!player_ || !file_ || !run_ || applied_) return;
    const auto status = player_->mediaStatus();
    if (status != QMediaPlayer::LoadedMedia && status != QMediaPlayer::BufferedMedia && status != QMediaPlayer::EndOfMedia) return;
    auto elapsed = run_->position(std::chrono::steady_clock::now()).count();
    if (loop_ && !run_->paused && duration() > 0) elapsed %= duration();
    applied_ = true;
    if (!run_->paused && duration() > 0 && elapsed >= duration()) { finished_ = true; return; }
    player_->setPosition(elapsed);
    if (!run_->paused) player_->play();
}

void RoomAudioOutput::setVolume(float volume)
{
    volume = std::clamp(volume, 0.0f, 1.0f);
    if (volume_ == volume) return;
    volume_ = volume;
    if (output_) output_->setVolume(volume_);
    emit volumeChanged();
}

void RoomAudioOutput::setMuted(bool muted)
{
    if (muted_ == muted) return;
    muted_ = muted;
    if (output_) output_->setMuted(muted);
    emit mutedChanged();
}
