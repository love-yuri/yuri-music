export module player:playlist;

import std;
import models;
import store;
import qq_music_api;
import yuri.core;
import yuri.ui.runtime;
import :audio_player;
import :bass24_player;

import :source;

using namespace yuri;

namespace player {

/** 管理歌单的播放顺序、插播队列和当前会话的播放历史。 */
export class PlaylistPlayer {
public:
  /**
   * 创建歌单播放器，并订阅自然播放完成事件。
   * @param audio 负责实际播放的音频播放器
   */
  explicit PlaylistPlayer(AudioPlayer &audio);

  /** 播放器的信号订阅与实例绑定，禁止复制。 */
  PlaylistPlayer(const PlaylistPlayer &) = delete;

  /** 播放器的信号订阅与实例绑定，禁止复制赋值。 */
  PlaylistPlayer &operator=(const PlaylistPlayer &) = delete;

  /**
   * 设置当前歌单。换歌单时重置播放路径。
   * @param source 待播放的歌单
   */
  void set_source(const std::shared_ptr<PlaylistSource> &source);

  /**
   * 播放当前歌单中的一首歌。
   * @param mid 歌曲 mid
   */
  void play(std::string_view mid);

  /** 从预览的歌曲开始切换，必要时等待下一批推荐。 */
  void step_from(std::size_t index, bool backwards);

  /** 沿播放历史回退，顺序模式下可从歌单位置选择上一首。 */
  void previous();

  /** 优先播放排队歌曲或历史中的后续歌曲，再按当前模式选曲。 */
  void next();

  /**
   * 将歌曲追加到一次性插播队列。
   * @param song 待播放的歌曲
   */
  void enqueue_next(const SongInfo &song);

  /**
   * 设置下一首的选择模式。
   * @param random 是否启用随机播放
   */
  void set_random(bool random);

  /** 当前播放源，切换浏览页不修改它。 */
  [[nodiscard]] const std::shared_ptr<PlaylistSource> &source() const {
    return source_;
  }

  Signal<bool> order_changed; // 同步详情和迷你播放栏

  /** 返回当前歌单的播放方式。 */
  [[nodiscard]] bool random() const noexcept {
    return random_;
  }

  /** 按播放顺序返回当前会话的歌曲 MID。 */
  [[nodiscard]] std::vector<std::string> history() const;

private:
  struct Entry {
    std::optional<std::size_t> index;       // 歌单位置，插播时沿用原位置
    std::unique_ptr<const SongInfo> queued; // 插播可以来自其他歌单，接管队列中的曲目
  };

  /**
   * 直接复用歌单中的曲目。歌单只向尾部追加，换源时清空路径。
   * @param entry 播放路径中的一项
   * @return 当前歌单或插播队列中的歌曲
   */
  [[nodiscard]] const SongInfo &track(const Entry &entry) const;

  /**
   * 从当前歌单选择一首歌。
   * @param index 歌曲在歌单中的位置
   * @param prepend 是否向前扩展播放历史
   */
  void play_at(std::size_t index, bool prepend = false);

  /**
   * 在当前播放路径中追加歌曲并开始播放。
   * @param entry 本次选中的歌曲和对应的歌单位置
   */
  void play_entry(Entry entry);
  /**
   * 切换模式时相同的歌曲不会重复发出 song_changed，队列仍要同步预览位置。
   * @param entry 要开始播放的曲目
   */
  void start(const Entry &entry);

