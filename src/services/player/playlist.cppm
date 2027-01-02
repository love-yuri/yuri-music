export module player:playlist;

import std;
import models;
import store;
import qq_music_api;
import yuri.core;
import yuri.ui.runtime;
import :audio_player;
import :bass24_player;

using namespace yuri;

constexpr int kPageSize = 30; // 每次加载的歌曲数量

namespace player {

/** 由 API 分页加载 QQ 音乐歌单，歌曲列表只在 UI 线程读写。 */
export class PlaylistSource : public ui::runtime::AsyncLifetime {
public:
  using SongReady = Signal<const SongInfo *>;
  using PageReady = Signal<std::span<const SongInfo>>;

  PageReady songs_loaded; // 追加了新一页歌曲的事件

  /**
   * 创建歌单。
   * @param info 歌单信息
   */
  explicit PlaylistSource(PlayListInfo info);

  /** 返回歌单信息。 */
  [[nodiscard]] const PlayListInfo &info() const;

  /** 返回已加载的歌曲数量。 */
  [[nodiscard]] std::size_t size() const;

  /** 返回整个歌单的歌曲数量。 */
  [[nodiscard]] std::size_t total() const;

  /**
   * 返回指定位置的歌曲。
   * @param index 已加载歌曲的下标
   */
  [[nodiscard]] SongInfo song(std::size_t index) const;

  /**
   * 查找已加载歌曲在歌单中的位置。
   * @param mid 歌曲 mid
   */
  [[nodiscard]] std::optional<std::size_t> find_song(std::string_view mid) const;

  /** 请求下一页，完成后在 UI 线程通知订阅者。 */
  void load_more();

  /**
   * 按歌单下标取歌，断开返回的连接可取消回调。
   * @param index 歌曲在完整歌单中的下标
   * @param ready 在 UI 线程交回歌曲，获取失败时传入空指针
   */
  [[nodiscard]] Connection request_song(std::size_t index, SongReady::SlotType ready);

  /** 预留加载完整歌单的入口。 */
  void load_all();

private:
  /**
   * 加载连续的下一页或单独指定的一首歌。
   * @param begin 请求起点
   * @param single 单曲请求的完成信号，留空时加载下一页
   */
  ui::runtime::DetachedTask fetch(std::size_t begin, std::unique_ptr<SongReady> single = {});

  PlayListInfo info_;                       // 歌单信息，包含歌曲总数
  std::vector<SongInfo> songs_;             // 从下标 0 开始连续加载的歌曲
  std::unique_ptr<PageReady> loading_page_; // 滚动和切歌共用的下一页请求
};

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

  /** 返回当前歌单的播放方式。 */
  [[nodiscard]] bool random() const noexcept {
    return random_;
  }

  /** 返回当前歌单内最近的播放路径，从最早保留的一首到最新一首。 */
  [[nodiscard]] std::vector<SongInfo> history() const;

private:
  struct Entry {
    SongInfo song;                    // 已选中的歌曲
    std::optional<std::size_t> index; // 歌单位置，插播时沿用原位置
    bool queued = false;              // 插播歌曲的下标不代表其自身位置
  };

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

  static constexpr std::size_t kMaxHistory = 100;          // 播放历史最多保留的歌曲数
  AudioPlayer &audio_;                                     // 实际播放音频的播放器
  std::shared_ptr<PlaylistSource> source_;                 // 当前播放的歌单
  std::deque<Entry> history_;                              // 当前播放路径
  std::size_t history_pos_ = 0;                            // 当前歌曲在播放路径中的位置
  std::deque<SongInfo> next_songs_;                        // 一次性插播队列
  std::mt19937 random_engine_ { std::random_device {}() }; // 随机播放引擎
  bool random_ = false;                                    // 是否启用随机播放
  Connection pending_song_;                                // 仅保留最近一次选曲的回调
  Scope scope_;                                            // 事件连接作用域，最后析构
};

PlaylistSource::PlaylistSource(PlayListInfo info) : info_(std::move(info)) {
}

const PlayListInfo &PlaylistSource::info() const {
  return info_;
}

std::size_t PlaylistSource::size() const {
  return songs_.size();
}

std::size_t PlaylistSource::total() const {
  if (std::cmp_less_equal(info_.song_count, size())) return size();
  return static_cast<std::size_t>(info_.song_count);
}

SongInfo PlaylistSource::song(const std::size_t index) const {
  return songs_[index];
}

std::optional<std::size_t> PlaylistSource::find_song(const std::string_view mid) const {
  const auto found = std::ranges::find(songs_, mid, &SongInfo::mid);
  if (found == songs_.end()) {
    return std::nullopt;
  }
  return std::optional(static_cast<std::size_t>(found - songs_.begin()));
}

void PlaylistSource::load_more() {
  if (loading_page_ || (!songs_.empty() && size() >= total())) return;

  loading_page_ = std::make_unique<PageReady>();
  fetch(size());
}

