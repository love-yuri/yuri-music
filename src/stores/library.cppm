export module music.library;

import std;
import yuri.core;
import yuri.ui;
import yuri.graphics;
import yuri.platform;
import models;
import player;
import store;
import music.session;
export import music.favorites;
import qq_music_api;

using namespace yuri;
using namespace player;
using ui::Property;
using ui::runtime::DetachedTask;

export namespace music {

/** 列表的不可变快照。用于懒加载的 key 和可见行比较，不向 Vue 暴露请求与音源细节。 */
struct Track {
  std::string mid;
  std::string title;
  std::string artist;
  std::string album;
  std::string cover;
  std::string time;
  bool operator==(const Track &) const = default;
};

struct Album {
  std::string mid;
  std::string cover;
  std::string title;
  std::string artist;
  std::string count;
  bool operator==(const Album &) const = default;
};

using FeedbackApi =
  std::function<qqmusic_api::Async<bool>(std::string, std::string, std::uint64_t)>;

/** 主窗口作用域内的导航和播放状态，组件只通过属性和命令访问。 */
class Library final : public ui::runtime::AsyncLifetime {
public:
  /**
   * 绑定当前会话使用的接口。
   * @param api 收藏接口
   * @param feedback 推荐反馈接口
   * @param lookup 最近播放的歌曲详情接口
   */
  explicit Library(FavoriteApi api = {}, FeedbackApi feedback = {}, SongLookup lookup = {});
  ~Library();

  Property<std::string> route { "home" };
  Property<std::string> panel { "home" };
  Property<std::string> title, subtitle, notice, cover, artist, song, playing_mid;
  Property<std::string> radio_title, radio_artist, radio_album, radio_cover, radio_mid;
  Property<bool> feedback_pending, radio_current, muted, random_order, lyrics_supported;
  Property<std::string> quality, volume_percent, album_name;
  Property<bool> fetching;
  Property<std::string> elapsed { "0:00" }, duration { "0:00" };
  Property<std::string> greeting, calendar;
  Property<bool> busy, login_needed, playing, buffering, has_song, compact, narrow, short_window,
    detail, lyrics;
  Property<bool> dark { store::setting_store->dark.get() };
  Property<std::vector<Track>> tracks, highlights;
  Property<std::vector<Album>> albums;
  Property<graphics::ImagePtr> artwork;
  Login login;
  FavoriteSongs favorites;
  Signal<> toggle_detail, toggle_lyrics, close_lyrics, performance;
  Signal<float> lyric_size_requested;
  Property<bool> lyric_tools;

  /** 切换页面，保留独立的浏览和播放队列。 */
  void visit(std::string id, bool refresh = false);
  void open_album(std::string_view mid);
  void next_page();
  void refresh();
  void play(std::string_view mid, bool enqueue = false);
  void radio_step(int step);
  DetachedTask dislike();
  void toggle_favorite(const std::string &mid);
  void play_first();
  void synchronize();
  void update_radio();
  void sync_radio_current();
  void sync_time();
  void set_list(std::shared_ptr<PlaylistSource> source);
  /**
   * 刷新播放历史。
   * @param playing 刚开始播放的歌曲，手动刷新时为空
   */
  void load_recent(const SongInfo *playing = nullptr);

private:
  void on_login(bool value);
  void on_favorite_changed(std::string_view mid, bool liked);
  void on_track(const std::shared_ptr<const SongInfo> &value);
  void on_state(PlaybackState state);
  void on_volume(float value);
  void reset_albums();
  DetachedTask load_albums();
  std::map<std::string, std::shared_ptr<PlaylistSource>, std::less<>> sources_;
  std::shared_ptr<PlaylistSource> current_, recent_;
  std::string album_mid_, album_title_, album_artist_, back_ = "home";
  std::string day_key_;
  std::uint64_t album_revision_ = 0;
  int album_offset_ = 0;
  bool albums_more_ = true, albums_busy_ = false;
  bool signed_in_ = false;
  std::string album_error_;
  std::unordered_set<std::string> album_ids_; // 分页期间保留去重索引，最后一页到达后释放。
  FeedbackApi feedback_;
  SongLookup lookup_; // 根据播放历史中的 MID 获取歌曲详情
  std::shared_ptr<PlaylistSource::Exclusions> ignored_;
  std::unordered_set<std::string> feedback_in_flight_;
  Connection source_changed_, recent_changed_;
  Scope scope_;
};

/** 取窗口初始化时注册的单例，热路径由生成代码直接持有 Property 的表达式。 */
Library &library() {
  return *injector->get_required_service<Library>();
}

} // namespace music

