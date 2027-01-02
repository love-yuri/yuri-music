export module music.favorites;

import std;
import yuri.core;
import yuri.ui;
import qq_music_api;

using namespace yuri;
using ui::runtime::DetachedTask;
using qqmusic_api::playlist::FavoriteIndex;
using qqmusic_api::playlist::FavoriteChange;

namespace music {

/** 歌曲详情暂时不可用时，提交收藏操作前再按 MID 补查数字 ID。 */
qqmusic_api::Async<std::uint64_t>
write_favorite(std::string owner, std::string mid, FavoriteChange change) {
  if (!change.song_id) {
    const auto song = co_await qqmusic_api::song::get_song_info(mid);
    if (!song || song->id <= 0 || song->mid != mid) co_return 0;
    change.song_id = static_cast<std::uint64_t>(song->id);
  }
  const auto ok = co_await qqmusic_api::playlist::set_favorite(owner, change);
  co_return ok ? change.song_id : 0;
}

} // namespace music

export namespace music {

/** 默认使用账号接口。离线回归可注入内存实现，避免操作真实收藏。 */
struct FavoriteApi {
  std::function<qqmusic_api::Async<FavoriteIndex>()> read =
    qqmusic_api::playlist::get_favorite_index;
  std::function<qqmusic_api::Async<std::uint64_t>(std::string, std::string, FavoriteChange)> write =
    write_favorite;
};

/** 单账号的收藏索引。状态变更时只通知挂载中的可见爱心，不为每行发请求或复制歌单。 */
class FavoriteSongs final : public ui::runtime::AsyncLifetime {
public:
  explicit FavoriteSongs(FavoriteApi api = {}) : api_(std::move(api)) {
  }

  Signal<std::string_view> changed;         // 空 MID 表示替换整个索引
  Signal<std::string_view, bool> committed; // 服务器确认后才修改“我喜欢”列表

  void reset(std::string account) {
    ++revision_;
    owner_ = std::move(account);
    index_ = {};
    loading_ = false;
    pending_.clear();
    changed.emit({});
    if (!owner_.empty()) reload();
  }

  [[nodiscard]] bool liked(const std::string &mid) const {
    auto it = pending_.find(mid);
    return it == pending_.end() ? index_.songs.contains(mid) : it->second.target;
  }

  [[nodiscard]] bool pending(const std::string &mid) const {
    return pending_.contains(mid);
  }

  [[nodiscard]] bool ready() const {
    return index_.code == 0;
  }

  [[nodiscard]] std::uint64_t tid() const {
    return index_.tid;
  }

  /** 收藏页可能先于索引返回，立即点亮服务端已经确认的行。 */
  void observe(const std::string &mid, std::uint64_t id) {
    if (!owner_.empty() && !ready() && index_.songs.try_emplace(mid, id).second) changed.emit(mid);
  }

  void toggle(const std::string &mid, std::uint64_t id) {
    if (mid.empty() || owner_.empty() || pending(mid)) return;
    pending_.emplace(mid, Intent { id, !liked(mid) });
    changed.emit(mid);
    if (loading_) return;
    if (ready())
      submit(mid);
    else
      reload();
  }

  DetachedTask reload() {
    if (loading_ || owner_.empty() || (ready() && !pending_.empty())) co_return;
    const auto revision = revision_;
    loading_ = true;
    FavoriteIndex next;
    try {
      next = co_await api_.read();
    } catch (const std::exception &) {
      next.code = -1;
    }
    co_await ui::runtime::ui_thread();
    if (revision != revision_) co_return;
    loading_ = false;
    if (next.code != 0 || !next.tid || next.dir_id <= 0) {
      if (!pending_.empty()) notify_failure();
      pending_.clear();
      index_.code = -1;
      changed.emit({});
      co_return;
    }
    index_ = std::move(next);
    // 在索引读取完成前点击的项只提交一次，以服务端提供的当前状态确定增删方向。
    std::vector<std::string> waiting;
    for (auto &[mid, intent] : pending_) {
      intent.target = !index_.songs.contains(mid);
      waiting.push_back(mid);
    }
    changed.emit({});
    for (auto &mid : waiting) submit(std::move(mid));
  }

private:
  struct Intent {
    std::uint64_t id;
    bool target;
  };

  FavoriteApi api_;
  FavoriteIndex index_;
  std::string owner_;
  std::uint64_t revision_ = 0;
  bool loading_ = false;
  std::unordered_map<std::string, Intent> pending_;

  static void notify_failure() {
    ui::components::NotificationService::service().notify(
      "未能同步“我喜欢”，请稍后重试", ui::components::NotificationType::Warning
    );
  }

  DetachedTask submit(std::string mid) {
    const auto revision = revision_;
    const auto intent = pending_.at(mid);
    const auto found = index_.songs.find(mid);
    const auto id = found == index_.songs.end() ? intent.id : found->second;
    std::uint64_t saved = 0;
    try {
      saved = co_await api_.write(owner_, mid, { index_.dir_id, index_.tid, id, intent.target });
    } catch (const std::exception &) {
      saved = 0;
    }
    co_await ui::runtime::ui_thread();
    if (revision != revision_) co_return;
    pending_.erase(mid);
    if (!saved) {
      changed.emit(mid);
      notify_failure();
      co_return;
    }
    if (intent.target)
      index_.songs.insert_or_assign(mid, saved);
    else
      index_.songs.erase(mid);
    changed.emit(mid);
    committed.emit(mid, intent.target);
  }
};

} // namespace music