  static constexpr std::size_t kMaxHistory = 100;          // 播放历史最多保留的歌曲数
  AudioPlayer &audio_;                                     // 实际播放音频的播放器
  std::shared_ptr<PlaylistSource> source_;                 // 当前播放的歌单
  std::deque<Entry> history_;                              // 当前播放路径
  std::size_t history_pos_ = 0;                            // 当前歌曲在播放路径中的位置
  std::deque<std::unique_ptr<const SongInfo>> next_songs_; // 一次性插播队列
  std::mt19937 random_engine_ { std::random_device {}() }; // 随机播放引擎
  bool random_ = false;                                    // 是否启用随机播放
  Connection pending_song_;                                // 仅保留最近一次选曲的回调
  Scope scope_;                                            // 事件连接作用域，最后析构
};

PlaylistPlayer::PlaylistPlayer(AudioPlayer &audio) :
  audio_(audio), random_(store::setting_store->random.get()) {
  scope_.store(audio_.finished.connect([this] {
    next();
  }));
}

void PlaylistPlayer::set_source(const std::shared_ptr<PlaylistSource> &source) {
  // 恢复上次播放的歌曲时还没有歌单，仍然可能有插播项。
  if (!source) next_songs_.clear();
  if (!source || source_ != source) {
    pending_song_.disconnect();
    if (audio_.state() == PlaybackState::fetching) audio_.stop();
    source_ = source;
    history_.clear();
    history_pos_ = 0;
  }
}

void PlaylistPlayer::play(const std::string_view mid) {
  if (const auto index = source_ ? source_->find_song(mid) : std::nullopt) {
    if (source_->ignored(source_->songs()[*index].mid)) return;
    play_at(*index);
  }
}

void PlaylistPlayer::step_from(std::size_t index, bool backwards) {
  if (!source_ || !source_->size()) return;
  const auto start = backwards ? (index ? index - 1 : source_->size() - 1) : index + 1;
  const bool wait = !backwards && source_->more();
  if (auto target = source_->available(start, backwards, !wait)) {
    play_at(*target);
  } else if (wait) {
    play_at(source_->size());
  } else if (!backwards) {
    audio_.stop();
  }
}

void PlaylistPlayer::previous() {
  if (history_.empty()) {
    return;
  }

  for (auto pos = history_pos_; pos > 0;) {
    const auto &entry = history_[--pos];
    if (source_ && !entry.queued && source_->ignored(track(entry).mid)) continue;
    pending_song_.disconnect();
    history_pos_ = pos;
    start(entry);
    return;
  }

  const auto index = history_.front().index;
  if (!index || !source_ || (random_ && !source_->discovery())) {
    return;
  }

  // 历史已回到起点时，沿歌单向前扩展播放路径。
  if (const auto before = source_->available(*index ? *index - 1 : source_->size() - 1, true)) {
    history_pos_ = 0;
    play_at(*before, true);
  }
}

void PlaylistPlayer::next() {
  pending_song_.disconnect();
  const auto *current = history_.empty() ? nullptr : &history_[history_pos_];
  const auto index = current ? current->index : std::nullopt;
  if (!next_songs_.empty()) {
    auto song = std::move(next_songs_.front());
    next_songs_.pop_front();
    play_entry({ index, std::move(song) });
    return;
  }

  for (auto pos = history_pos_ + 1; pos < history_.size(); ++pos) {
    const auto &entry = history_[pos];
    if (source_ && !entry.queued && source_->ignored(track(entry).mid)) continue;
    history_pos_ = pos;
    start(entry);
    return;
  }

  const auto count = source_ ? source_->size() : 0;
  if (count == 0) {
    return;
  }

  if (!random_ || source_->discovery()) {
    if (index)
      step_from(*index, false);
    else if (const auto first = source_->available(0))
      play_at(*first);
    return;
  }

  // 单独获取的歌曲也有完整歌单下标，只有插播歌曲需要按 mid 查找。
  const auto excluded =
    current && current->queued ? source_->find_song(current->queued->mid) : index;
  const bool skip_current = count > 1 && excluded && *excluded < count;
  const auto last = count - (skip_current ? 2 : 1);
  auto next_index = std::uniform_int_distribution<std::size_t>(0, last)(random_engine_);
  if (skip_current && next_index >= *excluded) {
    ++next_index;
  }
  play_at(next_index);
}

void PlaylistPlayer::enqueue_next(const SongInfo &song) {
  next_songs_.push_back(std::make_unique<const SongInfo>(song));
}

void PlaylistPlayer::set_random(const bool random) {
  random_ = random;
  store::setting_store->random.set(random);
  order_changed.emit(random);
}

const SongInfo &PlaylistPlayer::track(const Entry &entry) const {
  return entry.queued ? *entry.queued : source_->songs()[*entry.index];
}

std::vector<std::string> PlaylistPlayer::history() const {
  std::vector<std::string> mids;
  mids.reserve(history_.size());
  for (const auto &entry : history_) mids.push_back(track(entry).mid);
  return mids;
}

void PlaylistPlayer::play_at(const std::size_t index, const bool prepend) {
  const bool pending = index >= source_->size();
  if (pending) audio_.wait_for_song();
  pending_song_ =
    source_->request_song(index, [this, index, prepend, pending](const SongInfo *song) {
      if (pending && audio_.state() != PlaybackState::fetching) return;
      if (!song) {
        audio_.stop();
        return;
      }
      if (!prepend) {
        play_entry({ index });
        return;
      }
      history_.push_front({ index });
      if (history_.size() > kMaxHistory) {
        history_.pop_back();
      }
      start(history_.front());
    });
}

void PlaylistPlayer::start(const Entry &entry) {
  if (
    source_ && source_->discovery() && !entry.queued && entry.index
    && source_->selection() != *entry.index
  ) {
    source_->remember(*entry.index);
    source_->changed.emit();
  }
  audio_.play_song_auto(track(entry));
}

void PlaylistPlayer::play_entry(Entry entry) {
  if (!history_.empty()) {
    history_.resize(history_pos_ + 1);
  }
  history_.push_back(std::move(entry));
  if (history_.size() > kMaxHistory) {
    history_.pop_front();
  }
  history_pos_ = history_.size() - 1;
  start(history_.back());
  if (source_ && source_->discovery() && history_.back().index.value_or(0) + 3 >= source_->size()) {
    source_->load_more();
  }
}

/** 返回应用内共享的歌单播放器。 */
export PlaylistPlayer &playlist_player() {
  static PlaylistPlayer instance(bass24_player());
  return instance;
}

} // namespace player