namespace music {

std::string cover_id(const SongInfo &track) {
  return track.album_pmid.empty() ? track.album_mid : track.album_pmid;
}

Track make_track(const SongInfo &item) {
  return {
    item.mid, item.title, item.artist, item.album_name, cover_id(item), item.duration_text()
  };
}

/** 离线记录可能只有 MID，提交前确认补查结果属于同一首歌。 */
qqmusic_api::Async<bool> write_feedback(std::string account, std::string mid, std::uint64_t id) {
  if (!id) {
    const auto song = co_await qqmusic_api::song::get_song_info(mid);
    if (!song || song->mid != mid || song->id <= 0) co_return false;
    id = static_cast<std::uint64_t>(song->id);
  }
  co_return co_await qqmusic_api::discovery::dislike_song(std::move(account), id);
}

Library::Library(FavoriteApi api, FeedbackApi feedback, SongLookup lookup) :
  favorites(std::move(api)), feedback_(feedback ? std::move(feedback) : write_feedback),
  lookup_(std::move(lookup)) {
  scope_.store(favorites.committed.connect([this](std::string_view mid, bool liked) {
    on_favorite_changed(mid, liked);
  }));
  auto &audio = bass24_player();
  lyrics_supported = ui::supports_multiple_windows();
  on_volume(audio.volume());
  scope_.store(audio.volume_changed.connect([this](float value) {
    on_volume(value);
  }));
  random_order = playlist_player().random();
  scope_.store(playlist_player().order_changed.connect([this](bool random) {
    random_order = random;
  }));
  sync_time();
  scope_.store(audio.song_changed.connect([this](const auto &value) {
    on_track(value);
  }));
  scope_.store(audio.state_changed.connect([this](auto state) {
    on_state(state);
  }));
  scope_.store(store::user_profile_store->logged_in.bind([this](bool value) {
    on_login(value);
  }));
  on_track(audio.current_song());
  on_state(audio.state());
}

Library::~Library() {
  scope_.clear();
  playlist_player().set_source({});
}

void Library::sync_time() {
  const auto now = std::time(nullptr);
  const auto *time = std::localtime(&now);
  if (!time) return;
  const auto local = *time;
  constexpr std::array days { "日", "一", "二", "三", "四", "五", "六" };
  const auto key = std::format("{}-{}", local.tm_year, local.tm_yday);
  if (day_key_ != key) sources_.erase("daily");
  day_key_ = key;
  calendar =
    std::format("{} 月 {} 日   星期{}", local.tm_mon + 1, local.tm_mday, days[local.tm_wday]);
  greeting = local.tm_hour < 5  ? "夜深了" :
             local.tm_hour < 12 ? "早上好" :
             local.tm_hour < 18 ? "下午好" :
                                  "晚上好";
}

void Library::reset_albums() {
  ++album_revision_;
  albums_busy_ = false;
  albums_more_ = true;
  album_offset_ = 0;
  album_error_.clear();
  album_ids_.clear();
  albums.set({});
}

void Library::on_login(const bool value) {
  reset_albums();
  sources_.clear();
  source_changed_.disconnect();
  current_.reset();
  tracks.set({});
  highlights.set({});
  ignored_ = std::make_shared<PlaylistSource::Exclusions>();
  feedback_in_flight_.clear();
  radio_current = false;
  feedback_pending = false;
  radio_album.set({});
  radio_title.set({});
  radio_mid.set({});
  radio_cover.set({});
  radio_artist.set({});
  album_mid_.clear();
  album_title_.clear();
  album_artist_.clear();
  favorites.reset(value ? store::user_profile_store->account : std::string {});
  const auto was_signed_in = std::exchange(signed_in_, value);
  if (!value && was_signed_in) {
    if (detail.get()) toggle_detail.emit();
    if (lyrics.get()) toggle_lyrics.emit();
    playlist_player().set_source({});
    bass24_player().clear();
    store::setting_store->last_song_mid.set({});
    if (route.get() == "account") login.begin();
  }
  load_recent();
  if (value && route.get() == "account") {
    login.cancel();
    visit(back_ == "album" ? "albums" : back_);
  } else if (route.get() != "home" && route.get() != "account") {
    visit(route.get() == "album" ? "albums" : route.get());
  }
}

void Library::load_recent(const SongInfo *const playing) {
  // 播放队列可能仍持有旧列表，置顶只重建浏览列表，避免每次切歌重新请求详情。
  std::vector<SongInfo> known;
  if (playing && !playing->mid.empty()) {
    known.push_back(*playing);
    if (recent_) {
      // 新曲置顶时复用已加载的范围，避免只浏览首页时也不断扩大预览。
      const auto limit = std::max(recent_->size(), PlaylistSource::kPreviewSize);
      for (const auto &track : recent_->songs()) {
        if (known.size() == limit) break;
        if (track.mid != playing->mid) known.push_back(track);
      }
    }
  }
  recent_changed_.disconnect();
  recent_ = std::make_shared<PlaylistSource>(lookup_, std::move(known));
  recent_changed_ = recent_->changed.connect([this] {
    if (recent_->busy()) return;
    std::vector<Track> latest;
    const auto &songs = recent_->songs();
    for (std::size_t i = 0; i < std::min(songs.size(), PlaylistSource::kPreviewSize); ++i) {
      latest.push_back(make_track(songs[i]));
    }
    highlights = std::move(latest);
    if (
      route.get() == "recent" && songs.size() <= PlaylistSource::kPreviewSize && recent_->more()
      && recent_->error().empty()
    ) {
      recent_->load_more();
    }
  });
  if (route.get() == "recent") set_list(recent_);
  recent_->load_more();
}

void Library::on_track(const std::shared_ptr<const SongInfo> &value) {
  if (!value) {
    has_song = false;
    song.set({});
    artist.set({});
    album_name.set({});
    playing_mid.set({});
    radio_current = false;
    cover.set({});
    artwork.set({});
    return;
  }
  song = value->title;
  artist = value->artist;
  album_name = value->album_name;
  cover = cover_id(*value);
  playing_mid = value->mid;
  sync_radio_current();
  has_song = true;
}

void Library::on_volume(float value) {
  muted = value <= .001f;
  volume_percent = std::format("{}%", std::lround(value * 100.f));
}

void Library::on_state(const PlaybackState state) {
  switch (bass24_player().quality()) {
    case AudioQuality::lossless: quality = "SQ"; break;
    case AudioQuality::high: quality = "HQ"; break;
    default: quality = "标准"; break;
  }
  fetching = state == PlaybackState::fetching;
  playing = state == PlaybackState::playing;
  buffering = state == PlaybackState::fetching || state == PlaybackState::loading;
  if (
    state == PlaybackState::playing && !highlights.get().empty()
    && highlights.get().front().mid == playing_mid.get()
  )
    return;
  if (state == PlaybackState::playing) load_recent(bass24_player().current_song().get());
  if (state == PlaybackState::error) {
    ui::components::NotificationService::service().notify(
      "当前歌曲暂时无法播放", ui::components::NotificationType::Warning
    );
  }
}

void Library::visit(std::string id, bool refresh) {
  sync_time();
  if (id == "account" && route.get() != "account") {
    back_ = route.get();
  } else if (id != "account" && route.get() == "account") {
    login.cancel();
  }
  const bool logged_in = store::user_profile_store->logged_in.get();
  const bool same = id == route.get();
  source_changed_.disconnect();
  current_.reset();
  busy = false;
  notice.set({});
  login_needed = !logged_in && id != "home" && id != "account" && id != "recent";
  route = id;

  if (id == "home" || id == "account") {
    panel = id;
    if (id == "account" && !logged_in && !login.pending.get()) login.begin();
    return;
  }
  if (id == "albums") {
    panel = "albums";
    if (refresh) reset_albums();
    busy = albums_busy_;
    notice = album_error_;
    if (logged_in && albums.get().empty()) load_albums();
    return;
  }

  Feed kind;
  if (id == "favorites") {
    kind = Feed::Favorites;
    title = "我喜欢";
    subtitle = "QQ 音乐收藏的歌曲";
  } else if (id == "mix") {
    kind = Feed::Radar;
    title = "推荐歌曲";
    subtitle = "QQ 音乐为你推荐的歌曲";
  } else if (id == "daily") {
    kind = Feed::Daily;
    title = "每日推荐";
    subtitle = calendar.get();
  } else if (id == "recent") {
    kind = Feed::Recent;
    title = "最近播放";
    subtitle = "这台设备上听过的歌曲";
  } else if (id == "radio") {
    kind = Feed::Radio;
    title = "刷歌";
    subtitle = "猜你喜欢";
  } else if (id == "album" && !album_mid_.empty()) {
    kind = Feed::Album;
    title = album_title_;
    subtitle = album_artist_;
  } else {
    visit("home");
    return;
  }

  if (!same || refresh) tracks.set({});
  panel = kind == Feed::Radar || kind == Feed::Radio ? "radio" : "list";
  if (login_needed.get()) {
    tracks.set({});
    return;
  }
  if (kind == Feed::Recent) {
    if (refresh) {
      load_recent();
    } else {
      set_list(recent_);
      if (
        recent_->size() <= PlaylistSource::kPreviewSize && recent_->more()
        && recent_->error().empty()
      )
        recent_->load_more();
    }
    return;
  }
  auto source = sources_[id];
  if (refresh || !source) {
    source = std::make_shared<PlaylistSource>(
      kind, album_mid_, kind == Feed::Favorites ? favorites.tid() : 0u
    );
  }
  set_list(source);
  if (!source->busy() && (!source->size() || (source->discovery() && radio_mid.get().empty())))
    source->load_more();
}

void Library::set_list(std::shared_ptr<PlaylistSource> source) {
  source_changed_.disconnect();
  current_ = std::move(source);
  if (route.get() != "recent") sources_[route.get()] = current_;
  if (current_->discovery()) current_->filter(ignored_);
  tracks.set({});
  source_changed_ = current_->changed.connect([this] {
    synchronize();
  });
  synchronize();
}

void Library::synchronize() {
  if (!current_) return;
  busy = current_->busy();
  notice = std::string(current_->error());
  if (current_->discovery()) {
    update_radio();
    return;
  }
  const auto &songs = current_->songs();
  if (songs.size() > tracks.get().size()) {
    tracks.update([&](auto &rows) {
      // 首屏按需分配，之后沿用向量的增长策略，避免每追加一小页都搬迁整个列表。
      if (rows.empty()) rows.reserve(songs.size());
      for (auto i = rows.size(); i < songs.size(); ++i) {
        if (route.get() == "favorites") favorites.observe(songs[i].mid, songs[i].id);
        rows.push_back(make_track(songs[i]));
      }
    });
  }
}

void Library::next_page() {
  if (route.get() == "albums") {
    if (!login_needed.get() && albums_more_ && !albums_busy_ && album_error_.empty()) load_albums();
  } else if (current_ && current_->more() && current_->error().empty()) {
    current_->load_more();
  }
}

void Library::refresh() {
  if (busy.get()) return;
  if (route.get() == "favorites") favorites.reload();
  if (current_ && !current_->error().empty()) {
    current_->load_more();
  } else if (route.get() == "albums" && !album_error_.empty()) {
    load_albums();
  } else {
    visit(route.get(), true);
  }
}

DetachedTask Library::load_albums() {
  if (albums_busy_ || !albums_more_) co_return;
  const auto revision = ++album_revision_;
  albums_busy_ = true;
  busy = true;
  album_error_.clear();
  notice.set({});
  qqmusic_api::discovery::AlbumPage page;
  std::vector<Album> batch;
  try {
    page =
      co_await qqmusic_api::discovery::saved_albums(store::user_profile_store->euin, album_offset_);
    for (const auto &record : page.items) {
      std::string singers;
      for (const auto &singer : record.v_singer) {
        if (!singers.empty()) singers += " / ";
        singers += singer.name;
      }
      batch.push_back(
        { record.mid,
          record.pmid.empty() ? record.mid : record.pmid,
          record.name,
          std::move(singers),
          std::format("{} 首", record.songnum) }
      );
    }
  } catch (const std::exception &) {
    page.code = -1;
  }
  co_await ui::runtime::ui_thread();
  if (revision != album_revision_) co_return;
  albums_busy_ = false;
  if (page.code == 0) {
    album_offset_ = page.next;
    albums_more_ = page.more;
    const auto before = albums.get().size();
    albums.update([&](auto &rows) {
      if (rows.empty()) rows.reserve(batch.size());
      for (auto &entry : batch) {
        if (album_ids_.insert(entry.mid).second) rows.push_back(std::move(entry));
      }
    });
    if (!albums_more_) {
      album_ids_.clear();
    } else if (albums.get().size() == before) {
      // 重复页不会改变行数，保留移动后的游标，让用户可以继续重试。
      album_error_ = "这一页没有新专辑，点击重试";
    }
  } else {
    album_error_ = page.code == 403  ? "专辑收藏已设置为不可见" :
                   page.code == 1000 ? "登录状态已失效" :
                                       "暂时无法获取专辑，请重试";
  }
  if (route.get() == "albums") {
    busy = false;
    notice = album_error_;
  }
}

void Library::open_album(const std::string_view mid) {
  const auto &rows = albums.get();
  const auto it = std::ranges::find(rows, mid, &Album::mid);
  if (it == rows.end()) return;
  const bool changed = album_mid_ != mid;
  album_mid_ = it->mid;
  album_title_ = it->title;
  album_artist_ = it->artist;
  visit("album", changed);
}

void Library::play(const std::string_view mid, const bool enqueue) {
  auto source = route.get() == "home" ? recent_ : current_;
  if (!source) return;
  const auto index = source->find_song(mid);
  if (!index) return;
  auto &queue = playlist_player();
  // 插播只改变下一首，无当前曲目时也等到用户切歌再开始播放。
  if (enqueue) {
    queue.enqueue_next(source->songs()[*index]);
    ui::components::NotificationService::service().notify(
      "已加入下一首", ui::components::NotificationType::Success
    );
    return;
  }
  queue.set_source(source);
  queue.play(mid);
  sync_radio_current();
}

void Library::toggle_favorite(const std::string &mid) {
  if (mid.empty()) return;
  if (!store::user_profile_store->logged_in.get()) {
    visit("account");
    return;
  }
  const auto track = bass24_player().current_song();
  std::uint64_t id = track && track->mid == mid ? track->id : 0;
  const auto &source = route.get() == "home" ? recent_ : current_;
  if (!id && source) {
    if (const auto at = source->find_song(mid)) id = source->songs()[*at].id;
  }
  favorites.toggle(mid, id);
}

void Library::on_favorite_changed(const std::string_view mid, const bool liked) {
  sources_.erase("favorites");
  if (route.get() != "favorites" || !current_) return;
  auto remaining = liked ? nullptr : current_->excluding(mid);
  if (!remaining) {
    visit("favorites", true);
    return;
  }
  // 删歌时保持列表滚动位置与其他行的实例，下一页的偏移同步减一。
  const bool resume = current_->busy();
  source_changed_.disconnect();
  sources_["favorites"] = current_ = std::move(remaining);
  source_changed_ = current_->changed.connect([this] {
    synchronize();
  });
  tracks.update([&](auto &rows) {
    std::erase_if(rows, [&](const Track &entry) {
      return entry.mid == mid;
    });
  });
  synchronize();
  if (current_->more() && (resume || !current_->size())) current_->load_more();
}

void Library::play_first() {
  if (current_ && current_->size()) play(current_->songs().front().mid);
}

void Library::sync_radio_current() {
  // 同一首歌可能出现在两个模式中，预览不应误显示另一条队列的暂停按钮。
  radio_current = current_ && current_->discovery() && playlist_player().source() == current_
                  && !radio_mid.get().empty() && radio_mid.get() == playing_mid.get();
}

void Library::update_radio() {
  if (!current_ || !current_->discovery()) return;
  const auto at = current_->available(current_->selection(), false, !current_->more());
  if (!at) {
    radio_mid.set({});
    radio_title.set({});
    radio_cover.set({});
    radio_artist.set({});
    radio_album.set({});
    radio_current = false;
    feedback_pending = false;
    return;
  }
  current_->remember(*at);
  const auto &item = current_->songs()[*at];
  radio_mid = item.mid;
  radio_title = item.title;
  radio_artist = item.artist;
  radio_album = item.album_name;
  radio_cover = cover_id(item);
  sync_radio_current();
  feedback_pending = feedback_in_flight_.contains(item.mid);
}

void Library::radio_step(const int step) {
  if (!current_ || !current_->discovery() || radio_mid.get().empty()) return;
  auto &queue = playlist_player();
  if (radio_current.get()) {
    if (step < 0)
      queue.previous();
    else if (step > 0)
      queue.next();
    else
      bass24_player().toggle();
    return;
  }
  if (!step) {
    play(radio_mid.get());
    return;
  }
  queue.set_source(current_);
  queue.step_from(current_->selection(), step < 0);
  sync_radio_current();
}

DetachedTask Library::dislike() {
  if (!current_ || !current_->discovery() || radio_mid.get().empty()) co_return;
  const auto owner = store::user_profile_store->account;
  if (!signed_in_ || owner.empty()) co_return;
  const auto mid = radio_mid.get();
  const auto target = current_;
  const auto session = ignored_;
  const auto index = target->find_song(mid);
  if (!index || !feedback_in_flight_.insert(mid).second) co_return;
  feedback_pending = true;
  bool accepted = false;
  try {
    accepted = co_await feedback_(owner, mid, target->songs()[*index].id);
  } catch (const std::exception &) {
    accepted = false;
  }
  co_await ui::runtime::ui_thread();
  if (session != ignored_ || owner != store::user_profile_store->account) co_return;
  feedback_in_flight_.erase(mid);
  if (accepted) {
    ignored_->insert(mid);
    // 回执可能晚于切歌或切页，只有仍在播放对应歌曲时才推进队列。
    auto &queue = playlist_player();
    if (queue.source() == target && playing_mid.get() == mid && playing.get()) queue.next();
  }
  update_radio();
  if (
    accepted && current_ && current_->discovery() && radio_mid.get().empty() && current_->more()
    && current_->error().empty()
  )
    current_->load_more();
  using namespace ui::components;
  NotificationService::service().notify(
    accepted ? "已标记为不喜欢" : "反馈未成功，请稍后重试",
    accepted ? NotificationType::Success : NotificationType::Warning
  );
}

} // namespace music
