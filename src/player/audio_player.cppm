//
// Created by love-yuri on 2026/11/24.
//

export module player:audio_player;

import models;
import qq_music_api;
import std;
import yuri.core;
import yuri.ui.runtime;
import yuri.ui.components;
import :song_cache;

namespace player {

using namespace yuri;

using namespace qqmusic_api::song;

export using AudioSource = std::variant<std::filesystem::path, std::string>; // 本地路径或网络 URL

/** 当前播放流的音质档位。 */
export enum class AudioQuality {
  unknown,  // 尚未打开或无法判定
  standard, // 标准音质
  high,     // 高码率有损音质
  lossless, // 无损音质
};

/**
 * 播放状态
 */
export enum class PlaybackState {
  stopped, // 已停止
  loading, // 正在打开播放流
  playing, // 正在播放
  paused,  // 已暂停
  error,   // 播放失败
};

/** 音频播放接口。播放控制和信号处理在 UI 线程执行。 */
export class AudioPlayer : public ui::runtime::AsyncLifetime {
public:
  Signal<PlaybackState> state_changed;                  // 播放状态变化事件
  Signal<std::shared_ptr<const SongInfo>> song_changed; // 当前正在播放的歌曲发生变化
  Signal<float> volume_changed;                         // 音量变化事件
  Signal<> finished;                                    // 自然播放完成事件

  /** 析构播放器，支持通过接口指针释放派生对象。 */
  virtual ~AudioPlayer() = default;

  /**
   * 播放并替换当前歌曲，自动选择播放源。
   * 优先使用本地缓存（file），否则使用网络 URL 并缓存。
   * @param song_info 歌曲信息
   */
  ui::runtime::DetachedTask play_song_auto(SongInfo song_info);

  /**
   * 播放并替换当前歌曲。
   * @param song_info 歌曲信息
   * @param source 已解析的本地路径或网络音频 URL
   * @param source_quality 音源解析结果，仅在播放流缺少码率时使用
   */
  virtual void play_song(
    const SongInfo &song_info,
    AudioSource source,
    AudioQuality source_quality = AudioQuality::unknown
  ) = 0;

  /** 开始播放，或从暂停位置继续播放。 */
  virtual void play() = 0;

  /** 暂停播放并保留当前位置。 */
  virtual void pause() = 0;

  /** 停止播放并释放当前音源。 */
  virtual void stop() = 0;

  /** 暂停当前播放，或开始及恢复播放。 */
  void toggle();

  /**
   * 跳转到指定的播放位置。
   * @param seconds 目标位置距音频起点的秒数。
   * @return 是否成功跳转
   */
  virtual bool seek(double seconds) = 0;

  /**
   * 设置播放音量。
   * @param volume 目标音量，范围为 0 到 1。
   */
  virtual void set_volume(float volume) = 0;

  /**
   * 查询当前播放位置。
   * @return 当前播放位置距音频起点的秒数。
   */
  virtual double position() const = 0;

  /**
   * 查询当前音频的总时长。
   * @return 当前音频的总时长，单位为秒。
   */
  virtual double duration() const = 0;

  /**
   * 查询当前播放状态。
   * @return 当前播放状态
   */
  [[nodiscard]] PlaybackState state() const;

  /** 查询当前选中的歌曲，包括已停止的歌曲。 */
  [[nodiscard]] std::shared_ptr<const SongInfo> current_song() const;

protected:
  /**
   * 更新并发送播放状态。
   * @param state 新的播放状态
   */
  void set_state(PlaybackState state);

  /**
   * 更新并发送当前歌曲信息。
   * @param song_info 新的歌曲信息
   */
  void set_current_song(const std::shared_ptr<const SongInfo> &song_info);

private:
  std::uint64_t play_request_ = 0;                            // 仅最新选曲请求可以开始播放
  std::atomic<PlaybackState> state_ = PlaybackState::stopped; // 当前播放状态
  std::shared_ptr<const SongInfo> current_song_;              // 当前歌曲信息
};

/**
 * 按播放优先级列出歌曲可用的音源格式。
 * @param info 歌曲信息
 * @return 候选音源格式
 */
std::vector<SongFileFormat> preferred_formats(const SongInfo &info) {
  std::vector<SongFileFormat> formats;
  formats.reserve(5);

  if (info.has_flac) {
    formats.push_back(flac_format);
  }
  if (info.has_mp3_320) {
    formats.push_back(mp3_320_format);
  }
  if (info.has_mp3_128) {
    formats.push_back(mp3_128_format);
  }

  formats.push_back(m4a_format);
  if (info.has_ape) {
    formats.push_back(ape_format);
  }

  return formats;
}

/**
 * 获取实际解析成功的网络音源档位。
 * @param format 下载地址对应的文件格式
 * @return 音源档位
 */
AudioQuality format_quality(const SongFileFormat &format) {
  if (format.s == flac_format.s || format.s == ape_format.s) return AudioQuality::lossless;
  if (format.s == mp3_320_format.s) return AudioQuality::high;
  if (format.s == mp3_128_format.s || format.s == m4a_format.s) return AudioQuality::standard;
  return AudioQuality::unknown;
}

ui::runtime::DetachedTask AudioPlayer::play_song_auto(SongInfo song_info) {
  const auto request = ++play_request_;
  // 本地文件和 SQLite 查询在工作线程执行。
  co_await ui::runtime::background();
  const auto formats = preferred_formats(song_info);
  for (const auto &format : formats) {
    if (auto path = song_cache->find(song_info.mid, format); !path.empty()) {
      co_await ui::runtime::ui_thread();
      if (request == play_request_) play_song(song_info, std::move(path));
      co_return;
    }
  }

  for (const auto &format : formats) {
    auto url = co_await get_song_download_url(song_info.mid, format);
    if (url.empty()) continue;
    co_await ui::runtime::ui_thread();
    if (request != play_request_) co_return;
    play_song(song_info, url, format_quality(format));
    song_cache->store(song_info.mid, format, std::move(url));
    co_return;
  }

  co_await ui::runtime::ui_thread();
  if (request != play_request_) co_return;
  ui::components::NotificationService::service().notify(
    std::format("未找到可用音源：{}", song_info.title), ui::components::NotificationType::Warning
  );
}

void AudioPlayer::toggle() {
  if (state() == PlaybackState::playing || state() == PlaybackState::loading) {
    pause();
  } else {
    play();
  }
}

PlaybackState AudioPlayer::state() const {
  return state_.load();
}

std::shared_ptr<const SongInfo> AudioPlayer::current_song() const {
  return current_song_;
}

void AudioPlayer::set_state(const PlaybackState state) {
  if (state_.exchange(state) == state) {
    return;
  }
  state_changed.emit(state);
}

void AudioPlayer::set_current_song(const std::shared_ptr<const SongInfo> &song_info) {
  if (!current_song_ || *current_song_ != *song_info) {
    current_song_ = song_info;
    song_changed.emit(song_info);
  }
}

} // namespace player
