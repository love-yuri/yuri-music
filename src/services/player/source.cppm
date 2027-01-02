export module player:source;

import std;
import yuri.core;
import yuri.ui.runtime;
import qq_music_api;
import models;
import store;

using namespace yuri;

namespace player {

export enum class Feed { Recent, Favorites, Daily, Radar, Radio, Album };

/** 按 MID 读取详情，离线测试可以替换网络接口。 */
export using SongLookup =
  std::function<qqmusic_api::Async<std::optional<SonglistType>>(std::string)>;

/** 播放、分页、滚动到底和电台预取共享一个源。换页不会打断正在播放的队列。 */
export class PlaylistSource final : public ui::runtime::AsyncLifetime {
public:
  using SongReady = Signal<const SongInfo *>;
  static constexpr std::size_t kPreviewSize = 5; // 首页最近播放的条数

  Signal<> changed; // 请求状态变化或追加曲目

  /** 创建分页源，专辑使用 album_mid。 */
  explicit PlaylistSource(Feed kind, std::string album_mid = {}, std::uint64_t tid = 0);
  /**
   * 创建最近播放列表，播放置顶时复用当前界面已经解析的曲目。
   * @param lookup 单曲详情接口
   * @param known 当前曲目和之前显示的列表
   */
  explicit PlaylistSource(SongLookup lookup, std::vector<SongInfo> known = {});
  /** 产生删歌后的浏览快照，保留正在播放的原始队列。 */
  [[nodiscard]] std::shared_ptr<PlaylistSource> excluding(std::string_view mid) const;
  /** 创建已加载的本地队列。 */
  explicit PlaylistSource(std::vector<SongInfo> songs, Feed kind = Feed::Recent);

  [[nodiscard]] const std::vector<SongInfo> &songs() const {
    return songs_;
  }

  [[nodiscard]] std::size_t size() const {
    return songs_.size();
  }

  [[nodiscard]] bool more() const {
    return more_;
  }

  [[nodiscard]] bool busy() const {
    return busy_;
  }

  [[nodiscard]] bool discovery() const {
    return kind_ == Feed::Radio || kind_ == Feed::Radar;
  }

  // 两个模式独立记住预览位置，同账号所有推荐源共享已确认的反馈。
  using Exclusions = std::unordered_set<std::string>;

  void filter(std::shared_ptr<const Exclusions> ignored) {
    ignored_ = std::move(ignored);
  }

  [[nodiscard]] bool ignored(const std::string &mid) const {
    return ignored_ && ignored_->contains(mid);
  }

  void remember(std::size_t index) {
    selection_ = index;
  }

  [[nodiscard]] std::size_t selection() const {
    return selection_;
  }

  /** 查找从 start 开始的可用歌曲。保留下标，避免反馈改变现有队列和插播位置。 */
  [[nodiscard]] std::optional<std::size_t>
  available(std::size_t start, bool backwards = false, bool wrap = true) const {
    const auto count = size();
    if (!count || (!wrap && start >= count)) return {};
    auto index = start % count;
    for (std::size_t i = 0; i < count; ++i) {
      if (!ignored(songs_[index].mid)) return index;
      if (!wrap && (backwards ? !index : index + 1 == count)) return {};
      index = backwards ? (index ? index - 1 : count - 1) : (index + 1) % count;
    }
    return {};
  }

  [[nodiscard]] std::string_view error() const {
    return error_;
  }

  [[nodiscard]] std::optional<std::size_t> find_song(std::string_view mid) const;

  /** 重复触底和切歌合并为一次请求。 */
  ui::runtime::DetachedTask load_more();
  /** 已缓存的曲目同步返回，队尾等待正在加载的分页。 */
  Connection request_song(std::size_t index, SongReady::SlotType ready);

private:
  /** 仅历史源需要本地 MID 顺序和正在解析的一页。 */
  struct Recent {
    static constexpr std::size_t kPageSize = 10; // 后续每页并发读取的详情数
    SongLookup lookup;                           // 歌曲详情接口
    std::vector<store::RecentTrack> order;       // 本次浏览的播放顺序
    std::vector<SongInfo> page;                  // 按请求位置收集结果
    std::size_t pending = 0;                     // 当前页未完成的请求数
    std::string owner;                           // 读取历史时的账号
  };

  /** 先解析首页的五首，列表触底后再继续加载。 */
  void load_recent_page();

