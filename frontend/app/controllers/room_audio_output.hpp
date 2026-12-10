#pragma once

#include "golarion/play/audio_mix.hpp"
#include <QAudioOutput>
#include <QMediaPlayer>

class RoomAudioOutput final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qint64 position READ position NOTIFY progressChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY progressChanged)
    Q_PROPERTY(bool finished READ finished NOTIFY progressChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY progressChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(float volume READ volume WRITE setVolume NOTIFY volumeChanged)
public:
    void update(const golarion::play::AudioTrack &track);
    qint64 position() const { return finished_ ? duration() : player_ ? player_->position() : 0; }
    qint64 duration() const { return player_ ? player_->duration() : 0; }
    bool finished() const { return finished_; }
    bool failed() const { return unavailable_ || (player_ && player_->mediaStatus() == QMediaPlayer::InvalidMedia); }
    bool muted() const { return muted_; }
    void setMuted(bool muted);
    float volume() const { return volume_; }
    void setVolume(float volume);
signals:
    void progressChanged();
    void mutedChanged();
    void volumeChanged();
private:
    void synchronize();
    std::shared_ptr<const std::filesystem::path> file_;
    std::unique_ptr<QAudioOutput> output_;
    std::unique_ptr<QMediaPlayer> player_;
    std::optional<golarion::play::Playback> run_;
    float volume_ = 1.0f;
    bool loop_ = false, applied_ = false, finished_ = false, muted_ = false, unavailable_ = false;
};
