//
// Created by love-yuri on 2026/11/25.
//

export module player:bass24_player;

import :audio_player;
import :bass24;
import models;
import qq_music_api;
import std;
import store;
import yuri.core;
import yuri.ui.runtime;

namespace player {

/** 使用 BASS 24 实现的基础音频播放器。 */
export class Bass24Player final : public AudioPlayer {
public:
  /** 恢复上次播放的歌曲，等待用户主动播放。 */
  Bass24Player();

  /**
   * 打开音源并替换当前歌曲。
   * @param song_info 歌曲信息
   * @param source 已解析的本地路径或网络音频 URL
   */
  void play_song(const SongInfo &song_info, AudioSource source) override;

  /** 启动或恢复当前歌曲。 */
  void play() override;

  /** 暂停当前歌曲。 */
  void pause() override;

  /** 停止播放并释放音频流。 */
  void stop() override;

  /**
   * 跳转到指定位置。
   * @param seconds 目标位置距歌曲起点的秒数
   * @return 是否成功跳转
   */
  bool seek(double seconds) override;

  /**
   * 设置当前音量并保存到下一首歌曲。
   * @param volume 目标音量
   */
  void set_volume(float volume) override;

  /** 返回当前播放音量。 */
  [[nodiscard]] float volume() const noexcept {
    return volume_;
  }

  /**
   * 查询当前播放进度。
   * @return 当前播放位置，单位为秒
   */
  [[nodiscard]] double position() const override;

  /**
   * 查询当前歌曲时长。
   * @return 当前歌曲时长，单位为秒，未知时为 0
   */
  [[nodiscard]] double duration() const override;

private:
  bass24::Bass24 bass_;                                       // BASS 音频流
  std::optional<AudioSource> source_;                         // 停止后可以重新打开的音源
  float volume_ = 1.0f;                                       // 已应用到播放器的音量
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>(); // 异步恢复时检查播放器是否存活
};

Bass24Player::Bass24Player() {
  volume_ = std::clamp(store::setting_store->volume.get(), 0.0f, 1.0f);
  const auto &mid = store::setting_store->last_song_mid.get();
  if (mid.empty()) return;

  // 加载上次正在播放的歌曲
  thread_manager->addTask([this, mid, lifetime = std::weak_ptr(lifetime_)] {
    try {
      const auto track = get_song_info(mid);
      if (!track) return;
      auto song = std::make_shared<const SongInfo>(SongInfo::from_api(*track));
      ui::dispatcher.post([this, lifetime, song = std::move(song)] {
        // 用户已选歌时，迟到的恢复请求不能覆盖当前歌曲。
        if (lifetime.expired() || current_song()) return;
        set_current_song(song);
      });
    } catch (const std::exception &error) {
      warn("恢复上次播放的歌曲失败: {}", error.what());
    }
  });
}

void Bass24Player::play_song(const SongInfo &song_info, AudioSource source) {
  bass_.close();
  set_state(PlaybackState::loading);
  set_current_song(std::make_shared<const SongInfo>(song_info));

  source_ = std::move(source);
  const auto *const path = std::get_if<std::filesystem::path>(&*source_);
  const bool opened =
    path ? bass_.open_file(*path) : bass_.open_url(std::get<std::string>(*source_));
  if (
    !opened || !bass_.set_volume(volume_) || !bass_.watch_end([this] {
      stop();
      finished.emit();
    })
    || !bass_.play(false)
  ) {
    bass_.close();
    source_.reset();
    set_state(PlaybackState::error);
    return;
  }

  // 音源真正开始播放后才替换记录，打开失败时保留上一首。
  store::setting_store->last_song_mid.set(song_info.mid);
  set_state(PlaybackState::playing);
}

void Bass24Player::play() {
  if (state() == PlaybackState::paused) {
    set_state(bass_.play(false) ? PlaybackState::playing : PlaybackState::error);
  } else if (state() == PlaybackState::stopped || state() == PlaybackState::error) {
    if (const auto song = current_song()) {
      if (source_) {
        play_song(*song, *source_);
      } else {
        play_song_auto(*song);
      }
    }
  }
}

void Bass24Player::pause() {
  if (state() == PlaybackState::playing && bass_.pause()) {
    set_state(PlaybackState::paused);
  }
}

void Bass24Player::stop() {
  bass_.close();
  set_state(PlaybackState::stopped);
}

bool Bass24Player::seek(const double seconds) {
  return bass_.set_position_sec(seconds);
}

void Bass24Player::set_volume(const float volume) {
  if (!(volume >= 0.0f && volume <= 1.0f)) return;
  if (volume != volume_ && (!bass_.is_open() || bass_.set_volume(volume))) {
    volume_ = volume;
    volume_changed.emit(volume_);
    store::setting_store->volume.set(volume);
  }
}

double Bass24Player::position() const {
  return bass_.position_sec();
}

double Bass24Player::duration() const {
  if (const auto seconds = bass_.duration_sec(); seconds > 0) {
    return seconds;
  }
  const auto song = current_song();
  return song ? song->duration : 0;
}

/**
 * 全局player
 */
export Bass24Player &bass24_player() {
  static Bass24Player instance;
  return instance;
}

} // namespace player