  /**
   * 异步补齐一首歌曲，全部返回后按原顺序发布。
   * @param index 当前页内的下标
   * @param mid 歌曲标识
   */
  ui::runtime::DetachedTask resolve_recent(std::size_t index, std::string mid);

  /**
   * 发布一页歌曲并通知等待播放的队列。
   * @param batch 已按目标顺序排好的歌曲
   * @param more 是否仍有未加载的歌曲
   * @param code 请求结果码
   */
  void finish_page(std::vector<SongInfo> batch, bool more, int code);

  std::unique_ptr<Recent> recent_; // 只有最近播放需要按 MID 解析
  Feed kind_ = Feed::Recent;       // 内容类型
  std::string album_;              // 专辑 MID
  std::uint64_t tid_ = 0;          // 我喜欢歌单
  int cursor_ = 0;                 // 页码或偏移量
  bool more_ = true;               // 有下一页
  bool busy_ = false;              // 正在请求
  std::string error_;              // 可重试的错误
  std::size_t selection_ = 0;
  std::shared_ptr<const Exclusions> ignored_;
  std::vector<SongInfo> songs_;                          // 顺序队列
  std::unordered_map<std::string, std::size_t> indices_; // 去重与选曲
  SongReady ready_;                                      // 播放到队尾时的等待者
};

PlaylistSource::PlaylistSource(const Feed kind, std::string album_mid, const std::uint64_t tid) :
  kind_(kind), album_(std::move(album_mid)), tid_(tid), cursor_(kind == Feed::Radar ? 1 : 0) {
  if (kind == Feed::Recent) {
    recent_ = std::make_unique<Recent>();
    recent_->owner = store::user_profile_store->account;
  }
}

PlaylistSource::PlaylistSource(SongLookup lookup, std::vector<SongInfo> known) :
  PlaylistSource(Feed::Recent) {
  recent_->lookup = std::move(lookup);
  recent_->page = std::move(known);
}

PlaylistSource::PlaylistSource(std::vector<SongInfo> songs, const Feed kind) :
  kind_(kind), more_(false), songs_(std::move(songs)) {
  for (std::size_t i = 0; i < size(); ++i) indices_.emplace(songs_[i].mid, i);
}

std::shared_ptr<PlaylistSource> PlaylistSource::excluding(const std::string_view mid) const {
  const auto removed = find_song(mid);
  if (kind_ != Feed::Favorites || !removed) return {};
  auto next = std::make_shared<PlaylistSource>(kind_, album_, tid_);
  next->songs_.reserve(size() - 1);
  next->indices_.reserve(size() - 1);
  for (const auto &track : songs_) {
    if (track.mid == mid) continue;
    next->indices_.emplace(track.mid, next->size());
    next->songs_.push_back(track);
  }
  next->cursor_ = std::max(0, cursor_ - 1);
  next->more_ = more_;
  return next;
}

std::optional<std::size_t> PlaylistSource::find_song(const std::string_view mid) const {
  const auto it = indices_.find(std::string(mid));
  return it == indices_.end() ? std::nullopt : std::optional(it->second);
}

Connection PlaylistSource::request_song(const std::size_t index, SongReady::SlotType ready) {
  if (index != size() || !more_) {
    ready(index < size() ? &songs_[index] : nullptr);
    return {};
  }
  // 一次选曲只消费下一页的首项，之后的预取不会再次触发同一回调。
  auto connection = ready_.connect([reply = std::move(ready)](const SongInfo *song) mutable {
    if (auto once = std::exchange(reply, {})) once(song);
  });
  load_more();
  return connection;
}

void PlaylistSource::load_recent_page() {
  auto &recent = *recent_;
  if (recent.owner != store::user_profile_store->account) {
    finish_page({}, false, 1000);
    return;
  }
  const auto start = size();
  // 播放置顶后，按数据库实际顺序核对复用的前缀。手动刷新不复用旧数据。
  std::size_t known = 0;
  while (known < recent.page.size() && start + known < recent.order.size()
         && recent.page[known].mid == recent.order[start + known].mid) {
    ++known;
  }
  const auto page_size = start ? Recent::kPageSize : kPreviewSize;
  const auto count = std::min(recent.order.size() - start, std::max(known, page_size));
  recent.page.resize(count);
  recent.pending = count - known;
  if (!recent.pending) {
    finish_page(std::exchange(recent.page, {}), start + count < recent.order.size(), 0);
    return;
  }
  for (auto i = known; i < count; ++i) {
    resolve_recent(i, recent.order[start + i].mid);
  }
}

ui::runtime::DetachedTask PlaylistSource::resolve_recent(const std::size_t index, std::string mid) {
  std::optional<SonglistType> track;
  try {
    auto request = recent_->lookup ? recent_->lookup(mid) : qqmusic_api::song::get_song_info(mid);
    track = co_await request;
  } catch (const std::exception &) {
    // 离线或下架时仍保留原位置，重新刷新列表可以重试。
  }
  co_await ui::runtime::ui_thread();
  auto &recent = *recent_;
  recent.page[index] = track && track->mid == mid ?
                         SongInfo::from_api(*track) :
                         SongInfo { .title = mid, .artist = "暂时无法获取歌曲信息", .mid = mid };
  if (--recent.pending) co_return;
  const bool more = size() + recent.page.size() < recent.order.size();
  const int code = recent.owner == store::user_profile_store->account ? 0 : 1000;
  finish_page(std::exchange(recent.page, {}), more, code);
}

ui::runtime::DetachedTask PlaylistSource::load_more() {
  if (!more_ || busy_) co_return;
  busy_ = true;
  error_.clear();
  changed.emit();
  const auto kind = kind_;
  const auto old_size = size();
  const auto owner = store::user_profile_store->account;
  const auto album = album_;
  auto cursor = cursor_;
  auto tid = tid_;
  std::vector<SongInfo> batch;
  bool more = false;
  int code = -1;
  try {
    using namespace qqmusic_api;
    if (kind == Feed::Recent) {
      if (recent_->order.empty()) {
        co_await ui::runtime::background();
        auto order = store::recent(owner);
        co_await ui::runtime::ui_thread();
        recent_->order = std::move(order);
      }
      load_recent_page();
      co_return;
    } else if (owner.empty()) {
      code = 1000;
    } else {
      std::vector<SonglistType> songs;
      switch (kind) {
        case Feed::Radar:
        case Feed::Album: {
          auto request =
            kind == Feed::Radar ? discovery::radar(cursor) : discovery::album_tracks(album, cursor);
          auto result = co_await request;
          code = result.code;
          cursor = result.next;
          more = result.more;
          songs = std::move(result.items);
          break;
        }
        case Feed::Daily: {
          auto result = co_await radio::get_daily_recommend();
          code = result.code;
          songs = std::move(result.songs);
          break;
        }
        case Feed::Radio: {
          auto result = co_await radio::get_guess_you_like(old_size == 0);
          code = result.code ? result.code : result.req_1.code;
          songs = std::move(result.req_1.data.tracks);
          more = !songs.empty();
          break;
        }
        case Feed::Favorites: {
          if (!tid) {
            const auto lists = co_await playlist::get_user_playlists(50);
            if (const auto *list = lists.favorites())
              tid = list->tid;
            else
              code = lists.code ? lists.code : -1;
          }
          if (!tid) break;
          auto result = co_await playlist::get_user_playlists_detail(tid, cursor, 50);
          code = result.code ? result.code : result.req_1.code;
          songs = std::move(result.req_1.data.songlist);
          cursor += static_cast<int>(songs.size());
          more = !songs.empty() && cursor < result.req_1.data.dirinfo.songnum;
          break;
        }
        default: break;
      }
      batch.reserve(songs.size());
      for (const auto &entry : songs) {
        if (entry.mid.empty()) continue;
        batch.push_back(SongInfo::from_api(entry));
      }
    }
  } catch (const std::exception &) {
    code = -1;
  }

  co_await ui::runtime::ui_thread();
  if (owner != store::user_profile_store->account) code = 1000;
  if (code == 0) {
    tid_ = tid;
    cursor_ = cursor;
  }
  finish_page(std::move(batch), more, code);
}

void PlaylistSource::finish_page(std::vector<SongInfo> batch, const bool more, const int code) {
  const auto old_size = size();
  busy_ = false;
  if (code != 0) {
    error_ = code == 1000 ? "请重新登录 QQ 音乐" : "暂时无法获取歌曲，请重试";
  } else {
    for (auto &song : batch) {
      if (ignored(song.mid)) continue;
      if (indices_.try_emplace(song.mid, size()).second) songs_.push_back(std::move(song));
    }
    more_ = more;
    if (size() == old_size && more) {
      // 上游偶尔重复一批电台曲目。停止自动翻页，保留手动重试入口。
      error_ = "这一批没有新歌，再试一次";
    }
  }
  changed.emit();
  ready_.emit(size() > old_size ? &songs_[old_size] : nullptr);
}

} // namespace player
