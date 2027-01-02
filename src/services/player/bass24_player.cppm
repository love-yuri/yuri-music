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
  Signal<> seeked; // 主动跳转成功，暂停时也要同步歌词和进度

  /** 恢复上次播放的歌曲，等待用户主动播放。 */
  Bass24Player();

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

  /** 按实际打开的音频流判断音质，避免把歌曲可选的最高音质当成当前音质。 */
  [[nodiscard]] AudioQuality quality() const;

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

  /** 读取当前音频流的频谱，供播放界面绘制音柱。 */
  [[nodiscard]] std::array<float, 1024> spectrum() const;

  /** 当前流的采样率（Hz），用于把频谱下标换算成频率。 */
  [[nodiscard]] unsigned sample_rate() const {
    return sample_rate_;
  }

private:
  /** 释放上一次选曲的音频流和音源。 */
  void reset_source() override;

  /**
   * 在工作线程打开独立的 BASS 流，回到 UI 线程后开始播放。
   * @param source 本地文件路径或网络地址
   * @param quality 音源档位
   */
  ui::runtime::DetachedTask open_source(AudioSource source, AudioQuality quality) override;

  /** 恢复上次播放的歌曲。
   * @param mid 上次播放的歌曲标识
   */
  ui::runtime::DetachedTask restore_song(std::string mid);

  unsigned sample_rate_ = 0;                            // 当前流采样率
  bass24::Bass24 bass_;                                 // 当前音频流
  std::optional<AudioSource> source_;                   // 停止后可以重新打开的音源
  AudioQuality source_quality_ = AudioQuality::unknown; // 已解析音源的档位
  float volume_ = 1.0f;                                 // 已应用到播放器的音量
};

Bass24Player::Bass24Player() {
  volume_ = std::clamp(store::setting_store->volume.get(), 0.0f, 1.0f);
  const auto &mid = store::setting_store->last_song_mid.get();
  if (mid.empty()) return;

  restore_song(mid);
}

ui::runtime::DetachedTask Bass24Player::restore_song(const std::string mid) {
  try {
    const auto track = co_await get_song_info(mid);
    if (!track) co_return;
    const auto song = std::make_shared<const SongInfo>(SongInfo::from_api(*track));
    co_await ui::runtime::ui_thread();
    // 用户已选歌时，迟到的恢复请求不能覆盖当前歌曲。
    if (!current_song() && play_request_ == 0) {
      set_current_song(song);
    }
  } catch (const std::exception &) {
    // 获取详情失败时保留本地 MID，下次启动可重试。
  }
}

void Bass24Player::reset_source() {
  bass_.close();
  sample_rate_ = 0;
  source_.reset();
  source_quality_ = AudioQuality::unknown;
}

ui::runtime::DetachedTask
Bass24Player::open_source(AudioSource source, const AudioQuality quality) {
  const auto request = play_request_;
  co_await ui::runtime::background();
  // 网络流打开时可能等待连接和缓冲，不能阻塞界面或复用正在播放的流。
  bass24::Bass24 stream;
  const auto *const path = std::get_if<std::filesystem::path>(&source);
  const bool opened =
    path ? stream.open_file(*path) : stream.open_url(std::get<std::string>(source));
  co_await ui::runtime::ui_thread();
  if (request != play_request_) co_return;

  bass_.adopt_stream(stream);
  sample_rate_ = bass_.stream_info().sample_rate;
  source_ = std::move(source);
  source_quality_ = quality;
  if (
    !opened || !bass_.set_volume(volume_) || !bass_.watch_end([this] {
      stop();
      finished.emit();
    })
    || !bass_.play(false)
  ) {
    reset_source();
    set_state(PlaybackState::error);
    co_return;
  }

  // 音源真正开始播放后才替换记录，打开失败时保留上一首。
  store::setting_store->last_song_mid.set(current_song()->mid);
  try {
    store::remember(store::user_profile_store->account, current_song()->mid);
  } catch (const std::exception &error) {
    yuri::warn("保存最近播放失败: {}", error.what());
  }
  set_state(PlaybackState::playing);
}

void Bass24Player::play() {
  if (state() == PlaybackState::paused) {
    set_state(bass_.play(false) ? PlaybackState::playing : PlaybackState::error);
  } else if (state() == PlaybackState::stopped || state() == PlaybackState::error) {
    if (const auto song = current_song()) {
      if (source_) {
        play_song(*song, *source_, source_quality_);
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
  ++play_request_;
  bass_.close();
  sample_rate_ = 0;
  set_state(PlaybackState::stopped);
}

bool Bass24Player::seek(const double seconds) {
  if (!bass_.set_position_sec(seconds)) return false;
  seeked.emit();
  return true;
}

std::array<float, 1024> Bass24Player::spectrum() const {
  return bass_.spectrum();
}

void Bass24Player::set_volume(const float volume) {
  if (!(volume >= 0.0f && volume <= 1.0f)) return;
  if (volume != volume_ && (!bass_.is_open() || bass_.set_volume(volume))) {
    volume_ = volume;
    volume_changed.emit(volume_);
    store::setting_store->volume.set(volume);
  }
}

AudioQuality Bass24Player::quality() const {
  constexpr float kHighBitrate = 256.f; // 高品质有损音源的最低平均码率（kbps）
  if (!bass_.is_open()) return AudioQuality::unknown;
  const auto info = bass_.stream_info();
  if (info.lossless) return AudioQuality::lossless;
  if (info.bitrate >= kHighBitrate) return AudioQuality::high;
  return info.bitrate > 0.f ? AudioQuality::standard : source_quality_;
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