Connection PlaylistSource::request_song(const std::size_t index, SongReady::SlotType ready) {
  if (index < size()) {
    ready(&songs_[index]);
    return {};
  }
  if (index >= total()) {
    ready(nullptr);
    return {};
  }

  const auto offset = index - size();
  if (offset < kPageSize) {
    load_more();
    return loading_page_->connect([offset, ready = std::move(ready)](const auto page) mutable {
      ready(offset < page.size() ? &page[offset] : nullptr);
    });
  }

  auto single = std::make_unique<SongReady>();
  auto connection = single->connect(std::move(ready));
  fetch(index, std::move(single));
  return connection;
}

ui::runtime::DetachedTask
PlaylistSource::fetch(const std::size_t begin, std::unique_ptr<SongReady> single) {
  const auto tid = info_.tid;
  int song_count = 0;
  std::vector<SongInfo> page;
  try {
    const auto result = co_await qqmusic_api::playlist::get_user_playlists_detail(
      tid, static_cast<int>(begin), single ? 1 : kPageSize
    );
    song_count = result.req_1.data.dirinfo.songnum;
    for (const auto &music : result.req_1.data.songlist) {
      page.emplace_back(SongInfo::from_api(music));
    }
  } catch (const std::exception &error) {
    yuri::error("加载歌单 {} 失败: {}", tid, error.what());
    page.clear();
  }

  co_await ui::runtime::ui_thread();
  // 单曲请求只交给播放器，不能在连续列表中留下空洞。
  if (single) {
    single->emit(page.empty() ? nullptr : &page.front());
    co_return;
  }

  const auto ready = std::move(loading_page_);
  if (song_count > 0) info_.song_count = song_count;
  if (page.empty()) {
    ready->emit({});
    co_return;
  }
  songs_.append_range(std::move(page) | std::views::as_rvalue);
  const auto added = std::span(songs_).subspan(begin);
  ready->emit(added);
  songs_loaded.emit(added);
}

void PlaylistSource::load_all() {
}

PlaylistPlayer::PlaylistPlayer(AudioPlayer &audio) :
  audio_(audio), random_(store::setting_store->random.get()) {
  scope_.store(audio_.finished.connect([this] {
    next();
  }));
}

void PlaylistPlayer::set_source(const std::shared_ptr<PlaylistSource> &source) {
  if (source_ != source) {
    pending_song_.disconnect();
    if (audio_.state() == PlaybackState::fetching) audio_.stop();
    source_ = source;
    history_.clear();
    history_pos_ = 0;
  }
}

void PlaylistPlayer::play(const std::string_view mid) {
  if (const auto index = source_ ? source_->find_song(mid) : std::nullopt) {
    play_at(*index);
  }
}

void PlaylistPlayer::previous() {
  if (history_.empty()) {
    return;
  }

  if (history_pos_ > 0) {
    pending_song_.disconnect();
    audio_.play_song_auto(history_[--history_pos_].song);
    return;
  }

  const auto index = history_.front().index;
  if (random_ || !index) {
    return;
  }

  // 历史已回到起点时，沿歌单向前扩展播放路径。
  play_at(*index == 0 ? source_->total() - 1 : *index - 1, true);
}

void PlaylistPlayer::next() {
  pending_song_.disconnect();
  const auto *current = history_.empty() ? nullptr : &history_[history_pos_];
  const auto index = current ? current->index : std::nullopt;
  if (!next_songs_.empty()) {
    auto song = std::move(next_songs_.front());
    next_songs_.pop_front();
    play_entry({ std::move(song), index, true });
    return;
  }

  if (history_pos_ + 1 < history_.size()) {
    audio_.play_song_auto(history_[++history_pos_].song);
    return;
  }

  const auto count = source_ ? source_->total() : 0;
  if (count == 0) {
    return;
  }

  if (!random_) {
    play_at(index ? (*index + 1) % count : 0);
    return;
  }

  // 单独获取的歌曲也有完整歌单下标，只有插播歌曲需要按 mid 查找。
  const auto excluded = current && current->queued ? source_->find_song(current->song.mid) : index;
  const bool skip_current = count > 1 && excluded && *excluded < count;
  const auto last = count - (skip_current ? 2 : 1);
  auto next_index = std::uniform_int_distribution<std::size_t>(0, last)(random_engine_);
  if (skip_current && next_index >= *excluded) {
    ++next_index;
  }
  play_at(next_index);
}

void PlaylistPlayer::enqueue_next(const SongInfo &song) {
  next_songs_.push_back(song);
}

void PlaylistPlayer::set_random(const bool random) {
  random_ = random;
  store::setting_store->random.set(random);
}

std::vector<SongInfo> PlaylistPlayer::history() const {
  return history_ | std::views::transform(&Entry::song) | std::ranges::to<std::vector>();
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
        play_entry({ *song, index });
        return;
      }
      history_.push_front({ *song, index });
      if (history_.size() > kMaxHistory) {
        history_.pop_back();
      }
      audio_.play_song_auto(history_.front().song);
    });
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
  audio_.play_song_auto(history_.back().song);
}

/** 返回应用内共享的歌单播放器。 */
export PlaylistPlayer &playlist_player() {
  static PlaylistPlayer instance(bass24_player());
  return instance;
}

} // namespace player
